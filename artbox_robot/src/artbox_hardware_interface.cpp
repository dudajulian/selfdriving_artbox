#include "artbox_robot/artbox_hardware_interface.hpp"

#include <algorithm>
#include <arpa/inet.h>
#include <fcntl.h>
#include <cmath>
#include <memory>
#include <stdexcept>
#include <sys/socket.h>
#include <unistd.h>

#include "hardware_interface/types/hardware_interface_type_values.hpp"
#include "pluginlib/class_list_macros.hpp"
#include "rclcpp/rclcpp.hpp"

ArtboxHardwareInterface::CallbackReturn ArtboxHardwareInterface::on_init(
	const hardware_interface::HardwareInfo & info)
{
	if (hardware_interface::SystemInterface::on_init(info) != CallbackReturn::SUCCESS) {
		return CallbackReturn::ERROR;
	}

	try {
		const auto & parameters = info_.hardware_parameters;
		const std::string & left_ip = parameters.at("left_ip");
		const std::string & right_ip = parameters.at("right_ip");
		const uint16_t udp_port = static_cast<uint16_t>(std::stoul(parameters.at("udp_port")));
		const double ticks_per_rev = std::stod(parameters.at("ticks_per_rev"));
		const double max_rad_per_sec = std::stod(parameters.at("max_rad_per_sec"));
		in_addr address{};

		if (inet_pton(AF_INET, left_ip.c_str(), &address) != 1 ||
			inet_pton(AF_INET, right_ip.c_str(), &address) != 1 ||
			udp_port == 0 || ticks_per_rev <= 0.0 || max_rad_per_sec <= 0.0) {
			throw std::invalid_argument("hardware parameters must be positive");
		}

		const double rad_per_tick = 2.0 * M_PI / ticks_per_rev;
		esp_left_ = std::make_unique<EspMcu>(left_ip, udp_port, rad_per_tick, max_rad_per_sec);
		esp_right_ = std::make_unique<EspMcu>(right_ip, udp_port, rad_per_tick, max_rad_per_sec);
	} catch (const std::exception & error) {
		RCLCPP_ERROR(
			rclcpp::get_logger("ArtboxHardwareInterface"),
			"Invalid hardware parameters: %s", error.what());
		return CallbackReturn::ERROR;
	}

	const std::size_t joint_count = info_.joints.size();
	if (joint_count != 2) {
		RCLCPP_ERROR(
			rclcpp::get_logger("ArtboxHardwareInterface"),
			"Expected exactly two wheel joints, but received %zu.", joint_count);
		return CallbackReturn::ERROR;
	}

	hw_positions_.assign(joint_count, 0.0);
	hw_velocities_.assign(joint_count, 0.0);
	hw_commands_.assign(joint_count, 0.0);

	for (const auto & joint : info_.joints) {
		const bool has_velocity_cmd = std::any_of(
			joint.command_interfaces.begin(), joint.command_interfaces.end(),
			[](const auto & iface) { return iface.name == hardware_interface::HW_IF_VELOCITY; });
		if (!has_velocity_cmd) {
			RCLCPP_ERROR(rclcpp::get_logger("ArtboxHardwareInterface"),
				"Joint '%s' is missing required velocity command interface.", joint.name.c_str());
			return CallbackReturn::ERROR;
		}
	}

	return CallbackReturn::SUCCESS;
}

std::vector<hardware_interface::StateInterface> ArtboxHardwareInterface::export_state_interfaces()
{
	std::vector<hardware_interface::StateInterface> state_interfaces;
	state_interfaces.reserve(info_.joints.size() * 2);

	for (std::size_t i = 0; i < info_.joints.size(); ++i) {
		state_interfaces.emplace_back(
			info_.joints[i].name, hardware_interface::HW_IF_POSITION, &hw_positions_[i]);
		state_interfaces.emplace_back(
			info_.joints[i].name, hardware_interface::HW_IF_VELOCITY, &hw_velocities_[i]);
	}

	return state_interfaces;
}

std::vector<hardware_interface::CommandInterface> ArtboxHardwareInterface::export_command_interfaces()
{
	std::vector<hardware_interface::CommandInterface> command_interfaces;
	command_interfaces.reserve(info_.joints.size());

	for (std::size_t i = 0; i < info_.joints.size(); ++i) {
		command_interfaces.emplace_back(
			info_.joints[i].name, hardware_interface::HW_IF_VELOCITY, &hw_commands_[i]);
	}

	return command_interfaces;
}


hardware_interface::CallbackReturn ArtboxHardwareInterface::on_configure(
	const rclcpp_lifecycle::State &)
{
	std::fill(hw_positions_.begin(), hw_positions_.end(), 0.0);
	std::fill(hw_velocities_.begin(), hw_velocities_.end(), 0.0);
	std::fill(hw_commands_.begin(), hw_commands_.end(), 0.0);

	RCLCPP_INFO(
		rclcpp::get_logger("ArtboxHardwareInterface"),
		"Configured. Expecting ESPs at left=%s right=%s",
		info_.hardware_parameters.at("left_ip").c_str(),
		info_.hardware_parameters.at("right_ip").c_str());

	return hardware_interface::CallbackReturn::SUCCESS;
}

hardware_interface::CallbackReturn ArtboxHardwareInterface::on_activate(
	const rclcpp_lifecycle::State &)
{
	udp_socket_ = socket(AF_INET, SOCK_DGRAM, 0);
	if (udp_socket_ < 0) {
		RCLCPP_ERROR(rclcpp::get_logger("ArtboxHardwareInterface"), "Failed to create UDP socket");
		return hardware_interface::CallbackReturn::ERROR;
	}

	int flags = fcntl(udp_socket_, F_GETFL, 0);
	fcntl(udp_socket_, F_SETFL, flags | O_NONBLOCK);

	sockaddr_in local_addr{};
	local_addr.sin_family = AF_INET;
	local_addr.sin_port = htons(kPcUdpPort);   
	local_addr.sin_addr.s_addr = INADDR_ANY;

	if (bind(udp_socket_, reinterpret_cast<sockaddr *>(&local_addr), sizeof(local_addr)) < 0) {
		RCLCPP_ERROR(rclcpp::get_logger("ArtboxHardwareInterface"), "Failed to bind UDP socket");
		close(udp_socket_);
		udp_socket_ = -1;
		return hardware_interface::CallbackReturn::ERROR;
	}

	is_active_ = true;

	RCLCPP_INFO(rclcpp::get_logger("ArtboxHardwareInterface"), "Activated, UDP socket bound on port %d", kPcUdpPort);

	return hardware_interface::CallbackReturn::SUCCESS;
}

hardware_interface::CallbackReturn ArtboxHardwareInterface::on_deactivate(
	const rclcpp_lifecycle::State &)
{
	is_active_ = false;

	if (udp_socket_ >= 0) {
		char msg[16];

		int len = esp_left_->buildSpeedCommand(0.0, msg, sizeof(msg));
		sendto(udp_socket_, msg, len, 0,
		       reinterpret_cast<const sockaddr *>(&esp_left_->address()), sizeof(sockaddr_in));

		len = esp_right_->buildSpeedCommand(0.0, msg, sizeof(msg));
		sendto(udp_socket_, msg, len, 0,
		       reinterpret_cast<const sockaddr *>(&esp_right_->address()), sizeof(sockaddr_in));

		close(udp_socket_);
		udp_socket_ = -1;
	}

	RCLCPP_INFO(rclcpp::get_logger("ArtboxHardwareInterface"), "Deactivated, motors stopped");

	return hardware_interface::CallbackReturn::SUCCESS;
}

hardware_interface::return_type ArtboxHardwareInterface::read(
	const rclcpp::Time &, const rclcpp::Duration &)
{
	if (!is_active_) {
		return hardware_interface::return_type::OK;
	}

	char buf[64];
	sockaddr_in from{};
	socklen_t fromlen = sizeof(from);

	ssize_t n;
	while ((n = recvfrom(udp_socket_, buf, sizeof(buf) - 1, 0,
	                      reinterpret_cast<sockaddr *>(&from), &fromlen)) > 0)
	{
		buf[n] = '\0';
		if (esp_left_->matchesSender(from)) {
			esp_left_->updateFromPacket(buf);
		} else if (esp_right_->matchesSender(from)) {
			esp_right_->updateFromPacket(buf);
		}
	}

	esp_left_->checkStale(kStaleTimeoutMs);
	esp_right_->checkStale(kStaleTimeoutMs);

	hw_positions_[0] = esp_left_->position();
	hw_velocities_[0] = esp_left_->velocity();
	hw_positions_[1] = esp_right_->position();
	hw_velocities_[1] = esp_right_->velocity();

	return hardware_interface::return_type::OK;
}

hardware_interface::return_type ArtboxHardwareInterface::write(
	const rclcpp::Time &, const rclcpp::Duration &)
{
	if (!is_active_) {
		return hardware_interface::return_type::OK;
	}

	char msg[16];

	int len = esp_left_->buildSpeedCommand(hw_commands_[0], msg, sizeof(msg));
	sendto(udp_socket_, msg, len, 0,
	       reinterpret_cast<const sockaddr *>(&esp_left_->address()), sizeof(sockaddr_in));

	len = esp_right_->buildSpeedCommand(hw_commands_[1], msg, sizeof(msg));
	sendto(udp_socket_, msg, len, 0,
	       reinterpret_cast<const sockaddr *>(&esp_right_->address()), sizeof(sockaddr_in));
  
  if (hw_commands_[0] > 0.0 || hw_commands_[1] > 0.0) {
    RCLCPP_WARN(rclcpp::get_logger("ArtboxHardwareInterface"),
      "Commanded velocity max_rad_per_sec: left=%.3f rad/s, right=%.3f rad/s",
      hw_commands_[0], hw_commands_[1]);
  }

	return hardware_interface::return_type::OK;
}

PLUGINLIB_EXPORT_CLASS(ArtboxHardwareInterface, hardware_interface::SystemInterface)