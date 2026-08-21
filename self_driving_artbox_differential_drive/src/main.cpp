#include <Arduino.h>
#include <ESP8266WiFi.h>
#include <WiFiUdp.h>
#include "motor.h"
#include "encoder.h"
#include "config.h"

// ============================
// Objects
// ============================

WiFiUDP udp;

Motor motor(EN_PIN, IN1_PIN, IN2_PIN);
Encoder encoder(ENC_A_PIN, ENC_B_PIN);

char packetBuffer[64];

unsigned long lastCommandTime = 0;
unsigned long lastEncoderPush = 0;

// ============================
// Helpers
// ============================

void pushEncoder()
{
    char msg[48];
    // format: <count>,<millis>
    int len = snprintf(msg, sizeof(msg), "%ld,%lu", encoder.getCount(), millis());

    udp.beginPacket(PC_IP, PC_UDP_PORT);
    udp.write((const uint8_t*)msg, len);
    udp.endPacket();
}

void handleIncomingPacket()
{
    int packetSize = udp.parsePacket();
    if (packetSize <= 0)
    {
        return;
    }

    int len = udp.read(packetBuffer, sizeof(packetBuffer) - 1);
    if (len <= 0)
    {
        return;
    }
    packetBuffer[len] = '\0';

    // Expected format: "S:<int speed>"
    if (packetBuffer[0] == 'S' && packetBuffer[1] == ':')
    {
        int speed = atoi(packetBuffer + 2);
        speed = constrain(speed, -1023, 1023);

        motor.setSpeed(speed);
        lastCommandTime = millis();
    }
    // Optional: "P" ping/status request, replies immediately with encoder data
    else if (packetBuffer[0] == 'P')
    {
        pushEncoder();
    }
}

void checkMotorWatchdog()
{
    // Safety: if we haven't heard a speed command in a while, stop the motor.
    // Protects against WiFi drop / crashed PC-side node leaving motor running.
    if (millis() - lastCommandTime > MOTOR_TIMEOUT_MS)
    {
        motor.setSpeed(0);
    }
}

// ============================
// Setup
// ============================

void setup()
{
    Serial.begin(9600);

    analogWriteRange(1023);
    analogWriteFreq(1000);

    motor.begin();
    encoder.begin();

    Serial.println();
    Serial.println("Connecting to WiFi...");

    WiFi.config(LOCAL_IP, GATEWAY, SUBNET);
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

    while (WiFi.status() != WL_CONNECTED)
    {
        delay(500);
        Serial.print(".");
    }

    Serial.println();
    Serial.print("[");
    Serial.print(CONTROLLER_NAME);
    Serial.print("] IP Address: ");
    Serial.println(WiFi.localIP());

    udp.begin(ESP_UDP_PORT);

    Serial.print("UDP listening on port ");
    Serial.println(ESP_UDP_PORT);
    Serial.print("Pushing encoder data to ");
    Serial.print(PC_IP);
    Serial.print(":");
    Serial.println(PC_UDP_PORT);

    lastCommandTime = millis();
}

// ============================
// Main loop
// ============================

void loop()
{
    handleIncomingPacket();

    if (millis() - lastEncoderPush >= ENCODER_PUSH_MS)
    {
        pushEncoder();
        lastEncoderPush = millis();
    }

    checkMotorWatchdog();
}