#pragma once

#ifdef ARDUINO
#include <Arduino.h>
#endif

namespace revov {

enum class KeypadKey : uint8_t {
    KEY_NONE = 0,
    KEY_1 = 1,
    KEY_2 = 2,
    KEY_3 = 3,
    KEY_4 = 4,
    KEY_5 = 5,
    KEY_T = 6,
    KEY_R = 7,
    KEY_H = 8,
    KEY_U = 9,
    KEY_D = 10,
    KEY_P1 = 11,
    KEY_P2 = 12,
    KEY_S = 13,
    KEY_RES_1 = 14,
    KEY_RES_2 = 15,
    KEY_RES_3 = 16
};

void kp_init();
KeypadKey kp_scan();

}  // namespace revov