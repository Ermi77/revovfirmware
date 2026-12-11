#pragma once

#ifdef ARDUINO
#include <Arduino.h>
#endif

namespace revov {

// Stepper action types
enum class StepperAction : uint8_t {
    MOVE_RELATIVE = 0,   // Move relative steps (positive/negative)
    MOVE_ABSOLUTE = 1,   // Move to absolute position
    SET_SPEED = 2,       // Set speed in RPM
    SET_ACCEL = 3,       // Set acceleration in steps/s^2
    ENABLE = 4,          // Enable/disable motor
    STOP = 5,            // Stop immediately
    ZERO = 6,            // Zero position counter
    GET_POSITION = 7     // Get current position
};

// Unified stepper motor function
// Parameters:
//   stepPin       - Pulse/Step pin number
//   dirPin        - Direction pin number
//   enablePin     - Enable pin number (255 if not used)
//   microsteps    - Microstepping setting (e.g., 2 for 1/2 step, 16 for 1/16 step)
//   pulseWidthUs  - Pulse width in microseconds (minimum high time)
//   action        - Action to perform (from StepperAction enum)
//   value         - Action-specific value (steps, RPM, acceleration, etc.)
// Returns: true if action accepted, false if invalid parameters
bool stepperMotor(uint8_t stepPin, uint8_t dirPin, uint8_t enablePin,
                  uint16_t microsteps, uint16_t pulseWidthUs,
                  StepperAction action, long value = 0);

// Initialize a stepper motor (call once per motor in setup)
// Returns motor index (0-6) for later reference, or 255 if failed
uint8_t stepperInit(uint8_t stepPin, uint8_t dirPin, uint8_t enablePin,
                    uint16_t microsteps, uint16_t pulseWidthUs,
                    uint32_t stepsPerRev = 3200, uint32_t maxSpeedHz = 800,
                    uint32_t acceleration = 1600);

// Move stepper by relative steps (non-blocking, uses update)
// motorIndex: index returned by stepperInit
// steps: positive = forward, negative = reverse
// Returns true if move started
bool stepperMove(uint8_t motorIndex, long steps);

// Move stepper to absolute position
bool stepperMoveTo(uint8_t motorIndex, long position);

// Set speed in RPM
bool stepperSetSpeed(uint8_t motorIndex, float rpm);

// Set acceleration in steps/s^2
bool stepperSetAcceleration(uint8_t motorIndex, uint32_t accel);

// Enable/disable motor
bool stepperEnable(uint8_t motorIndex, bool enabled);

// Stop motor immediately
bool stepperStop(uint8_t motorIndex);

// Zero position counter
bool stepperZero(uint8_t motorIndex);

// Get current position in steps
long stepperGetPosition(uint8_t motorIndex);

// Check if motor is busy moving
bool stepperIsBusy(uint8_t motorIndex);

// Update all steppers (call from main loop with micros())
void steppersUpdate(uint32_t nowUs);

// Maximum number of stepper motors supported
constexpr uint8_t MAX_STEPPERS = 7;

}  // namespace revov