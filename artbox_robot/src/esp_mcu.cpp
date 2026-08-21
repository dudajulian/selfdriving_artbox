#include "artbox_robot/esp_mcu.hpp"

#include <arpa/inet.h>
#include <cstdio>

EspMcu::EspMcu(const std::string & ip, uint16_t command_port, double rad_per_tick, double max_rad_per_sec)
: rad_per_tick_(rad_per_tick), max_rad_per_sec_(max_rad_per_sec)
{
	addr_.sin_family = AF_INET;
	addr_.sin_port = htons(command_port);
	inet_pton(AF_INET, ip.c_str(), &addr_.sin_addr);
}

void EspMcu::updateFromPacket(const char * buf)
{
	int32_t count;
	uint32_t esp_time_ms;
	if (std::sscanf(buf, "%d,%u", &count, &esp_time_ms) != 2) {
		return;  // malformed packet, ignore
	}

	if (has_reading_) {
		double dt_esp = static_cast<double>(esp_time_ms - last_esp_time_ms_) / 1000.0;
		if (dt_esp > 0.0) {
			int32_t delta_ticks = count - last_count_;
			velocity_ = (delta_ticks * rad_per_tick_) / dt_esp;
		}
	}

	position_ = count * rad_per_tick_;

	last_count_ = count;
	last_esp_time_ms_ = esp_time_ms;
	has_reading_ = true;
	last_received_ = std::chrono::steady_clock::now();
}

void EspMcu::checkStale(unsigned int timeout_ms)
{
	if (!has_reading_) {
		return;
	}
	auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
		std::chrono::steady_clock::now() - last_received_);
	if (elapsed.count() > static_cast<long>(timeout_ms)) {
		velocity_ = 0.0;
	}
}

int EspMcu::buildSpeedCommand(
	double commanded_velocity, char * buf, std::size_t buf_size) const
{
	// int speed_ticks = static_cast<int>(commanded_velocity / rad_per_tick_);
	// return std::snprintf(buf, buf_size, "S:%d", speed_ticks);
  int speed_pwm = static_cast<int>((commanded_velocity / max_rad_per_sec_) * 1023.0);
	return std::snprintf(buf, buf_size, "S:%d", speed_pwm);
}

const sockaddr_in & EspMcu::address() const
{
	return addr_;
}

double EspMcu::position() const
{
	return position_;
}

double EspMcu::velocity() const
{
	return velocity_;
}

bool EspMcu::matchesSender(const sockaddr_in & from) const
{
	return from.sin_addr.s_addr == addr_.sin_addr.s_addr;
}
