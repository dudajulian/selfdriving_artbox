#pragma once
#include "hardware_interface/system_interface.hpp"
#include "hardware_interface/handle.hpp"
#include "hardware_interface/hardware_info.hpp"
#include "hardware_interface/types/hardware_interface_return_values.hpp"
#include "rclcpp_lifecycle/state.hpp"
#include <cstdint>
#include <string>
#include <memory>
#include <vector>
#include "hardware_interface/visibility_control.h"
#include "esp_mcu.hpp"


class ArtboxHardwareInterface : public hardware_interface::SystemInterface {
  public:
  CallbackReturn on_init(const hardware_interface::HardwareInfo & info) override;
  std::vector<hardware_interface::StateInterface> export_state_interfaces() override;
  std::vector<hardware_interface::CommandInterface> export_command_interfaces() override;
  CallbackReturn on_configure(const rclcpp_lifecycle::State &) override;
  CallbackReturn on_activate(const rclcpp_lifecycle::State &) override;
  CallbackReturn on_deactivate(const rclcpp_lifecycle::State &) override;
  hardware_interface::return_type read(const rclcpp::Time &, const rclcpp::Duration &) override;
  hardware_interface::return_type write(const rclcpp::Time &, const rclcpp::Duration &) override;
  
  private:
  static constexpr uint16_t kPcUdpPort = 4211; // must match ESP firmware's PC_UDP_PORT
  static constexpr unsigned int kStaleTimeoutMs = 500;
  
  std::vector<double> hw_positions_;
  std::vector<double> hw_velocities_;
  std::vector<double> hw_commands_;
  int udp_socket_ = -1;
  bool is_active_ = false;
  
  std::unique_ptr<EspMcu> esp_left_;
  std::unique_ptr<EspMcu> esp_right_;
};

