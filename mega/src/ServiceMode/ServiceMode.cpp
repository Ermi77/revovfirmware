#include "ServiceMode.h"

#include "../Config.h"
#include "../Motion/Axes.h"
#include "../EndEffector/Gripper.h"
#include "../EndEffector/Door.h"
#include "../Shelf/Conveyor.h"
#include "../Homing/Home.h"
#include "../Protocol/PinReader.h"
#include "../Protocol/ProtocolHandler.h"

#ifdef ARDUINO
#include <Arduino.h>
#include <string.h>
#include <stdlib.h>
#include <ctype.h>
#endif

namespace revov {

namespace {

SvcMode svcMode = SvcMode::SVC_IDLE;

TestState testState = TestState::IDLE_READY;
RefillState refillState = RefillState::ENTERING;

MacroType currentMacro = MacroType::MACRO_NONE;
uint8_t macroStep = 0;
bool macroRunning = false;
bool refillMacroRunning = false;

bool conveyorQueuePending = false;
uint8_t queuedConveyorShelf = 0;

uint32_t readyTimeoutStart = 0;
constexpr uint32_t READY_TIMEOUT_MS = 30000;

void ledTest(bool on) {
#ifdef ARDUINO
    digitalWrite(PIN_LED_TEST, on ? HIGH : LOW);
#else
    (void)on;
#endif
}

void ledRefill(bool on) {
#ifdef ARDUINO
    digitalWrite(PIN_LED_REFILL, on ? HIGH : LOW);
#else
    (void)on;
#endif
}

void serviceActivePin(bool on) {
#ifdef ARDUINO
    digitalWrite(SERVICE_ACTIVE, on ? HIGH : LOW);
#else
    (void)on;
#endif
}

void logEntryRefused() {
    Serial.println(F("[SVC] Entry refused"));
}

void startMacro(MacroType macro) {
    currentMacro = macro;
    macroStep = 0;
    macroRunning = true;
    testState = TestState::BUSY;
    readyTimeoutStart = millis();
    Serial.print(F("[SVC] Starting macro: "));
    switch (macro) {
        case MacroType::MACRO_PICK: Serial.println(F("PICK")); break;
        case MacroType::MACRO_PLACE: Serial.println(F("PLACE")); break;
        case MacroType::MACRO_HOME: Serial.println(F("HOME")); break;
        default: break;
    }
}

void runMacroStep() {
    if (!macroRunning) return;

    if (millis() - readyTimeoutStart >= READY_TIMEOUT_MS) {
        Serial.println(F("[SVC] READY timeout, aborting macro"));
        macroRunning = false;
        currentMacro = MacroType::MACRO_NONE;
        ax_stopAll();
        grip_stop();
        door_stop();
        testState = TestState::IDLE_READY;
        return;
    }

    if (pr_readyReceived()) {
        readyTimeoutStart = millis();

        switch (currentMacro) {
            case MacroType::MACRO_PICK: {
                if (macroStep == 0) {
                    ax_moveXSteps(10 * X_STEPS_PER_SLOT);
                    macroStep = 1;
                } else if (macroStep == 1 && !ax_xBusy()) {
                    ax_moveYSteps(3 * Y_STEPS_PER_SHELF);
                    macroStep = 2;
                } else if (macroStep == 2 && !ax_yBusy()) {
                    grip_pick();
                    macroStep = 3;
                } else if (macroStep == 3 && !grip_isBusy()) {
                    macroRunning = false;
                    currentMacro = MacroType::MACRO_NONE;
                    testState = TestState::IDLE_READY;
                    Serial.println(F("[SVC] Pick macro complete"));
                }
                break;
            }
            case MacroType::MACRO_PLACE: {
                if (macroStep == 0) {
                    ax_moveXSteps(0);
                    macroStep = 1;
                } else if (macroStep == 1 && !ax_xBusy()) {
                    door_open();
                    macroStep = 2;
                } else if (macroStep == 2 && !door_isBusy()) {
                    grip_place();
                    macroStep = 3;
                } else if (macroStep == 3 && !grip_isBusy()) {
                    door_close();
                    macroStep = 4;
                } else if (macroStep == 4 && !door_isBusy()) {
                    macroRunning = false;
                    currentMacro = MacroType::MACRO_NONE;
                    testState = TestState::IDLE_READY;
                    Serial.println(F("[SVC] Place macro complete"));
                }
                break;
            }
            case MacroType::MACRO_HOME: {
                if (macroStep == 0) {
                    home_all();
                    macroStep = 1;
                } else if (macroStep == 1 && !home_isBusy()) {
                    macroRunning = false;
                    currentMacro = MacroType::MACRO_NONE;
                    if (svcMode == SvcMode::SVC_TEST) {
                        testState = TestState::DONE_WAIT_EXIT;
                    } else {
                        refillState = RefillState::DONE_WAIT_EXIT;
                    }
                    Serial.println(F("[SVC] Home macro complete"));
                }
                break;
            }
            default:
                break;
        }
    }
}

void abortMacro() {
    if (macroRunning) {
        Serial.println(F("[SVC] Aborting macro"));
        ax_stopAll();
        grip_stop();
        door_stop();
        macroRunning = false;
        currentMacro = MacroType::MACRO_NONE;
    }
}

void queueConveyor(uint8_t shelf) {
    if (testState == TestState::BUSY) {
        conveyorQueuePending = true;
        queuedConveyorShelf = shelf;
        Serial.print(F("[SVC] Conveyor "));
        Serial.print(shelf);
        Serial.println(F(" queued"));
    } else {
        conv_advance(shelf);
        Serial.print(F("[SVC] Conveyor "));
        Serial.print(shelf);
        Serial.println(F(" fired"));
    }
}

void fireQueuedConveyor() {
    if (conveyorQueuePending) {
        conv_advance(queuedConveyorShelf);
        conveyorQueuePending = false;
        Serial.print(F("[SVC] Queued conveyor "));
        Serial.print(queuedConveyorShelf);
        Serial.println(F(" fired"));
    }
}

bool allSettled() {
    return !ax_isBusy() && !grip_isBusy() && !door_isBusy() && !home_isBusy() && !conv_isAnyBusy();
}

}  // namespace

void svc_init() {
#ifdef ARDUINO
    pinMode(SERVICE_ACTIVE, OUTPUT);
    digitalWrite(SERVICE_ACTIVE, LOW);

    pinMode(PIN_LED_TEST, OUTPUT);
    digitalWrite(PIN_LED_TEST, LOW);

    pinMode(PIN_LED_REFILL, OUTPUT);
    digitalWrite(PIN_LED_REFILL, LOW);
#endif

    kp_init();
}

bool svc_isActive() {
    return svcMode != SvcMode::SVC_IDLE;
}

SvcMode svc_getMode() {
    return svcMode;
}

void svc_setActive(bool active) {
    if (active && svcMode == SvcMode::SVC_IDLE) {
    } else if (!active && svcMode != SvcMode::SVC_IDLE) {
        svcMode = SvcMode::SVC_IDLE;
        testState = TestState::IDLE_READY;
        refillState = RefillState::ENTERING;
        macroRunning = false;
        refillMacroRunning = false;
        currentMacro = MacroType::MACRO_NONE;
        conveyorQueuePending = false;
        serviceActivePin(false);
        ledTest(false);
        ledRefill(false);
        ax_stopAll();
        grip_stop();
        door_stop();
        conv_stop();
        Serial.println(F("[SVC] Service mode exited"));
    }
}

void svc_update() {
    // Mega watchdog: auto-clear active order if no command for 30s
    if (pr_watchdogTriggered()) {
        Serial.println(F("[SVC] Watchdog triggered - clearing active order"));
        // The state machine will handle the actual clearing
    }

    KeypadKey key = kp_scan();

    if (key != KeypadKey::KEY_NONE) {
        Serial.print(F("[SVC] Key pressed: "));
        Serial.println(static_cast<uint8_t>(key));
    }

    switch (svcMode) {
        case SvcMode::SVC_IDLE: {
            ledTest(false);
            ledRefill(false);

            if (key == KeypadKey::KEY_T) {
                if (!ph_isOrderActive() && allSettled()) {
                    svcMode = SvcMode::SVC_TEST;
                    testState = TestState::IDLE_READY;
                    serviceActivePin(true);
                    ledTest(true);
                    Serial.println(F("[SVC] Entered TEST mode"));
                } else {
                    logEntryRefused();
                }
            } else if (key == KeypadKey::KEY_R) {
                if (!ph_isOrderActive() && allSettled()) {
                    svcMode = SvcMode::SVC_REFILL;
                    refillState = RefillState::ENTERING;
                    serviceActivePin(true);
                    ledRefill(true);
                    startMacro(MacroType::MACRO_HOME);
                    refillMacroRunning = true;
                    Serial.println(F("[SVC] Entered REFILL mode - homing X to 10"));
                } else {
                    logEntryRefused();
                }
            }
            break;
        }

        case SvcMode::SVC_TEST: {
            runMacroStep();

            if (!macroRunning && testState == TestState::BUSY) {
                if (currentMacro == MacroType::MACRO_HOME) {
                    testState = TestState::DONE_WAIT_EXIT;
                } else {
                    testState = TestState::IDLE_READY;
                }
                fireQueuedConveyor();
            }

            if (key != KeypadKey::KEY_NONE) {
                switch (testState) {
                    case TestState::IDLE_READY: {
                        switch (key) {
                            case KeypadKey::KEY_P1:
                                startMacro(MacroType::MACRO_PICK);
                                break;
                            case KeypadKey::KEY_P2:
                                startMacro(MacroType::MACRO_PLACE);
                                break;
                            case KeypadKey::KEY_H:
                                startMacro(MacroType::MACRO_HOME);
                                break;
                            case KeypadKey::KEY_1:
                            case KeypadKey::KEY_2:
                            case KeypadKey::KEY_3:
                            case KeypadKey::KEY_4:
                            case KeypadKey::KEY_5:
                                queueConveyor(static_cast<uint8_t>(key));
                                break;
                            case KeypadKey::KEY_S:
                                abortMacro();
                                ax_stopAll();
                                grip_stop();
                                door_stop();
                                testState = TestState::STOPPED_WAIT_HOME;
                                Serial.println(F("[SVC] STOP - waiting for Home"));
                                break;
                            case KeypadKey::KEY_T:
                                break;
                            default:
                                break;
                        }
                        break;
                    }

                    case TestState::BUSY: {
                        switch (key) {
                            case KeypadKey::KEY_H:
                                abortMacro();
                                startMacro(MacroType::MACRO_HOME);
                                break;
                            case KeypadKey::KEY_1:
                            case KeypadKey::KEY_2:
                            case KeypadKey::KEY_3:
                            case KeypadKey::KEY_4:
                            case KeypadKey::KEY_5:
                                queueConveyor(static_cast<uint8_t>(key));
                                break;
                            case KeypadKey::KEY_S:
                                abortMacro();
                                ax_stopAll();
                                grip_stop();
                                door_stop();
                                testState = TestState::STOPPED_WAIT_HOME;
                                Serial.println(F("[SVC] STOP - waiting for Home"));
                                break;
                            case KeypadKey::KEY_P1:
                            case KeypadKey::KEY_P2:
                            case KeypadKey::KEY_T:
                                break;
                            default:
                                break;
                        }
                        break;
                    }

                    case TestState::STOPPED_WAIT_HOME: {
                        if (key == KeypadKey::KEY_H) {
                            startMacro(MacroType::MACRO_HOME);
                            testState = TestState::BUSY;
                        }
                        break;
                    }

                    case TestState::DONE_WAIT_EXIT: {
                        if (key == KeypadKey::KEY_T) {
                            svc_setActive(false);
                        } else if (key == KeypadKey::KEY_H) {
                            startMacro(MacroType::MACRO_HOME);
                            testState = TestState::BUSY;
                        } else if (key >= KeypadKey::KEY_1 && key <= KeypadKey::KEY_5) {
                            queueConveyor(static_cast<uint8_t>(key));
                        }
                        break;
                    }
                }
            }
            break;
        }

        case SvcMode::SVC_REFILL: {
            runMacroStep();

            if (!macroRunning && refillMacroRunning) {
                if (currentMacro == MacroType::MACRO_HOME) {
                    refillState = RefillState::DONE_WAIT_EXIT;
                } else if (refillState == RefillState::ENTERING) {
                    refillState = RefillState::FREE;
                    Serial.println(F("[SVC] Refill mode ready - U/D to move Y"));
                }
                refillMacroRunning = false;
            }

            if (key != KeypadKey::KEY_NONE) {
                switch (refillState) {
                    case RefillState::ENTERING: {
                        break;
                    }

                    case RefillState::FREE: {
                        switch (key) {
                            case KeypadKey::KEY_U:
                                if (!ax_yBusy()) {
                                    ax_moveYSteps(5 * Y_STEPS_PER_SHELF);
                                    Serial.println(F("[SVC] Refill: Y=5"));
                                }
                                break;
                            case KeypadKey::KEY_D:
                                if (!ax_yBusy()) {
                                    ax_moveYSteps(0);
                                    Serial.println(F("[SVC] Refill: Y=0"));
                                }
                                break;
                            case KeypadKey::KEY_H:
                                startMacro(MacroType::MACRO_HOME);
                                refillMacroRunning = true;
                                break;
                            case KeypadKey::KEY_S:
                                ax_stopAll();
                                grip_stop();
                                door_stop();
                                refillState = RefillState::STOPPED_WAIT_HOME;
                                Serial.println(F("[SVC] STOP - waiting for Home"));
                                break;
                            case KeypadKey::KEY_R:
                                break;
                            case KeypadKey::KEY_P1:
                            case KeypadKey::KEY_P2:
                            case KeypadKey::KEY_T:
                            case KeypadKey::KEY_1:
                            case KeypadKey::KEY_2:
                            case KeypadKey::KEY_3:
                            case KeypadKey::KEY_4:
                            case KeypadKey::KEY_5:
                                break;
                            default:
                                break;
                        }
                        break;
                    }

                    case RefillState::STOPPED_WAIT_HOME: {
                        if (key == KeypadKey::KEY_H) {
                            startMacro(MacroType::MACRO_HOME);
                            refillMacroRunning = true;
                        }
                        break;
                    }

                    case RefillState::DONE_WAIT_EXIT: {
                        if (key == KeypadKey::KEY_R) {
                            svc_setActive(false);
                        } else if (key == KeypadKey::KEY_H) {
                            startMacro(MacroType::MACRO_HOME);
                            refillMacroRunning = true;
                        }
                        break;
                    }
                }
            }
            break;
        }
    }
}

void svc_handleSerial() {
}

}  // namespace revov