#include <Arduino.h>

#include "Config.h"
#include "Core/Scheduler.h"
#include "Core/StateMachine.h"
#include "EndEffector/Door.h"
#include "EndEffector/Gripper.h"
#include "Homing/Home.h"
#include "Motion/Axes.h"
#include "Motion/MultiStepper.h"
#include "Motion/ServoController.h"
#include "Motion/UnifiedStepper.h"
#include "Motion/UnifiedServo.h"
#include "Protocol/PinReader.h"
#include "Protocol/ProtocolHandler.h"
#include "Shelf/Conveyor.h"
#include "ServiceMode/ServiceMode.h"

using namespace revov;

void setup() {
    Serial.begin(115200);
    revov::pr_init();
    revov::kp_init();
    revov::ax_init();
    revov::conv_init();
    revov::door_init();
    revov::grip_init();
    revov::ms_init();
    revov::svc_init();
    revov::sm_init();
    revov::sched_init();
    revov::ph_init();

    // Initialize unified stepper motors (7 total)
    // X Axis
    revov::stepperInit(PIN_X_STEP, PIN_X_DIR, PIN_X_ENABLE, 2, 5, 3200, X_SPEED_MAX_HZ, X_ACCELERATION);
    // Y Axis (Y1/Y2 paralleled on one driver)
    revov::stepperInit(PIN_Y1_STEP, PIN_Y1_DIR, PIN_Y_ENABLE, 2, 5, 3200, Y_SPEED_MAX_HZ, Y_ACCELERATION);
    // Conveyors 1-5
    revov::stepperInit(PIN_CONVEYOR1_STEP, PIN_CONVEYOR1_DIR, PIN_CONVEYOR_ENABLE, 2, 5, 3200, CONVEYOR_SPEED_MAX_HZ, CONVEYOR_ACCELERATION);
    revov::stepperInit(PIN_CONVEYOR2_STEP, PIN_CONVEYOR2_DIR, PIN_CONVEYOR_ENABLE, 2, 5, 3200, CONVEYOR_SPEED_MAX_HZ, CONVEYOR_ACCELERATION);
    revov::stepperInit(PIN_CONVEYOR3_STEP, PIN_CONVEYOR3_DIR, PIN_CONVEYOR_ENABLE, 2, 5, 3200, CONVEYOR_SPEED_MAX_HZ, CONVEYOR_ACCELERATION);
    revov::stepperInit(PIN_CONVEYOR4_STEP, PIN_CONVEYOR4_DIR, PIN_CONVEYOR_ENABLE, 2, 5, 3200, CONVEYOR_SPEED_MAX_HZ, CONVEYOR_ACCELERATION);
    revov::stepperInit(PIN_CONVEYOR5_STEP, PIN_CONVEYOR5_DIR, PIN_CONVEYOR_ENABLE, 2, 5, 3200, CONVEYOR_SPEED_MAX_HZ, CONVEYOR_ACCELERATION);

    // Initialize unified servo motors (3 total)
    // Gripper servo
    revov::servoInit(PIN_GRIPPER_SERVO, 0, 180, 90, GRIP_OPEN_DEG);
    // Z servo
    revov::servoInit(PIN_Z_SERVO, 0, 180, 90, Z_UP_DEG);
    // Door servo
    revov::servoInit(PIN_DOOR_SERVO, 0, 180, 90, DOOR_CLOSED_DEG);
}

void loop() {
    revov::ms_handleSerial();
    revov::svc_update();
    if (!revov::svc_isActive()) {
        revov::ms_update();
        revov::sm_update();
        revov::ph_update();
    }
    revov::svc_handleSerial();
    revov::ph_checkHomingComplete();  // Check if homing completed and send READY
    revov::sched_update(micros());

    // Update unified motors
    revov::steppersUpdate(micros());
    revov::servosUpdate();
}