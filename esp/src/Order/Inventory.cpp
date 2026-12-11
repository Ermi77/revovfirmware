#include "Inventory.h"

#include "../../shared/RevoVProtocol.h"

namespace revov {

namespace {
uint8_t nextSlots[SHELF_COUNT]{};
// The row serves slots 1..SLOTS_PER_SHELF, so every
// shelf starts at the first slot.
struct Initializer {
    Initializer() {
        for (uint8_t i = 0; i < SHELF_COUNT; ++i) {
            nextSlots[i] = SLOT_FIRST;
        }
    }
} initializer;
}

uint8_t inv_nextSlot(uint8_t shelfId) {
    if (shelfId >= SHELF_COUNT) return 0;
    return nextSlots[shelfId];
}

bool inv_shouldAdvance(uint8_t shelfId) {
    // CONVEYOR_RULE: "greater than or equal" comparison.
    // The row serves slots 1..10. After slot 10 is dispensed,
    // nextSlot becomes 11; we advance when nextSlot >= 10 (i.e.,
    // at the boundary after the last valid slot).
    return inv_nextSlot(shelfId) >= SLOTS_PER_SHELF;
}

void inv_resetSlots(uint8_t shelfId) {
    if (shelfId < SHELF_COUNT) {
        nextSlots[shelfId] = SLOT_FIRST;
    }
}

void inv_setNextSlot(uint8_t shelfId, uint8_t slot) {
    // The counter passes SLOTS_PER_SHELF (10) once the
    // last slot is dispensed; the conveyor rule then
    // wraps the row back to the first slot, so the
    // transient value SLOTS_PER_SHELF + 1 is stored.
    if (shelfId < SHELF_COUNT &&
        slot >= SLOT_FIRST && slot <= SLOTS_PER_SHELF + 1) {
        nextSlots[shelfId] = slot;
    }
}

void inv_resetAll() {
    for (uint8_t i = 0; i < SHELF_COUNT; ++i) nextSlots[i] = SLOT_FIRST;
}

}  // namespace revov
