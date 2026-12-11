#include "PinReader.h"

#include "../Config.h"
#include "../ServiceMode/ServiceMode.h"

namespace revov {

namespace {
uint32_t readyStarted = 0;
bool readyActive = false;
bool readyReceived = false;
uint32_t lastCommandTime = 0;
bool watchdogTriggered = false;
}

void pr_init() {
#ifdef ARDUINO
    pinMode(PIN_READY, OUTPUT);
    digitalWrite(PIN_READY, LOW);
#endif
    lastCommandTime = millis();
    watchdogTriggered = false;
}

uint8_t pr_direction() {
    return 0; // Not used anymore - ProtocolHandler reads directly
}

uint8_t pr_data() {
    return 0; // Not used anymore - ProtocolHandler reads directly
}

void pr_pulseReady() {
    readyActive = true;
    readyStarted = millis();
#ifdef ARDUINO
    digitalWrite(PIN_READY, HIGH);
#endif
}

bool pr_readyReceived() {
    bool result = readyReceived;
    readyReceived = false;
    return result;
}

void pr_update() {
    if (readyActive && millis() - readyStarted >= READY_PULSE_MS) {
        readyActive = false;
        readyReceived = true;
#ifdef ARDUINO
        digitalWrite(PIN_READY, LOW);
#endif
    }
    
    // Mega watchdog: auto-clear if no command for 30s
    if (!svc_isActive() && !watchdogTriggered && millis() - lastCommandTime >= MEGA_WATCHDOG_MS) {
        watchdogTriggered = true;
    }
}

void pr_noteCommandReceived() {
    lastCommandTime = millis();
}

bool pr_watchdogTriggered() {
    bool triggered = watchdogTriggered;
    watchdogTriggered = false;
    return triggered;
}

}  // namespace revov