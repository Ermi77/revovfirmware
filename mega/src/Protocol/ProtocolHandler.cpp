#include "ProtocolHandler.h"

#include "../Config.h"
#include "../Motion/Axes.h"
#include "../EndEffector/Gripper.h"
#include "../EndEffector/Door.h"
#include "../Shelf/Conveyor.h"
#include "../Homing/Home.h"
#include "../Protocol/PinReader.h"
#include "../Core/StateMachine.h"
#include "../ServiceMode/ServiceMode.h"

namespace revov {

namespace {
using namespace revov;
uint8_t lastDir = 0;
uint8_t lastData = 0;
bool lastStrobe = false;
bool commandPending = false;
bool orderActive = false;
bool homeCommandPending = false;  // Track if HOME command is awaiting completion
}

void ph_init() {
    lastStrobe = false;
    commandPending = false;
    orderActive = false;
    homeCommandPending = false;
}

void ph_update() {
#ifdef ARDUINO
    bool strobe = digitalRead(PIN_STROBE) == HIGH;
    if (strobe && !lastStrobe) {
        if (svc_isActive()) {
            Serial.println(F("[PH] UNEXPECTED: primitive received during service - dropped"));
        } else {
            uint8_t dir = digitalRead(PIN_DIR);
            uint8_t data = (digitalRead(PIN_DATA0) << 0) | (digitalRead(PIN_DATA1) << 1) | 
                           (digitalRead(PIN_DATA2) << 2) | (digitalRead(PIN_DATA3) << 3);
            
            lastDir = dir;
            lastData = data;
            commandPending = true;
        }
    }
    lastStrobe = strobe;
#endif

    if (commandPending) {
        commandPending = false;
        pr_noteCommandReceived();
        
        // HOME command: start homing, defer READY
        if (lastDir == DIR_Y && lastData == ACTION_HOME) {
            home_all(HomeSource::ESP32);
            homeCommandPending = true;
            return;  // CRITICAL: Return immediately - NO READY pulse here
        }
        
        // All other commands
        if (lastDir == DIR_X) {
            if (lastData >= X_SLOT_FIRST && lastData <= X_SLOT_LAST) {
                ax_moveX(lastData + 1);
            } else if (lastData == ORDER_START) {
                orderActive = true;
                Serial.println(F("[PH] ORDER_START received"));
            } else if (lastData == ORDER_END) {
                orderActive = false;
                Serial.println(F("[PH] ORDER_END received"));
            }
        } else if (lastDir == DIR_Y) {
            if (lastData >= Y_SHELF_FIRST && lastData <= Y_SHELF_LAST) {
                ax_moveY(lastData + 1);
            } else if (lastData == ACTION_PICK) {
                grip_pick();
            } else if (lastData == ACTION_PLACE) {
                grip_place();
            } else if (lastData == ACTION_DOOR_OPEN) {
                door_open();
            } else if (lastData == ACTION_DOOR_CLOSE) {
                door_close();
            } else if (lastData >= ACTION_CONVEYOR_FIRST && lastData <= ACTION_CONVEYOR_LAST) {
                uint8_t shelf = lastData - ACTION_CONVEYOR_FIRST + 1;
                conv_advance(shelf);
            }
        }
        
        // Pulse READY for non-HOME commands
        pr_pulseReady();
    }
}

void ph_checkHomingComplete() {
    if (homeCommandPending && home_checkAndClearComplete(HomeSource::ESP32)) {
        homeCommandPending = false;
        pr_pulseReady();  // Single READY when homing actually completes
        Serial.println(F("[PH] HOME complete - READY sent"));
    }
}

bool ph_isOrderActive() {
    return orderActive;
}

}  // namespace revov