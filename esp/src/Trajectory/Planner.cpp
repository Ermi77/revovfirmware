#include "Planner.h"

#include "../../shared/RevoVProtocol.h"
#include "../Config.h"

namespace revov {
namespace {

// Tracked manipulator position. int8_t: -1 = unknown
// / needs homing. 0 = dispensing/home position.
// 1..10 = product slots for X, 1..5 = shelves for Y.
// Updated only after a READY pulse, so a primitive that
// times out and is retried never moves the tracked position.
int8_t curX_slot = -1;
int8_t curY_shelf = -1;

// Fills the fixed nine-entry plan for one drink.
// The skip flags are cleared here; the smart planner
// sets them in its filter pass.
// Parameters are display values: shelf 1..5, startSlot 1..10
void fillPlan(uint8_t shelf, uint8_t startSlot, Cmd* steps) {
    // Convert display shelf (1-5) to protocol shelf index (0-4)
    const int8_t shelfIdx = static_cast<int8_t>(shelfToProto(shelf));
    const int8_t dispenseShelfIdx = static_cast<int8_t>(shelfToProto(DISPENSING_SHELF));
    // Convert display startSlot (1-10) to protocol (0-9)
    const int8_t startSlotProto = static_cast<int8_t>(slotToProto(startSlot));
    
    steps[0] = {'X', startSlotProto,
                "move X to slot", false};
    steps[1] = {'Y', shelfIdx,
                "move Y to shelf", false};
    steps[2] = {'Y', ACTION_PICK, "PICK", false};
    steps[3] = {'Y', dispenseShelfIdx,
                "move Y to dispense shelf", false};
    steps[4] = {'X', X_DISPENSE,
                "move X to dispense slot", false};
    steps[5] = {'Y', ACTION_DOOR_OPEN, "DOOR OPEN", false};
    steps[6] = {'Y', ACTION_PLACE, "PLACE", false};
    steps[7] = {'Y', ACTION_DOOR_CLOSE, "DOOR CLOSE", false};
    steps[8] = {'Y', ACTION_CONVEYOR_FIRST + shelfIdx,
                "CONVEYOR CHECK", false};
}

// A Y entry is a shelf move (protocol uses 0..SHELF_COUNT-1).
// Action codes start at ACTION_PICK (5), so shelf moves are strictly below that.
bool isShelfMove(int8_t data) {
    return data < ACTION_PICK;
}

}  // namespace

uint8_t planOrder(uint8_t shelfId, uint8_t startSlot, Cmd* steps,
                   uint8_t maxSteps) {
    if (!steps || maxSteps < PLAN_SIZE || shelfId < SHELF_FIRST ||
        shelfId > SHELF_LAST || startSlot < SLOT_FIRST || startSlot > SLOT_LAST) {
        return 0;
    }
    fillPlan(shelfId, startSlot, steps);
    return PLAN_SIZE;
}

#if SMART_PLANNER

uint8_t planOrderSmart(uint8_t shelfId, uint8_t startSlot, Cmd* steps,
                        uint8_t maxSteps) {
    if (!steps || maxSteps < PLAN_SIZE || shelfId < SHELF_FIRST ||
        shelfId > SHELF_LAST || startSlot < SLOT_FIRST || startSlot > SLOT_LAST) {
        return 0;
    }
    fillPlan(shelfId, startSlot, steps);
    // Filter pass: forward-simulate the plan against
    // the tracked position. A move whose target already
    // equals the position is a no-op and is flagged for
    // skipping; the simulation advances only on sent
    // moves, so each entry is judged at the position the
    // machine will actually be in when it runs. The
    // predicate is the one pl_shouldMoveX /
    // pl_shouldMoveY expose, applied to the simulated
    // position: an unknown position (-1) never equals a
    // valid target, so it always moves.
    int8_t x = curX_slot;
    int8_t y = curY_shelf;
    uint8_t sent = 0;
    for (uint8_t i = 0; i < PLAN_SIZE; ++i) {
        Cmd& step = steps[i];
        if (step.axis == 'X') {
            // step.data is protocol (0..9), convert to display (0..10) for comparison
            // 0 = dispensing, 1..10 = slots
            int8_t targetDisplay = static_cast<int8_t>(slotFromProto(step.data));
            if (x != targetDisplay) {
                x = targetDisplay;
                ++sent;
            } else {
                step.skip = true;
            }
        } else if (isShelfMove(step.data)) {
            // step.data is protocol shelf (0..4), convert to display (0..5)
            // 0 = home, 1..5 = shelves
            int8_t targetDisplay = static_cast<int8_t>(shelfFromProto(step.data));
            if (y != targetDisplay) {
                y = targetDisplay;
                ++sent;
            } else {
                step.skip = true;
            }
        } else {
            // Action commands (PICK, PLACE, door, conveyor check) always
            // run and are never skipped.
            ++sent;
        }
    }
    return sent;
}

void pl_resetTracking() {
    // Boot and E-stop: the position is
    // unknown until endstops or a settled move confirm
    // it. Never trust stale tracking after a home.
    curX_slot = -1;
    curY_shelf = -1;
}

void pl_setHomedPosition() {
    // After homing: X=0 (dispensing), Y=0 (home)
    curX_slot = 0;
    curY_shelf = 0;
}

void pl_noteSettled(uint8_t dir, uint8_t data) {
    if (dir == DIR_X) {
        // data is protocol (0..9), store as display (0..10)
        // 0 = dispensing, 1..10 = slots
        curX_slot = static_cast<int8_t>(slotFromProto(data));
        return;
    }
    // Only a shelf move changes the Y position; action
    // codes (PICK, PLACE, door) leave the manipulator
    // on the same shelf.
    if (isShelfMove(static_cast<int8_t>(data))) {
        // data is protocol shelf (0..4), store as display (0..5)
        // 0 = home, 1..5 = shelves
        curY_shelf = static_cast<int8_t>(shelfFromProto(data));
    }
}

void pl_noteConveyorSettled() {
    // The belt shifted every column by one slot, so the
    // X column mapping resets to the dispensing area.
    // The manipulator itself did not move: the shelf it
    // sits on is unchanged.
    curX_slot = static_cast<int8_t>(slotFromProto(DISPENSING_X_POSITION));
}

bool pl_shouldMoveX(int8_t targetSlot) {
    // targetSlot is display (0..10) where 0 = dispensing
    return curX_slot != targetSlot;
}

bool pl_shouldMoveY(int8_t targetShelf) {
    // targetShelf is display (0..5) where 0 = home
    return curY_shelf != targetShelf;
}

int8_t pl_curXSlot() { return curX_slot; }

int8_t pl_curYShelf() { return curY_shelf; }

#endif  // SMART_PLANNER

}  // namespace revov
