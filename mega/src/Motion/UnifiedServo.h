#pragma once

#ifdef ARDUINO
#include <Arduino.h>
#include <Servo.h>
#endif

namespace revov {

// Servo action types for gripper, door, Z-axis, etc.
enum class ServoAction : uint8_t {
    // Generic actions
    MOVE_TO = 0,         // Move to absolute angle (0-180)
    MOVE_BY = 1,         // Move relative degrees (+/-)
    SET_SPEED = 2,       // Set speed in degrees/second
    STOP = 3,            // Stop at current position
    SET_LIMITS = 4,      // Set min/max angle limits

    // Gripper-specific actions
    GRIP_OPEN = 10,      // Open gripper fully
    GRIP_CLOSE = 11,     // Close gripper fully
    GRIP_GRAB = 12,      // Close gripper onto object (grab)
    GRIP_RELEASE = 13,   // Release object (open slightly)

    // Z-axis (vertical) actions
    Z_UP = 20,           // Move Z up (retract)
    Z_DOWN = 21,         // Move Z down (extend)
    Z_HOME = 22,         // Home Z axis

    // Door actions
    DOOR_OPEN = 30,      // Open door
    DOOR_CLOSE = 31,     // Close door

    // Convenience combined actions
    PICK_SEQUENCE = 40,  // Z up -> close grip -> Z down (pick)
    PLACE_SEQUENCE = 41, // Z up -> open grip -> Z down (place)
};

// Unified servo motor function
// Parameters:
//   servoPin      - Servo signal pin number
//   minAngle      - Minimum allowed angle (0-180)
//   maxAngle      - Maximum allowed angle (0-180)
//   speedDPS      - Speed in degrees per second
//   action        - Action to perform (from ServoAction enum)
//   value         - Action-specific value (angle, speed, etc.)
//   value2        - Second value for actions needing two params (e.g., SET_LIMITS)
// Returns: true if action accepted, false if invalid parameters
bool servoMotor(uint8_t servoPin, uint8_t minAngle, uint8_t maxAngle,
                uint16_t speedDPS, ServoAction action,
                int16_t value = 0, int16_t value2 = 0);

// Initialize a servo motor (call once per servo in setup)
// Returns servo index (0-2) for later reference, or 255 if failed
uint8_t servoInit(uint8_t servoPin, uint8_t minAngle, uint8_t maxAngle,
                  uint16_t speedDPS, uint16_t startAngle = 90);

// Move servo to absolute angle (non-blocking, uses update)
// servoIndex: index returned by servoInit
// angle: target angle (0-180)
// Returns true if move started
bool servoMoveTo(uint8_t servoIndex, int angle);

// Move servo by relative degrees
bool servoMoveBy(uint8_t servoIndex, int16_t deltaDegrees);

// Set speed in degrees per second
bool servoSetSpeed(uint8_t servoIndex, uint16_t speedDPS);

// Stop servo at current position
bool servoStop(uint8_t servoIndex);

// Set angle limits
bool servoSetLimits(uint8_t servoIndex, uint8_t minAngle, uint8_t maxAngle);

// Get current angle
int servoGetAngle(uint8_t servoIndex);

// Get target angle
int servoGetTarget(uint8_t servoIndex);

// Check if servo is moving
bool servoIsMoving(uint8_t servoIndex);

// Execute gripper-specific action
// servoIndex: index of gripper servo
// action: GRIP_OPEN, GRIP_CLOSE, GRIP_GRAB, GRIP_RELEASE
bool servoGripperAction(uint8_t servoIndex, ServoAction action);

// Execute Z-axis specific action
// servoIndex: index of Z servo
// action: Z_UP, Z_DOWN, Z_HOME
bool servoZAction(uint8_t servoIndex, ServoAction action);

// Execute door-specific action
// servoIndex: index of door servo
// action: DOOR_OPEN, DOOR_CLOSE
bool servoDoorAction(uint8_t servoIndex, ServoAction action);

// Execute pick sequence (Z up -> close grip -> Z down)
// zServoIndex: index of Z servo
// gripServoIndex: index of gripper servo
bool servoPick(uint8_t zServoIndex, uint8_t gripServoIndex);

// Execute place sequence (Z up -> open grip -> Z down)
bool servoPlace(uint8_t zServoIndex, uint8_t gripServoIndex);

// Update all servos (call from main loop)
void servosUpdate();

// Maximum number of servo motors supported
constexpr uint8_t MAX_UNIFIED_SERVOS = 3;

}  // namespace revov