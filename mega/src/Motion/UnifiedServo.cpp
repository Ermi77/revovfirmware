#include "UnifiedServo.h"

#ifdef ARDUINO
#include <Servo.h>
#include <Arduino.h>
#endif

namespace revov {

namespace {
using namespace revov;

struct ServoMotor {
    #ifdef ARDUINO
    Servo servo;
    #endif
    uint8_t pin = 255;
    uint8_t minAngle = 0;
    uint8_t maxAngle = 180;
    uint16_t speedDPS = 90;
    float currentAngle = 90.0f;
    float targetAngle = 90.0f;
    uint32_t lastUpdateMs = 0;
    bool initialized = false;
    bool attached = false;
};

ServoMotor servos[MAX_UNIFIED_SERVOS];
uint8_t servoCount = 0;

inline void writeServo(uint8_t index, int angle) {
    #ifdef ARDUINO
    if (servos[index].attached) {
        servos[index].servo.write(angle);
    }
    #endif
}

inline bool updateServoPosition(uint8_t index) {
    ServoMotor& s = servos[index];
    if (s.currentAngle == s.targetAngle || s.speedDPS == 0) return true;

    uint32_t now = millis();
    uint32_t dt = now - s.lastUpdateMs;
    if (dt == 0) return false;
    s.lastUpdateMs = now;

    float step = s.speedDPS * (dt / 1000.0f);
    float diff = s.targetAngle - s.currentAngle;
    float absDiff = diff > 0 ? diff : -diff;

    if (step > absDiff) step = absDiff;
    s.currentAngle += (diff > 0) ? step : -step;

    int angle = static_cast<int>(s.currentAngle + 0.5f);
    writeServo(index, angle);

    return s.currentAngle == s.targetAngle;
}

}  // namespace

uint8_t servoInit(uint8_t servoPin, uint8_t minAngle, uint8_t maxAngle,
                  uint16_t speedDPS, uint16_t startAngle) {
    if (servoCount >= MAX_UNIFIED_SERVOS) return 255;
    if (servoPin >= 255) return 255;

    uint8_t index = servoCount;
    ServoMotor& s = servos[index];

    s.pin = servoPin;
    s.minAngle = minAngle;
    s.maxAngle = maxAngle;
    s.speedDPS = speedDPS ? speedDPS : 90;
    s.currentAngle = startAngle;
    s.targetAngle = startAngle;
    s.lastUpdateMs = millis();

    #ifdef ARDUINO
    s.servo.attach(servoPin);
    s.servo.write(startAngle);
    s.attached = true;
    #endif

    s.initialized = true;
    servoCount++;

    return index;
}

bool servoMotor(uint8_t servoPin, uint8_t minAngle, uint8_t maxAngle,
                uint16_t speedDPS, ServoAction action,
                int16_t value, int16_t value2) {
    // Find or create servo with this pin
    uint8_t index = 255;
    for (uint8_t i = 0; i < servoCount; i++) {
        if (servos[i].pin == servoPin) {
            index = i;
            break;
        }
    }

    if (index == 255) {
        index = servoInit(servoPin, minAngle, maxAngle, speedDPS);
        if (index == 255) return false;
    }

    ServoMotor& s = servos[index];
    if (!s.initialized) return false;

    // Update speed if provided
    if (speedDPS > 0) s.speedDPS = speedDPS;

    switch (action) {
        case ServoAction::MOVE_TO: {
            int angle = value;
            if (angle < s.minAngle) angle = s.minAngle;
            if (angle > s.maxAngle) angle = s.maxAngle;
            s.targetAngle = angle;
            s.lastUpdateMs = millis();
            return true;
        }

        case ServoAction::MOVE_BY: {
            int newAngle = static_cast<int>(s.currentAngle) + value;
            if (newAngle < s.minAngle) newAngle = s.minAngle;
            if (newAngle > s.maxAngle) newAngle = s.maxAngle;
            s.targetAngle = newAngle;
            s.lastUpdateMs = millis();
            return true;
        }

        case ServoAction::SET_SPEED:
            s.speedDPS = static_cast<uint16_t>(value);
            return true;

        case ServoAction::STOP:
            s.targetAngle = s.currentAngle;
            return true;

        case ServoAction::SET_LIMITS: {
            uint8_t minA = static_cast<uint8_t>(value);
            uint8_t maxA = static_cast<uint8_t>(value2);
            if (minA > maxA) return false;
            s.minAngle = minA;
            s.maxAngle = maxA;
            // Clamp current/target
            if (s.currentAngle < minA) s.currentAngle = minA;
            if (s.currentAngle > maxA) s.currentAngle = maxA;
            if (s.targetAngle < minA) s.targetAngle = minA;
            if (s.targetAngle > maxA) s.targetAngle = maxA;
            writeServo(index, static_cast<int>(s.currentAngle + 0.5f));
            return true;
        }

        case ServoAction::GRIP_OPEN:
            s.targetAngle = s.maxAngle;
            s.lastUpdateMs = millis();
            return true;

        case ServoAction::GRIP_CLOSE:
            s.targetAngle = s.minAngle;
            s.lastUpdateMs = millis();
            return true;

        case ServoAction::GRIP_GRAB:
            s.targetAngle = s.minAngle;
            s.lastUpdateMs = millis();
            return true;

        case ServoAction::GRIP_RELEASE:
            s.targetAngle = s.maxAngle;
            s.lastUpdateMs = millis();
            return true;

        case ServoAction::Z_UP:
            s.targetAngle = s.maxAngle;
            s.lastUpdateMs = millis();
            return true;

        case ServoAction::Z_DOWN:
            s.targetAngle = s.minAngle;
            s.lastUpdateMs = millis();
            return true;

        case ServoAction::Z_HOME:
            s.targetAngle = (s.minAngle + s.maxAngle) / 2;
            s.lastUpdateMs = millis();
            return true;

        case ServoAction::DOOR_OPEN:
            s.targetAngle = s.maxAngle;
            s.lastUpdateMs = millis();
            return true;

        case ServoAction::DOOR_CLOSE:
            s.targetAngle = s.minAngle;
            s.lastUpdateMs = millis();
            return true;

        case ServoAction::PICK_SEQUENCE:
        case ServoAction::PLACE_SEQUENCE:
            // These require two servos, handled by servoPick/servoPlace
            return false;

        default:
            return false;
    }
}

bool servoMoveTo(uint8_t servoIndex, int angle) {
    if (servoIndex >= servoCount) return false;
    ServoMotor& s = servos[servoIndex];
    if (!s.initialized) return false;
    if (angle < s.minAngle) angle = s.minAngle;
    if (angle > s.maxAngle) angle = s.maxAngle;
    s.targetAngle = angle;
    s.lastUpdateMs = millis();
    return true;
}

bool servoMoveBy(uint8_t servoIndex, int16_t deltaDegrees) {
    if (servoIndex >= servoCount) return false;
    ServoMotor& s = servos[servoIndex];
    if (!s.initialized) return false;
    int newAngle = static_cast<int>(s.currentAngle) + deltaDegrees;
    if (newAngle < s.minAngle) newAngle = s.minAngle;
    if (newAngle > s.maxAngle) newAngle = s.maxAngle;
    s.targetAngle = newAngle;
    s.lastUpdateMs = millis();
    return true;
}

bool servoSetSpeed(uint8_t servoIndex, uint16_t speedDPS) {
    if (servoIndex >= servoCount) return false;
    ServoMotor& s = servos[servoIndex];
    if (!s.initialized) return false;
    s.speedDPS = speedDPS;
    return true;
}

bool servoStop(uint8_t servoIndex) {
    if (servoIndex >= servoCount) return false;
    ServoMotor& s = servos[servoIndex];
    if (!s.initialized) return false;
    s.targetAngle = s.currentAngle;
    return true;
}

bool servoSetLimits(uint8_t servoIndex, uint8_t minAngle, uint8_t maxAngle) {
    if (servoIndex >= servoCount) return false;
    if (minAngle > maxAngle) return false;
    ServoMotor& s = servos[servoIndex];
    if (!s.initialized) return false;
    s.minAngle = minAngle;
    s.maxAngle = maxAngle;
    if (s.currentAngle < minAngle) s.currentAngle = minAngle;
    if (s.currentAngle > maxAngle) s.currentAngle = maxAngle;
    if (s.targetAngle < minAngle) s.targetAngle = minAngle;
    if (s.targetAngle > maxAngle) s.targetAngle = maxAngle;
    writeServo(servoIndex, static_cast<int>(s.currentAngle + 0.5f));
    return true;
}

int servoGetAngle(uint8_t servoIndex) {
    if (servoIndex >= servoCount) return 0;
    return static_cast<int>(servos[servoIndex].currentAngle + 0.5f);
}

int servoGetTarget(uint8_t servoIndex) {
    if (servoIndex >= servoCount) return 0;
    return static_cast<int>(servos[servoIndex].targetAngle + 0.5f);
}

bool servoIsMoving(uint8_t servoIndex) {
    if (servoIndex >= servoCount) return false;
    ServoMotor& s = servos[servoIndex];
    return s.currentAngle != s.targetAngle && s.speedDPS > 0;
}

bool servoGripperAction(uint8_t servoIndex, ServoAction action) {
    if (servoIndex >= servoCount) return false;
    ServoMotor& s = servos[servoIndex];
    if (!s.initialized) return false;

    switch (action) {
        case ServoAction::GRIP_OPEN:
            s.targetAngle = s.maxAngle;
            s.lastUpdateMs = millis();
            return true;
        case ServoAction::GRIP_CLOSE:
            s.targetAngle = s.minAngle;
            s.lastUpdateMs = millis();
            return true;
        case ServoAction::GRIP_GRAB:
            s.targetAngle = s.minAngle;
            s.lastUpdateMs = millis();
            return true;
        case ServoAction::GRIP_RELEASE:
            s.targetAngle = s.maxAngle;
            s.lastUpdateMs = millis();
            return true;
        default:
            return false;
    }
}

bool servoZAction(uint8_t servoIndex, ServoAction action) {
    if (servoIndex >= servoCount) return false;
    ServoMotor& s = servos[servoIndex];
    if (!s.initialized) return false;

    switch (action) {
        case ServoAction::Z_UP:
            s.targetAngle = s.maxAngle;
            s.lastUpdateMs = millis();
            return true;
        case ServoAction::Z_DOWN:
            s.targetAngle = s.minAngle;
            s.lastUpdateMs = millis();
            return true;
        case ServoAction::Z_HOME:
            s.targetAngle = (s.minAngle + s.maxAngle) / 2;
            s.lastUpdateMs = millis();
            return true;
        default:
            return false;
    }
}

bool servoDoorAction(uint8_t servoIndex, ServoAction action) {
    if (servoIndex >= servoCount) return false;
    ServoMotor& s = servos[servoIndex];
    if (!s.initialized) return false;

    switch (action) {
        case ServoAction::DOOR_OPEN:
            s.targetAngle = s.maxAngle;
            s.lastUpdateMs = millis();
            return true;
        case ServoAction::DOOR_CLOSE:
            s.targetAngle = s.minAngle;
            s.lastUpdateMs = millis();
            return true;
        default:
            return false;
    }
}

// Simple state machine for pick/place sequences
namespace {
enum class PickPlacePhase : uint8_t { IDLE, Z_UP, GRIP_ACTION, Z_DOWN };
PickPlacePhase pickPlacePhase = PickPlacePhase::IDLE;
uint8_t pickPlaceZIndex = 255;
uint8_t pickPlaceGripIndex = 255;
bool isPickSequence = true;
uint32_t phaseStartMs = 0;
}

bool servoPick(uint8_t zServoIndex, uint8_t gripServoIndex) {
    if (zServoIndex >= servoCount || gripServoIndex >= servoCount) return false;
    if (!servos[zServoIndex].initialized || !servos[gripServoIndex].initialized) return false;
    if (pickPlacePhase != PickPlacePhase::IDLE) return false;

    pickPlaceZIndex = zServoIndex;
    pickPlaceGripIndex = gripServoIndex;
    isPickSequence = true;
    pickPlacePhase = PickPlacePhase::Z_UP;

    // Start Z up
    servos[zServoIndex].targetAngle = servos[zServoIndex].maxAngle;
    servos[zServoIndex].lastUpdateMs = millis();
    phaseStartMs = millis();
    return true;
}

bool servoPlace(uint8_t zServoIndex, uint8_t gripServoIndex) {
    if (zServoIndex >= servoCount || gripServoIndex >= servoCount) return false;
    if (!servos[zServoIndex].initialized || !servos[gripServoIndex].initialized) return false;
    if (pickPlacePhase != PickPlacePhase::IDLE) return false;

    pickPlaceZIndex = zServoIndex;
    pickPlaceGripIndex = gripServoIndex;
    isPickSequence = false;
    pickPlacePhase = PickPlacePhase::Z_UP;

    // Start Z up
    servos[zServoIndex].targetAngle = servos[zServoIndex].maxAngle;
    servos[zServoIndex].lastUpdateMs = millis();
    phaseStartMs = millis();
    return true;
}

void servosUpdate() {
    // Update individual servos
    for (uint8_t i = 0; i < servoCount; i++) {
        if (servos[i].initialized) {
            updateServoPosition(i);
        }
    }

    // Handle pick/place sequence
    if (pickPlacePhase != PickPlacePhase::IDLE) {
        ServoMotor& z = servos[pickPlaceZIndex];
        ServoMotor& grip = servos[pickPlaceGripIndex];

        switch (pickPlacePhase) {
            case PickPlacePhase::Z_UP:
                if (z.currentAngle == z.targetAngle) {
                    // Z is up, now do grip action
                    if (isPickSequence) {
                        grip.targetAngle = grip.minAngle;  // Close grip
                    } else {
                        grip.targetAngle = grip.maxAngle;  // Open grip
                    }
                    grip.lastUpdateMs = millis();
                    pickPlacePhase = PickPlacePhase::GRIP_ACTION;
                    phaseStartMs = millis();
                }
                break;

            case PickPlacePhase::GRIP_ACTION:
                if (grip.currentAngle == grip.targetAngle) {
                    // Grip action done, move Z down
                    z.targetAngle = z.minAngle;
                    z.lastUpdateMs = millis();
                    pickPlacePhase = PickPlacePhase::Z_DOWN;
                }
                break;

            case PickPlacePhase::Z_DOWN:
                if (z.currentAngle == z.targetAngle) {
                    // Sequence complete
                    pickPlacePhase = PickPlacePhase::IDLE;
                }
                break;

            default:
                pickPlacePhase = PickPlacePhase::IDLE;
                break;
        }
    }
}

}  // namespace revov