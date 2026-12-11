#pragma once

#ifdef ARDUINO
#include <Arduino.h>
#endif

namespace revov {

enum class BatteryState : uint8_t { Normal, Low, Critical };

void sensors_init();
void sensors_update();

// Voltage
float sensors_getVoltage();
BatteryState sensors_getBatteryState();
bool sensors_isBatteryLow();
bool sensors_isBatteryCritical();

// Temperature
float sensors_getTemperatureC();
float sensors_getTemperatureF();

// GSM
bool gsm_init();
bool gsm_sendSMS(const char* number, const char* message);
bool gsm_sendData(const char* apn, const char* host, uint16_t port, const char* path, const char* payload);
void gsm_update();

// Status for web UI
const char* sensors_batteryStateName();
const char* sensors_gsmStatusName();

}  // namespace revov