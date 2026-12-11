#include "Sensors.h"

#include "../Config.h"

#ifdef ARDUINO
#include <HardwareSerial.h>
#endif

namespace revov {

namespace {
HardwareSerial gsmSerial(2);

float voltageSamples[VOLTAGE_SAMPLES] = {0};
uint8_t voltageSampleIndex = 0;
uint32_t lastVoltageSample = 0;
float filteredVoltage = 0.0f;

float temperatureSamples[VOLTAGE_SAMPLES] = {0};
uint8_t temperatureSampleIndex = 0;
uint32_t lastTemperatureSample = 0;
float filteredTemperature = 0.0f;

BatteryState batteryState = BatteryState::Normal;
bool gsmInitialized = false;
uint32_t gsmLastCheck = 0;
bool gsmRegistered = false;

float readVoltageRaw() {
#ifdef ARDUINO
    uint32_t sum = 0;
    for (uint8_t i = 0; i < 10; ++i) {
        sum += analogRead(PIN_VOLTAGE_SENSOR);
        delay(1);
    }
    float avg = sum / 10.0f;
    float vAdc = (avg / ADC_MAX) * VOLTAGE_REFERENCE;
    return vAdc * VOLTAGE_DIVIDER_RATIO;
#else
    return 12.0f;
#endif
}

float readTemperatureRaw() {
#ifdef ARDUINO
    uint32_t sum = 0;
    for (uint8_t i = 0; i < 10; ++i) {
        sum += analogRead(PIN_TEMP_SENSOR);
        delay(1);
    }
    float avg = sum / 10.0f;
    float vAdc = (avg / ADC_MAX) * VOLTAGE_REFERENCE;
    float resistance = SERIES_RESISTOR * (VOLTAGE_REFERENCE / vAdc - 1.0f);
    float steinhart = resistance / NTC_NOMINAL_RESISTANCE;
    steinhart = log(steinhart);
    steinhart /= NTC_BETA;
    steinhart += 1.0f / (NTC_NOMINAL_TEMPERATURE + 273.15f);
    steinhart = 1.0f / steinhart;
    return steinhart - 273.15f;
#else
    return 25.0f;
#endif
}

void updateMovingAverage(float* samples, uint8_t& index, float newValue) {
    samples[index] = newValue;
    index = (index + 1) % VOLTAGE_SAMPLES;
}

float computeAverage(const float* samples) {
    float sum = 0;
    uint8_t count = 0;
    for (uint8_t i = 0; i < VOLTAGE_SAMPLES; ++i) {
        if (samples[i] > 0) {
            sum += samples[i];
            count++;
        }
    }
    return count > 0 ? sum / count : 0;
}

void checkBatteryState() {
    if (filteredVoltage <= BATTERY_CRITICAL_THRESHOLD) {
        batteryState = BatteryState::Critical;
    } else if (filteredVoltage <= BATTERY_LOW_THRESHOLD) {
        batteryState = BatteryState::Low;
    } else {
        batteryState = BatteryState::Normal;
    }
}

void gsm_sendAT(const char* cmd, char* response, size_t maxLen, uint32_t timeoutMs) {
#ifdef ARDUINO
    gsmSerial.println(cmd);
    uint32_t start = millis();
    size_t len = 0;
    while (millis() - start < timeoutMs) {
        while (gsmSerial.available() && len < maxLen - 1) {
            char c = gsmSerial.read();
            response[len++] = c;
            if (c == '\n' && len > 2 && response[len - 2] == 'O' && response[len - 3] == 'K') {
                response[len] = '\0';
                return;
            }
            if (c == '\n' && len > 5 && response[len - 5] == 'E' && response[len - 4] == 'R' && response[len - 3] == 'R') {
                response[len] = '\0';
                return;
            }
        }
    }
    response[len] = '\0';
#else
    (void)cmd; (void)response; (void)maxLen; (void)timeoutMs;
#endif
}

}  // namespace

void sensors_init() {
#ifdef ARDUINO
    analogReadResolution(12);
    analogSetAttenuation(ADC_11db);  // 0-3.3V range
    pinMode(PIN_VOLTAGE_SENSOR, INPUT);
    pinMode(PIN_TEMP_SENSOR, INPUT);

    gsmSerial.begin(9600, SERIAL_8N1, PIN_GSM_RX, PIN_GSM_TX);
    gsmInitialized = true;
#endif

    for (uint8_t i = 0; i < VOLTAGE_SAMPLES; ++i) {
        voltageSamples[i] = readVoltageRaw();
        temperatureSamples[i] = readTemperatureRaw();
    }
    filteredVoltage = computeAverage(voltageSamples);
    filteredTemperature = computeAverage(temperatureSamples);
    checkBatteryState();
}

void sensors_update() {
    uint32_t now = millis();

    if (now - lastVoltageSample >= VOLTAGE_SAMPLE_INTERVAL_MS) {
        lastVoltageSample = now;
        float v = readVoltageRaw();
        updateMovingAverage(voltageSamples, voltageSampleIndex, v);
        filteredVoltage = computeAverage(voltageSamples);
        checkBatteryState();
    }

    if (now - lastTemperatureSample >= VOLTAGE_SAMPLE_INTERVAL_MS) {
        lastTemperatureSample = now;
        float t = readTemperatureRaw();
        updateMovingAverage(temperatureSamples, temperatureSampleIndex, t);
        filteredTemperature = computeAverage(temperatureSamples);
    }

    if (gsmInitialized && now - gsmLastCheck >= 30000) {
        gsmLastCheck = now;
        char resp[64];
        gsm_sendAT("AT+CREG?", resp, sizeof(resp), 2000);
        gsmRegistered = (strstr(resp, "+CREG: 0,1") != nullptr) || (strstr(resp, "+CREG: 0,5") != nullptr);
    }
}

float sensors_getVoltage() { return filteredVoltage; }
BatteryState sensors_getBatteryState() { return batteryState; }
bool sensors_isBatteryLow() { return batteryState == BatteryState::Low || batteryState == BatteryState::Critical; }
bool sensors_isBatteryCritical() { return batteryState == BatteryState::Critical; }

float sensors_getTemperatureC() { return filteredTemperature; }
float sensors_getTemperatureF() { return filteredTemperature * 9.0f / 5.0f + 32.0f; }

bool gsm_init() {
    if (!gsmInitialized) return false;
    char resp[64];
    gsm_sendAT("AT", resp, sizeof(resp), 1000);
    if (strstr(resp, "OK") == nullptr) return false;
    gsm_sendAT("AT+CMGF=1", resp, sizeof(resp), 1000);  // Text mode
    gsm_sendAT("AT+CNMI=2,1", resp, sizeof(resp), 1000); // New SMS handling
    return true;
}

bool gsm_sendSMS(const char* number, const char* message) {
    if (!gsmInitialized) return false;
    char cmd[64];
    char resp[128];
    snprintf(cmd, sizeof(cmd), "AT+CMGS=\"%s\"", number);
    gsmSerial.print(cmd);
    gsmSerial.write(26);  // Ctrl+Z
    uint32_t start = millis();
    while (millis() - start < 10000) {
        while (gsmSerial.available()) {
            char c = gsmSerial.read();
            if (c == '>') {
                gsmSerial.print(message);
                gsmSerial.write(26);
                return true;
            }
        }
    }
    return false;
}

bool gsm_sendData(const char* apn, const char* host, uint16_t port, const char* path, const char* payload) {
    if (!gsmInitialized) return false;
    char cmd[128];
    char resp[128];
    snprintf(cmd, sizeof(cmd), "AT+QICSGP=1,1,\"%s\",\"\",\"\",1", apn);
    gsm_sendAT(cmd, resp, sizeof(resp), 5000);
    snprintf(cmd, sizeof(cmd), "AT+QIOPEN=1,0,\"TCP\",\"%s\",%d,0,0", host, port);
    gsm_sendAT(cmd, resp, sizeof(resp), 10000);
    if (strstr(resp, "OK") == nullptr && strstr(resp, "CONNECT") == nullptr) return false;
    size_t payloadLen = strlen(payload);
    snprintf(cmd, sizeof(cmd), "AT+QISEND=0,%d", payloadLen);
    gsmSerial.println(cmd);
    delay(100);
    gsmSerial.print(payload);
    delay(500);
    gsm_sendAT("AT+QICLOSE=0", resp, sizeof(resp), 5000);
    return true;
}

void gsm_update() {
    if (!gsmInitialized) return;
    while (gsmSerial.available()) {
        // Handle incoming SMS/data
        gsmSerial.read();
    }
}

const char* sensors_batteryStateName() {
    switch (batteryState) {
        case BatteryState::Normal: return "NORMAL";
        case BatteryState::Low: return "LOW";
        case BatteryState::Critical: return "CRITICAL";
    }
    return "UNKNOWN";
}

const char* sensors_gsmStatusName() {
    return gsmRegistered ? "REGISTERED" : "NOT_REGISTERED";
}

}  // namespace revov