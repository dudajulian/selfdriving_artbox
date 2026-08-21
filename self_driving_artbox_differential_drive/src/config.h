#pragma once

#include <Arduino.h>
#include <ESP8266WiFi.h>


// ============================
// WiFi credentials
// ============================

constexpr char WIFI_SSID[] = "Poolparty";
constexpr char WIFI_PASSWORD[] = "q3JBq8G4H5BhG1qg";

const IPAddress GATEWAY(192,168,8,1);
const IPAddress SUBNET(255,255,255,0);

const IPAddress PC_IP(192, 168, 8, 100);   // machine running the ROS2 hardware_interface — match this to your setup

// ============================
// Network
// ============================

constexpr uint16_t ESP_UDP_PORT   = 4210;  // port this ESP listens on for commands
constexpr uint16_t PC_UDP_PORT    = 4211;  // port the PC listens on for encoder pushes
constexpr unsigned long ENCODER_PUSH_MS  = 5;    // how often to push encoder data (ms)
constexpr unsigned long MOTOR_TIMEOUT_MS = 200;  // stop motor if no command received within this window

// ============================
// Controller-specific configuration
// ============================

#ifdef CONTROLLER_LEFT

constexpr char CONTROLLER_NAME[] = "LEFT";

constexpr uint8_t EN_PIN  = D1;
constexpr uint8_t IN1_PIN = D2;
constexpr uint8_t IN2_PIN = D3;

constexpr uint8_t ENC_A_PIN = D5;
constexpr uint8_t ENC_B_PIN = D6;

const IPAddress LOCAL_IP(192,168,8,50);

#elif defined(CONTROLLER_RIGHT)

constexpr char CONTROLLER_NAME[] = "RIGHT";

constexpr uint8_t EN_PIN  = D1;
constexpr uint8_t IN1_PIN = D2;
constexpr uint8_t IN2_PIN = D3;

constexpr uint8_t ENC_A_PIN = D5;
constexpr uint8_t ENC_B_PIN = D6;

const IPAddress LOCAL_IP(192,168,8,51);

#else

#error "No controller selected!"

#endif