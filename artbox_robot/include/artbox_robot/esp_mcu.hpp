#pragma once

#include <cstdint>
#include <chrono>
#include <string>
#include <netinet/in.h>

// Represents one ESP wheel controller (left or right).
// Owns its own destination address for commands, and tracks the
// latest position/velocity derived from its pushed encoder packets.
//
// The UDP socket itself is shared (owned by the hardware interface),
// since one socket can send/recv to multiple remote addresses.
class EspMcu
{
public:
	EspMcu(const std::string & ip, uint16_t command_port, double rad_per_tick, double max_rad_per_sec);

	// Called by the hardware interface's read() loop whenever a UDP packet
	// arrives whose source IP matches this ESP.
	void updateFromPacket(const char * buf);

	// Zero velocity if we haven't heard from this ESP recently.
	// Call once per read() cycle, after draining the socket.
	void checkStale(unsigned int timeout_ms);

	// Build the "S:<PWM>" command string for a commanded velocity (rad/s).
	// Returns the number of bytes written into buf.
	int buildSpeedCommand(double commanded_velocity, char * buf, std::size_t buf_size) const;

	const sockaddr_in & address() const;

	double position() const;
	double velocity() const;

	bool matchesSender(const sockaddr_in & from) const;

private:
	sockaddr_in addr_{};
	double rad_per_tick_;
	double max_rad_per_sec_;

	double position_ = 0.0;
	double velocity_ = 0.0;

	int32_t last_count_ = 0;
	uint32_t last_esp_time_ms_ = 0;
	bool has_reading_ = false;
	std::chrono::steady_clock::time_point last_received_{};
};