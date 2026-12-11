#pragma once

#include <stdint.h>
#include "../../shared/RevoVProtocol.h"

namespace revov {

constexpr uint8_t PIN_UNUSED = 255;

// ===== STEPPER PINS =====
// X Axis
constexpr uint8_t PIN_X_STEP = 22;
constexpr uint8_t PIN_X_DIR = 23;
constexpr uint8_t PIN_X_ENABLE = 24;

// Y Axis (Y1/Y2 paralleled on one driver)
constexpr uint8_t PIN_Y1_STEP = 25;
constexpr uint8_t PIN_Y1_DIR = 26;
constexpr uint8_t PIN_Y_ENABLE = 27;

// Conveyors 1-5
constexpr uint8_t PIN_CONVEYOR1_STEP = 28;
constexpr uint8_t PIN_CONVEYOR1_DIR = 29;
constexpr uint8_t PIN_CONVEYOR2_STEP = 30;
constexpr uint8_t PIN_CONVEYOR2_DIR = 31;
constexpr uint8_t PIN_CONVEYOR3_STEP = 32;
constexpr uint8_t PIN_CONVEYOR3_DIR = 33;
constexpr uint8_t PIN_CONVEYOR4_STEP = 34;
constexpr uint8_t PIN_CONVEYOR4_DIR = 35;
constexpr uint8_t PIN_CONVEYOR5_STEP = 36;
constexpr uint8_t PIN_CONVEYOR5_DIR = 37;
constexpr uint8_t PIN_CONVEYOR_ENABLE = 38;

// ===== SERVO PINS =====
constexpr uint8_t PIN_GRIPPER_SERVO = 39;
constexpr uint8_t PIN_Z_SERVO = 40;
constexpr uint8_t PIN_DOOR_SERVO = 41;

// ===== LIMIT SWITCHES (4 total) =====
constexpr uint8_t X_LEFT_LIMIT = 42;
constexpr uint8_t X_RIGHT_LIMIT = 43;
constexpr uint8_t Y_UP_LIMIT = 44;
constexpr uint8_t Y_DOWN_LIMIT = 45;

// Unused limit switches (reserved for future)
constexpr uint8_t X_HOME = PIN_UNUSED;
constexpr uint8_t Y_HOME = PIN_UNUSED;
constexpr uint8_t Y_TOP_LIMIT = PIN_UNUSED;
constexpr uint8_t Y_BOTTOM_LIMIT = PIN_UNUSED;
constexpr uint8_t Z_EXT_LIMIT = PIN_UNUSED;
constexpr uint8_t Z_RET_LIMIT = PIN_UNUSED;
constexpr uint8_t Z_HOME = PIN_UNUSED;
constexpr uint8_t SHELF1_L_LIMIT = PIN_UNUSED;
constexpr uint8_t SHELF1_R_LIMIT = PIN_UNUSED;
constexpr uint8_t SHELF2_L_LIMIT = PIN_UNUSED;
constexpr uint8_t SHELF2_R_LIMIT = PIN_UNUSED;
constexpr uint8_t SHELF3_L_LIMIT = PIN_UNUSED;
constexpr uint8_t SHELF3_R_LIMIT = PIN_UNUSED;
constexpr uint8_t SHELF4_L_LIMIT = PIN_UNUSED;
constexpr uint8_t SHELF4_R_LIMIT = PIN_UNUSED;
constexpr uint8_t SHELF5_L_LIMIT = PIN_UNUSED;
constexpr uint8_t SHELF5_R_LIMIT = PIN_UNUSED;
constexpr uint8_t DISPENSE_SWITCH = PIN_UNUSED;

constexpr uint8_t ENDSTOP_X = X_LEFT_LIMIT;
constexpr uint8_t ENDSTOP_Y = Y_DOWN_LIMIT;

// ===== SERVICE MODE PINS =====
// Keypad 4x4 on pins 2-9
constexpr uint8_t KP_ROW0 = 2;
constexpr uint8_t KP_ROW1 = 3;
constexpr uint8_t KP_ROW2 = 4;
constexpr uint8_t KP_ROW3 = 5;
constexpr uint8_t KP_COL0 = 6;
constexpr uint8_t KP_COL1 = 7;
constexpr uint8_t KP_COL2 = 8;
constexpr uint8_t KP_COL3 = 9;

// Communication with ESP32
constexpr uint8_t PIN_DIR = 47;       // ESP -> Mega, 0=X, 1=Y
constexpr uint8_t PIN_DATA0 = 48;     // ESP -> Mega
constexpr uint8_t PIN_DATA1 = 49;     // ESP -> Mega
constexpr uint8_t PIN_DATA2 = 50;     // ESP -> Mega
constexpr uint8_t PIN_DATA3 = 51;     // ESP -> Mega
constexpr uint8_t PIN_STROBE = 53;    // ESP -> Mega, execute command
constexpr uint8_t PIN_READY = 52;     // Mega -> ESP, 100ms pulse
constexpr uint8_t SERVICE_ACTIVE = 46; // Mega -> ESP, HIGH = Test/Refill mode

// LEDs (PWM kept on 10, 11)
constexpr uint8_t PIN_LED_REFILL = 10;
constexpr uint8_t PIN_LED_TEST = 11;

// Reserved, not wired
constexpr uint8_t PIN_LED_UP = 12;
constexpr uint8_t PIN_LED_DOWN = 13;
constexpr uint8_t PIN_LED_SERVICE = 14;

constexpr uint16_t SERVICE_DEBOUNCE_MS = 25;

#define KEYPAD_SCAN_METHOD 1

// Mega watchdog: auto-clear active order if no command for 30s
constexpr uint32_t MEGA_WATCHDOG_MS = 30000;

// Stepper tuning: speed (Hz), acceleration (Hz/s), current (mA), distance.
constexpr uint32_t X_SPEED_MAX_HZ = 800; // TODO: calibrate
constexpr uint32_t X_ACCELERATION = 1600; // TODO: calibrate
constexpr uint16_t X_CURRENT_MA = 900; // TODO: calibrate
constexpr int32_t X_DISTANCE_STEPS_PER_SLOT = 200; // TODO: calibrate
constexpr int32_t X_STEPS_PER_SLOT = X_DISTANCE_STEPS_PER_SLOT; // TODO: calibrate
constexpr uint32_t Y_SPEED_MAX_HZ = 800; // TODO: calibrate
constexpr uint32_t Y_ACCELERATION = 1600; // TODO: calibrate
constexpr uint16_t Y_CURRENT_MA = 900; // TODO: calibrate
constexpr int32_t Y_DISTANCE_STEPS_PER_SHELF = 300; // TODO: calibrate
constexpr int32_t Y_STEPS_PER_SHELF = Y_DISTANCE_STEPS_PER_SHELF; // TODO: calibrate
constexpr uint32_t CONVEYOR_SPEED_MAX_HZ = 800; // TODO: calibrate
constexpr uint32_t CONVEYOR_ACCELERATION = 1600; // TODO: calibrate
constexpr uint16_t CONVEYOR_CURRENT_MA = 900; // TODO: calibrate
constexpr int32_t CONVEYOR_DISTANCE_STEPS_PER_COLUMN = 400; // TODO: calibrate
constexpr int32_t CONVEYOR_STEPS_PER_COLUMN = CONVEYOR_DISTANCE_STEPS_PER_COLUMN; // TODO: calibrate

// Servo tuning: speed (Hz), acceleration, current (mA via driver Vref where fitted), distance.
constexpr uint16_t Z_SPEED_MAX_HZ = 90; // TODO: calibrate
constexpr uint16_t Z_ACCELERATION = 180; // TODO: calibrate
constexpr uint16_t Z_CURRENT_MA = 0; // TODO: calibrate
constexpr uint16_t Z_DISTANCE_DEG = 90; // TODO: calibrate
constexpr uint16_t GRIP_SPEED_MAX_HZ = 90; // TODO: calibrate
constexpr uint16_t GRIP_ACCELERATION = 180; // TODO: calibrate
constexpr uint16_t GRIP_CURRENT_MA = 0; // TODO: calibrate
constexpr uint16_t GRIP_DISTANCE_DEG = 90; // TODO: calibrate
constexpr uint16_t DOOR_SPEED_MAX_HZ = 90; // TODO: calibrate
constexpr uint16_t DOOR_ACCELERATION = 180; // TODO: calibrate
constexpr uint16_t DOOR_CURRENT_MA = 0; // TODO: calibrate
constexpr uint16_t DOOR_DISTANCE_DEG = 90; // TODO: calibrate
constexpr uint16_t DOOR_CLOSED_DEG = 0; // TODO: calibrate
constexpr uint16_t DOOR_OPEN_DEG = DOOR_DISTANCE_DEG; // TODO: calibrate

constexpr uint16_t Z_UP_DEG = Z_DISTANCE_DEG; // TODO: calibrate
constexpr uint16_t Z_DOWN_DEG = 0; // TODO: calibrate
constexpr uint16_t GRIP_OPEN_DEG = 0; // TODO: calibrate
constexpr uint16_t GRIP_CLOSE_DEG = GRIP_DISTANCE_DEG; // TODO: calibrate
constexpr uint16_t GRIP_HOLD_MS = 200; // TODO: calibrate
constexpr uint16_t READY_PULSE_MS = 100; // TODO: calibrate
constexpr uint16_t CMD_MAX_LENGTH = 96; // TODO: calibrate

}  // namespace revov