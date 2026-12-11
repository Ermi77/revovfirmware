#pragma once

#ifdef ARDUINO
#include <Arduino.h>
#endif

#include "Keypad.h"

namespace revov {

enum class SvcMode : uint8_t {
    SVC_IDLE = 0,
    SVC_TEST = 1,
    SVC_REFILL = 2
};

enum class TestState : uint8_t {
    IDLE_READY = 0,
    BUSY = 1,
    STOPPED_WAIT_HOME = 2,
    DONE_WAIT_EXIT = 3
};

enum class RefillState : uint8_t {
    ENTERING = 0,
    FREE = 1,
    STOPPED_WAIT_HOME = 2,
    DONE_WAIT_EXIT = 3
};

enum class MacroType : uint8_t {
    MACRO_NONE = 0,
    MACRO_PICK = 1,
    MACRO_PLACE = 2,
    MACRO_HOME = 3
};

void svc_init();
void svc_update();
void svc_handleSerial();

bool svc_isActive();
SvcMode svc_getMode();
void svc_setActive(bool active);

}  // namespace revov