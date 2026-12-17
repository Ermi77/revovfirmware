#pragma once

#ifdef ARDUINO
#include <Arduino.h>
#include <WiFi.h>
#endif

#include "../../shared/RevoVProtocol.h"

namespace revov {

constexpr uint32_t READY_TIMEOUT_MS = 30000;
constexpr uint32_t SERVICE_MODE_TIMEOUT_WARN_MS = 300000UL; // 5 min
// Simulated Mega READY delay. The real manipulator settles in a variable
// window, so the simulation jitters inside this range instead of answering at
// a fixed offset; anything outside it means the timing model drifted.
constexpr uint32_t SIM_READY_DELAY_MIN_MS = 120;
constexpr uint32_t SIM_READY_DELAY_MAX_MS = 210;
static_assert(SIM_READY_DELAY_MAX_MS >= SIM_READY_DELAY_MIN_MS,
              "simulated READY window is inverted");

// SIM_MODE-only pick-routine phase codes. The shared
// protocol carries PICK as one atomic primitive; the
// simulation expands it into the manipulator's internal
// sequence — extend, grip, retract — so the operator
// gates each phase with the READY button. Values above
// the 4-bit protocol range never reach a pin.
constexpr uint8_t SIM_Z_EXTEND = 16;
constexpr uint8_t SIM_GRIP_CLOSE = 17;
constexpr uint8_t SIM_Z_RETRACT = 18;
constexpr uint8_t ORDER_QUEUE_CAPACITY = 8;
constexpr uint8_t CMD_MAX_LENGTH = 160;
constexpr uint16_t MAX_ORDER_QUANTITY = 255;

// HTTP listener for the live execution log page.
constexpr uint16_t WEB_UI_PORT = 80;

// WebSocket broadcast port for the event bus. The
// sim console page subscribes here to receive one
// JSON message per trace event.
constexpr uint16_t WEB_WS_PORT = 81;

// Soft AP used in SIM_MODE so the log page is reachable without backend
// credentials. Production builds use the station interface instead.
constexpr const char* SIM_AP_SSID = "RevoV-SIM";
constexpr const char* SIM_AP_PASSWORD = "revov-sim";

// Order limits (multi-item orders)
constexpr uint8_t MAX_QTY_PER_ITEM = 10;
constexpr uint8_t MAX_QTY_PER_ORDER = 50;

// ===== ESP32 PIN ASSIGNMENTS (Final per TL;DR) =====
// Communication with Mega (5-bit frame: DIR DATA3 DATA2 DATA1 DATA0)
constexpr uint8_t PIN_ESP_DIR = 13;       // OUT -> Mega, 0=X, 1=Y
constexpr uint8_t PIN_ESP_DATA0 = 14;     // OUT -> Mega
constexpr uint8_t PIN_ESP_DATA1 = 27;     // OUT -> Mega
constexpr uint8_t PIN_ESP_DATA2 = 26;     // OUT -> Mega
constexpr uint8_t PIN_ESP_DATA3 = 25;     // OUT -> Mega
constexpr uint8_t PIN_ESP_STROBE = 33;    // OUT -> Mega, execute command
constexpr uint8_t PIN_ESP_READY = 36;     // IN <- Mega, 100ms pulse (Input-only, no pullup)
constexpr uint8_t PIN_LED = 2;            // Onboard LED

// Service mode handshake
constexpr uint8_t PIN_SERVICE_ACTIVE = 39; // IN <- Mega, HIGH = Test/Refill (Input-only, no pullup)

// Sensors (ADC1 - works with Wi-Fi)
constexpr uint8_t PIN_VOLTAGE_SENSOR = 34;  // ADC1_CH6 - B25 voltage divider (0-25V)
constexpr uint8_t PIN_TEMP_SENSOR = 35;     // ADC1_CH7 - NTC or analog temp sensor

// GSM UART2
constexpr uint8_t PIN_GSM_TX = 17;          // OUT (TX2)
constexpr uint8_t PIN_GSM_RX = 16;          // IN (RX2)
constexpr uint8_t PIN_GSM_PWRKEY = 4;       // GSM power key
constexpr uint8_t PIN_GSM_RST = 5;          // GSM reset
constexpr uint8_t PIN_GSM_DTR = 18;         // GSM DTR (sleep control)

// Battery management
constexpr float VOLTAGE_DIVIDER_RATIO = 5.0f;  // B25: 5:1 divider (25V -> 5V, but ESP32 ADC max 3.3V)
constexpr float VOLTAGE_REFERENCE = 3.3f;      // ESP32 ADC reference
constexpr uint16_t ADC_MAX = 4095;             // 12-bit ADC
constexpr float BATTERY_LOW_THRESHOLD = 10.0f; // 10V - pause operations
constexpr float BATTERY_CRITICAL_THRESHOLD = 9.0f; // 9V - emergency stop
constexpr uint32_t VOLTAGE_SAMPLE_INTERVAL_MS = 1000;
constexpr uint8_t VOLTAGE_SAMPLES = 10;        // Moving average samples

// Temperature sensor (NTC 10k typical)
constexpr float NTC_NOMINAL_RESISTANCE = 10000.0f;  // 10k at 25°C
constexpr float NTC_NOMINAL_TEMPERATURE = 25.0f;    // 25°C
constexpr float NTC_BETA = 3950.0f;                 // Beta coefficient
constexpr float SERIES_RESISTOR = 10000.0f;         // 10k series resistor

// Station credentials. The sim build joins this
// network alongside its own access point (AP+STA),
// so the board also has internet and is reachable
// from the LAN; the non-sim build uses it as the
// primary link.
constexpr const char* WIFI_SSID = "Ab";
constexpr const char* WIFI_PASSWORD = "Ab@12345";

// TODO: configure production network values in secrets.h.
constexpr const char* WEBSOCKET_HOST = "";
constexpr uint16_t WEBSOCKET_PORT = 443;
constexpr const char* WEBSOCKET_PATH = "/";
constexpr const char* WEBSOCKET_CA_CERT = "";
constexpr uint32_t WIFI_RECONNECT_INTERVAL_MS = 2000;
// Station keep-alive owned by main.cpp: retry interval when an
// SSID is configured but the link is down.
constexpr uint32_t WIFI_KEEPALIVE_INTERVAL_MS = 5000;
constexpr uint32_t NETWORK_STATUS_INTERVAL_MS = 30000;
// Serial status summary cap: a drink flaps the state twice
// per step and every serial line blocks loop() ~8 ms at
// 115200, so the summary is capped while the live log page
// still receives every event over the WebSocket bus.
constexpr uint32_t STATUS_LOG_INTERVAL_MS = 500;
constexpr uint32_t BACKEND_CONTACT_TIMEOUT_MS = 900000;
constexpr uint32_t HEAP_LOG_INTERVAL_MS = 300000;
constexpr uint32_t ORDER_TIMEOUT_MS = 300000;
constexpr uint8_t DRINK_RETRY_LIMIT = 3;
constexpr bool HALT_ON_DRINK_FAILURE = true;

}  // namespace revov
