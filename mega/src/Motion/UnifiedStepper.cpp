#include "UnifiedStepper.h"

#include "StepperAxis.h"

#ifdef ARDUINO
#include <Arduino.h>
#endif

namespace revov {

namespace {
using namespace revov;

struct StepperMotor {
    StepperAxis axis;
    uint8_t stepPin = 255;
    uint8_t dirPin = 255;
    uint8_t enablePin = 255;
    uint16_t microsteps = 1;
    uint16_t pulseWidthUs = 5;
    uint32_t stepsPerRev = 3200;
    bool initialized = false;
    bool enabled = false;
};

StepperMotor motors[MAX_STEPPERS];
uint8_t motorCount = 0;

inline uint32_t rpmToHz(float rpm, uint32_t stepsPerRev, uint16_t microsteps) {
    return static_cast<uint32_t>((rpm / 60.0f) * stepsPerRev * microsteps);
}

inline float hzToRpm(uint32_t hz, uint32_t stepsPerRev, uint16_t microsteps) {
    return (hz * 60.0f) / (stepsPerRev * microsteps);
}

}  // namespace

uint8_t stepperInit(uint8_t stepPin, uint8_t dirPin, uint8_t enablePin,
                    uint16_t microsteps, uint16_t pulseWidthUs,
                    uint32_t stepsPerRev, uint32_t maxSpeedHz,
                    uint32_t acceleration) {
    if (motorCount >= MAX_STEPPERS) return 255;
    if (stepPin >= 255 || dirPin >= 255) return 255;

    uint8_t index = motorCount;
    StepperMotor& m = motors[index];

    m.stepPin = stepPin;
    m.dirPin = dirPin;
    m.enablePin = enablePin;
    m.microsteps = microsteps ? microsteps : 1;
    m.pulseWidthUs = pulseWidthUs ? pulseWidthUs : 5;
    m.stepsPerRev = stepsPerRev ? stepsPerRev : 3200;

    m.axis.configure(stepPin, dirPin, enablePin, "unified");
    m.axis.setSpeed(maxSpeedHz);
    m.axis.setAcceleration(acceleration);
    m.axis.init();

    m.initialized = true;
    m.enabled = false;
    motorCount++;

    return index;
}

bool stepperMotor(uint8_t stepPin, uint8_t dirPin, uint8_t enablePin,
                  uint16_t microsteps, uint16_t pulseWidthUs,
                  StepperAction action, long value) {
    // Find or create motor with these pins
    uint8_t index = 255;
    for (uint8_t i = 0; i < motorCount; i++) {
        if (motors[i].stepPin == stepPin && motors[i].dirPin == dirPin) {
            index = i;
            break;
        }
    }

    if (index == 255) {
        index = stepperInit(stepPin, dirPin, enablePin, microsteps, pulseWidthUs);
        if (index == 255) return false;
    }

    StepperMotor& m = motors[index];
    if (!m.initialized) return false;

    switch (action) {
        case StepperAction::MOVE_RELATIVE:
            m.axis.move(value);
            m.enabled = true;
            m.axis.enable(true);
            return true;

        case StepperAction::MOVE_ABSOLUTE:
            m.axis.moveTo(value);
            m.enabled = true;
            m.axis.enable(true);
            return true;

        case StepperAction::SET_SPEED: {
            uint32_t hz = rpmToHz(static_cast<float>(value), m.stepsPerRev, m.microsteps);
            m.axis.setSpeed(hz);
            return true;
        }

        case StepperAction::SET_ACCEL:
            m.axis.setAcceleration(static_cast<uint32_t>(value));
            return true;

        case StepperAction::ENABLE:
            m.enabled = value != 0;
            m.axis.enable(m.enabled);
            return true;

        case StepperAction::STOP:
            m.axis.stop();
            m.enabled = false;
            return true;

        case StepperAction::ZERO:
            m.axis.setPosition(0);
            return true;

        case StepperAction::GET_POSITION:
            // Value is ignored, position returned via reference or global
            // For this interface, we just return true
            return true;

        default:
            return false;
    }
}

bool stepperMove(uint8_t motorIndex, long steps) {
    if (motorIndex >= motorCount) return false;
    StepperMotor& m = motors[motorIndex];
    if (!m.initialized) return false;
    m.axis.move(steps);
    m.enabled = true;
    m.axis.enable(true);
    return true;
}

bool stepperMoveTo(uint8_t motorIndex, long position) {
    if (motorIndex >= motorCount) return false;
    StepperMotor& m = motors[motorIndex];
    if (!m.initialized) return false;
    m.axis.moveTo(position);
    m.enabled = true;
    m.axis.enable(true);
    return true;
}

bool stepperSetSpeed(uint8_t motorIndex, float rpm) {
    if (motorIndex >= motorCount) return false;
    StepperMotor& m = motors[motorIndex];
    if (!m.initialized) return false;
    uint32_t hz = rpmToHz(rpm, m.stepsPerRev, m.microsteps);
    m.axis.setSpeed(hz);
    return true;
}

bool stepperSetAcceleration(uint8_t motorIndex, uint32_t accel) {
    if (motorIndex >= motorCount) return false;
    StepperMotor& m = motors[motorIndex];
    if (!m.initialized) return false;
    m.axis.setAcceleration(accel);
    return true;
}

bool stepperEnable(uint8_t motorIndex, bool enabled) {
    if (motorIndex >= motorCount) return false;
    StepperMotor& m = motors[motorIndex];
    if (!m.initialized) return false;
    m.enabled = enabled;
    m.axis.enable(enabled);
    return true;
}

bool stepperStop(uint8_t motorIndex) {
    if (motorIndex >= motorCount) return false;
    StepperMotor& m = motors[motorIndex];
    if (!m.initialized) return false;
    m.axis.stop();
    m.enabled = false;
    return true;
}

bool stepperZero(uint8_t motorIndex) {
    if (motorIndex >= motorCount) return false;
    StepperMotor& m = motors[motorIndex];
    if (!m.initialized) return false;
    m.axis.setPosition(0);
    return true;
}

long stepperGetPosition(uint8_t motorIndex) {
    if (motorIndex >= motorCount) return 0;
    StepperMotor& m = motors[motorIndex];
    if (!m.initialized) return 0;
    return m.axis.position();
}

bool stepperIsBusy(uint8_t motorIndex) {
    if (motorIndex >= motorCount) return false;
    StepperMotor& m = motors[motorIndex];
    if (!m.initialized) return false;
    return m.axis.isBusy();
}

void steppersUpdate(uint32_t nowUs) {
    for (uint8_t i = 0; i < motorCount; i++) {
        if (motors[i].initialized) {
            motors[i].axis.update(nowUs);
        }
    }
}

}  // namespace revov