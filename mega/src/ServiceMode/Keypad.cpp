#include "Keypad.h"

#include "../Config.h"

#ifdef ARDUINO
#include <Arduino.h>
#endif

namespace revov {

namespace {

#ifndef KEYPAD_SCAN_METHOD
#define KEYPAD_SCAN_METHOD 1
#endif

constexpr uint8_t DEBOUNCE_MS = SERVICE_DEBOUNCE_MS;

constexpr uint8_t KP_ROW_PINS[4] = {
    KP_ROW0, KP_ROW1, KP_ROW2, KP_ROW3
};

constexpr uint8_t KP_COL_PINS[4] = {
    KP_COL0, KP_COL1, KP_COL2, KP_COL3
};

KeypadKey keyMap[4][4] = {
    {KeypadKey::KEY_1, KeypadKey::KEY_2, KeypadKey::KEY_3, KeypadKey::KEY_4},
    {KeypadKey::KEY_5, KeypadKey::KEY_T,  KeypadKey::KEY_R,  KeypadKey::KEY_H},
    {KeypadKey::KEY_U, KeypadKey::KEY_D,  KeypadKey::KEY_P1, KeypadKey::KEY_P2},
    {KeypadKey::KEY_S, KeypadKey::KEY_RES_1, KeypadKey::KEY_RES_2, KeypadKey::KEY_RES_3}
};

uint32_t lastChange[4][4];
bool lastState[4][4];
bool stableState[4][4];

}  // namespace

void kp_init() {
#ifdef ARDUINO
#if KEYPAD_SCAN_METHOD == 1
    for (uint8_t r = 0; r < 4; ++r) {
        pinMode(KP_ROW_PINS[r], OUTPUT);
        digitalWrite(KP_ROW_PINS[r], HIGH);
    }
    for (uint8_t c = 0; c < 4; ++c) {
        pinMode(KP_COL_PINS[c], INPUT_PULLUP);
    }
#else
    for (uint8_t c = 0; c < 4; ++c) {
        pinMode(KP_COL_PINS[c], OUTPUT);
        digitalWrite(KP_COL_PINS[c], HIGH);
    }
    for (uint8_t r = 0; r < 4; ++r) {
        pinMode(KP_ROW_PINS[r], INPUT_PULLUP);
    }
#endif

    for (uint8_t r = 0; r < 4; ++r) {
        for (uint8_t c = 0; c < 4; ++c) {
            lastChange[r][c] = millis();
            lastState[r][c] = true;
            stableState[r][c] = true;
        }
    }
#endif
}

KeypadKey kp_scan() {
#ifdef ARDUINO
    uint32_t now = millis();
    KeypadKey pressedKey = KeypadKey::KEY_NONE;

#if KEYPAD_SCAN_METHOD == 1
    for (uint8_t r = 0; r < 4; ++r) {
        digitalWrite(KP_ROW_PINS[r], LOW);

        for (uint8_t c = 0; c < 4; ++c) {
            bool raw = (digitalRead(KP_COL_PINS[c]) == LOW);

            if (raw != lastState[r][c]) {
                lastChange[r][c] = now;
                lastState[r][c] = raw;
            }

            if (now - lastChange[r][c] >= DEBOUNCE_MS) {
                if (raw != stableState[r][c]) {
                    stableState[r][c] = raw;
                    if (raw) {
                        KeypadKey k = keyMap[r][c];
                        if (k != KeypadKey::KEY_NONE &&
                            k != KeypadKey::KEY_RES_1 &&
                            k != KeypadKey::KEY_RES_2 &&
                            k != KeypadKey::KEY_RES_3) {
                            pressedKey = k;
                        }
                    }
                }
            }
        }

        digitalWrite(KP_ROW_PINS[r], HIGH);
    }
#else
    for (uint8_t c = 0; c < 4; ++c) {
        digitalWrite(KP_COL_PINS[c], LOW);

        for (uint8_t r = 0; r < 4; ++r) {
            bool raw = (digitalRead(KP_ROW_PINS[r]) == LOW);

            if (raw != lastState[r][c]) {
                lastChange[r][c] = now;
                lastState[r][c] = raw;
            }

            if (now - lastChange[r][c] >= DEBOUNCE_MS) {
                if (raw != stableState[r][c]) {
                    stableState[r][c] = raw;
                    if (raw) {
                        KeypadKey k = keyMap[r][c];
                        if (k != KeypadKey::KEY_NONE &&
                            k != KeypadKey::KEY_RES_1 &&
                            k != KeypadKey::KEY_RES_2 &&
                            k != KeypadKey::KEY_RES_3) {
                            pressedKey = k;
                        }
                    }
                }
            }
        }

        digitalWrite(KP_COL_PINS[c], HIGH);
    }
#endif

    return pressedKey;
#else
    return KeypadKey::KEY_NONE;
#endif
}

}  // namespace revov