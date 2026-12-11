#include "EventBus.h"

#include "StateMachine.h"
#include "StateTracker.h"

#include <Arduino.h>
#include <stdio.h>
#include <string.h>

#include "../../shared/RevoVProtocol.h"

namespace revov {
namespace {
 
 // Box-drawing rule (U+2550) framing the order-received
 // and order-complete banners. Five lines of ten plus a
 // final five: 55 characters wide.
 const char ORDER_BANNER[] =
     "\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550"
     "\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550"
     "\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550"
     "\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550"
     "\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550"
     "\u2550\u2550\u2550";
 
 // The banner is the longest rendered line at 55
 // characters (165 UTF-8 bytes); the JSON envelope
 // adds the type, the escaped line, and the
 // structured fields of the block's first line.
 char lineBuf[256];
 char jsonBuf[512];
 char escapedLine[300];
 char fieldBuf[128];
 
 EventSink sink = nullptr;
 
 // Last state event pushed to the sink. The state
 // event is change-only so a dashboard is not
 // flooded with identical snapshots. The snapshot is
 // assembled from the state tracker and the state
 // machine, which own the values.
 struct Snapshot {
     uint8_t x;
     uint8_t y;
     const char* z;
     const char* zAction;
     const char* door;
     const char* led;
     const char* ledMode;
     const char* machine;
 };
 Snapshot lastSnapshot{};
 bool haveSnapshot = false;
 
 // Tracked position for FROM...TO labels
 int8_t lastXSlotForLabel = -1;
 int8_t lastYShelfForLabel = -1;
 
 // Renders the human label for a primitive with FROM...TO format.
 // Does NOT update tracking - call advanceLabelTracking after the step completes.
 void stepLabel(uint8_t dir, uint8_t data, char* out, size_t outSize) {
     if (dir == DIR_X) {
         // X moves: show FROM slot TO slot
         int8_t fromSlot = lastXSlotForLabel;
         int8_t toSlot = static_cast<int8_t>(data);
         if (fromSlot < 0) fromSlot = 0;
         snprintf(out, outSize, "Move X FROM slot %d to slot %d",
                  static_cast<int>(fromSlot), static_cast<int>(toSlot));
     } else if (data >= SHELF_FIRST && data <= SHELF_LAST) {
         // Y shelf moves: show FROM shelf TO shelf
         int8_t fromShelf = lastYShelfForLabel;
         int8_t toShelf = static_cast<int8_t>(data);
         if (fromShelf < 0) fromShelf = 0;
         snprintf(out, outSize, "Move Y FROM shelf %d to shelf %d",
                  static_cast<int>(fromShelf), static_cast<int>(toShelf));
     } else if (data == ACTION_PICK) {
         snprintf(out, outSize, "PICK");
     } else if (data == ACTION_PLACE) {
         snprintf(out, outSize, "PLACE");
     } else if (data == ACTION_DOOR_OPEN) {
         snprintf(out, outSize, "DOOR OPEN");
     } else if (data == ACTION_DOOR_CLOSE) {
         snprintf(out, outSize, "DOOR CLOSE");
     } else if (data == ACTION_HOME) {
         snprintf(out, outSize, "HOMING");
     } else if (data >= ACTION_CONVEYOR_FIRST &&
                data <= ACTION_CONVEYOR_LAST) {
         snprintf(out, outSize, "CONVEYOR CHECK");
     } else {
         snprintf(out, outSize, "Move Y %u",
                  static_cast<unsigned>(data));
     }
 }
 
 // Call after a step completes to advance the tracking position
 void advanceLabelTracking(uint8_t dir, uint8_t data) {
     if (dir == DIR_X) {
         lastXSlotForLabel = static_cast<int8_t>(data);
     } else if (data >= SHELF_FIRST && data <= SHELF_LAST) {
         lastYShelfForLabel = static_cast<int8_t>(data);
     }
 }
 
 void resetLabelTracking() {
     lastXSlotForLabel = -1;
     lastYShelfForLabel = -1;
 }
 
 // Copies src into out as a JSON string literal,
 // escaping the characters that would break the
 // enclosing message.
 void jsonEscape(const char* src, char* out, size_t outSize) {
     size_t used = 0;
     if (outSize < 2) {
         if (outSize != 0) out[0] = '\0';
         return;
     }
     if (src == nullptr) src = "";
     out[used++] = '"';
     for (const char* p = src; *p != '\0' && used + 7 < outSize; ++p) {
         const unsigned char c = static_cast<unsigned char>(*p);
         switch (c) {
         case '"':
             out[used++] = '\\';
             out[used++] = '"';
             break;
         case '\\':
             out[used++] = '\\';
             out[used++] = '\\';
             break;
         case '\n':
             out[used++] = '\\';
             out[used++] = 'n';
             break;
         case '\r':
             out[used++] = '\\';
             out[used++] = 'r';
             break;
         case '\t':
             out[used++] = '\\';
             out[used++] = 't';
             break;
         default:
             if (c < 0x20) {
                 used += static_cast<size_t>(
                     snprintf(out + used, outSize - used, "\\u%04x", c));
             } else {
                 out[used++] = static_cast<char>(c);
             }
             break;
         }
     }
     out[used++] = '"';
     out[used] = '\0';
 }
 
 // Fan-out. The line is printed to the serial monitor
 // once; the JSON message is handed to the registered
 // sink. Events without a line skip the monitor.
 void emitEvent(const char* type, const char* line,
                const char* fields) {
     if (line != nullptr) Serial.println(line);
     if (sink == nullptr) return;
     jsonEscape(line, escapedLine, sizeof(escapedLine));
     snprintf(jsonBuf, sizeof(jsonBuf),
              "{\"type\":\"%s\",\"line\":%s%s}",
              type, escapedLine, fields != nullptr ? fields : "");
     sink(jsonBuf);
 }
 
 // Assembles the state snapshot from the state
 // tracker and the state machine, which own the
 // values, and pushes it when anything moved.
 void emitState() {
     if (sink == nullptr) return;
     const char* machine = sm_state() == State::ERROR
                               ? "HALTED"
                               : sm_hasActiveOrder()
                                     ? "DISPENSING"
                                     : "IDLE";
     lastSnapshot.x = st_x();
     lastSnapshot.y = st_y();
     lastSnapshot.z = st_zName();
     lastSnapshot.zAction = st_zActionName();
     lastSnapshot.door = st_doorName();
     lastSnapshot.led = st_ledColorName();
     lastSnapshot.ledMode = st_ledModeName();
     lastSnapshot.machine = machine;
     haveSnapshot = true;
     snprintf(jsonBuf, sizeof(jsonBuf),
              "{\"type\":\"state\",\"x\":%u,\"y\":%u,\"z\":\"%s\","
              "\"zAction\":\"%s\",\"door\":\"%s\",\"led\":\"%s\","
              "\"ledMode\":\"%s\",\"machine\":\"%s\"}",
              static_cast<unsigned>(st_x()),
              static_cast<unsigned>(st_y()),
              st_zName(), st_zActionName(), st_doorName(),
              st_ledColorName(), st_ledModeName(), machine);
     sink(jsonBuf);
 }
 
 }  // namespace
 
 void eb_init() { 
     haveSnapshot = false;
     resetLabelTracking();
 }

void eb_registerSink(EventSink handler) { sink = handler; }

void eb_orderStart(uint8_t shelfId, uint8_t quantity,
                   uint8_t startSlot) {
    // Print banner
    snprintf(lineBuf, sizeof(lineBuf), "[ORDER] %s", ORDER_BANNER);
    emitEvent("order_start", lineBuf, nullptr);
    // The item details will be printed by the caller (StateMachine)
    // since it has access to the full order with multiple items.
}

void eb_orderStartItems(uint8_t itemCount, const OrderItem* items) {
    snprintf(lineBuf, sizeof(lineBuf), "[ORDER] itemCount=%u",
             static_cast<unsigned>(itemCount));
    emitEvent("order_start_items", lineBuf, nullptr);
    for (uint8_t i = 0; i < itemCount; ++i) {
        snprintf(lineBuf, sizeof(lineBuf), "[ORDER] item[%u] shelf=%u qty=%u startSlot=%u",
                 static_cast<unsigned>(i),
                 static_cast<unsigned>(items[i].shelf),
                 static_cast<unsigned>(items[i].quantity),
                 static_cast<unsigned>(items[i].startSlot));
        emitEvent("order_start_item", lineBuf, nullptr);
    }
}

void eb_drinkStart(uint8_t drink, uint8_t of, uint8_t slot) {
    snprintf(lineBuf, sizeof(lineBuf), "DRINK %u/%u | slot %u",
             static_cast<unsigned>(drink),
             static_cast<unsigned>(of),
             static_cast<unsigned>(slot));
    emitEvent("drink_start", lineBuf, nullptr);
}

// Combined step completion: one message per executed step after READY
void eb_stepComplete(uint8_t step, uint8_t of, uint8_t dir, uint8_t data,
                     uint32_t deltaMs) {
    char posInfo[64];
    if (dir == DIR_X) {
        // X movement: show FROM slot TO slot
        // Note: tracking position is updated after stepLabel call, so we need to get FROM from tracker
        int8_t fromSlot = lastXSlotForLabel;
        int8_t toSlot = static_cast<int8_t>(data);
        if (fromSlot < 0) fromSlot = 0;
        snprintf(posInfo, sizeof(posInfo), "X: slot %d → slot %d",
                 static_cast<int>(fromSlot), static_cast<int>(toSlot));
    } else if (data < ACTION_PICK) {
        // Y shelf movement (protocol 0-4): show FROM shelf TO shelf
        // data is protocol shelf index (0-4), display as 1-5
        int8_t fromShelf = lastYShelfForLabel;
        int8_t toShelf = static_cast<int8_t>(data);
        if (fromShelf < 0) fromShelf = 0;
        snprintf(posInfo, sizeof(posInfo), "Y: shelf %d → shelf %d",
                 static_cast<int>(fromShelf) + 1, static_cast<int>(toShelf) + 1);
    } else if (data == ACTION_PICK) {
        snprintf(posInfo, sizeof(posInfo), "PICK");
    } else if (data == ACTION_PLACE) {
        snprintf(posInfo, sizeof(posInfo), "PLACE");
    } else if (data == ACTION_DOOR_OPEN) {
        snprintf(posInfo, sizeof(posInfo), "DOOR OPEN");
    } else if (data == ACTION_DOOR_CLOSE) {
        snprintf(posInfo, sizeof(posInfo), "DOOR CLOSE");
    } else {
        snprintf(posInfo, sizeof(posInfo), "Y %u", static_cast<unsigned>(data));
    }
    
    snprintf(lineBuf, sizeof(lineBuf),
             "[STEP %u/%u] ✔ DIR=%s DATA=%u | %s | COMPLETE Δ=%lums",
             static_cast<unsigned>(step),
             static_cast<unsigned>(of),
             dir == DIR_X ? "X" : "Y",
             static_cast<unsigned>(data),
             posInfo,
             static_cast<unsigned long>(deltaMs));
    emitEvent("step_complete", lineBuf, nullptr);
}

void eb_stepSkip(uint8_t step, uint8_t of, char axis,
                 int8_t data) {
    // The tracked position equals the target — that
    // is why the move was filtered out.
    char detail[64];
    if (axis == 'X') {
        snprintf(detail, sizeof(detail),
                 "X already at slot %d", static_cast<int>(data));
    } else {
        snprintf(detail, sizeof(detail),
                 "Y already at shelf %d", static_cast<int>(data));
    }
    snprintf(lineBuf, sizeof(lineBuf),
             "[STEP %u/%u] — SKIP DIR=%c DATA=%d | %s",
             static_cast<unsigned>(step),
             static_cast<unsigned>(of), axis,
             static_cast<int>(data), detail);
    emitEvent("step_skip", lineBuf, nullptr);
}

void eb_conveyorCheckStep(uint8_t step, uint8_t of, uint8_t shelf, uint8_t value, bool advance) {
    snprintf(lineBuf, sizeof(lineBuf),
             "[STEP %u/%u] ✔  nextSlot[shelf %u]=%u | CONVEYOR CHECK | threshold=%u | %s — %s",
             static_cast<unsigned>(step),
             static_cast<unsigned>(of),
             static_cast<unsigned>(shelf),
             static_cast<unsigned>(value),
             static_cast<unsigned>(SLOTS_PER_SHELF),
             advance ? "YES" : "NO",
             advance ? "advance conveyor" : "skip conveyor");
    emitEvent("conveyor_check", lineBuf, nullptr);
}

void eb_orderDone(uint8_t totalDrinks, uint32_t conveyorAdvances) {
    (void)conveyorAdvances;
    snprintf(lineBuf, sizeof(lineBuf), "ORDER COMPLETE | drinks=%u/%u | HOMING next",
             static_cast<unsigned>(totalDrinks),
             static_cast<unsigned>(totalDrinks));
    emitEvent("order_done", lineBuf, nullptr);
    // Banner
    snprintf(lineBuf, sizeof(lineBuf), "%s", ORDER_BANNER);
    emitEvent("order_done_banner", lineBuf, nullptr);
}

// Homing completion
void eb_homingComplete(uint32_t deltaMs) {
    snprintf(lineBuf, sizeof(lineBuf),
             "[STEP 10/10] ✔ DIR=Y DATA=9 | HOMING | COMPLETE Δ=%lums",
             static_cast<unsigned long>(deltaMs));
    emitEvent("homing_complete", lineBuf, nullptr);
    snprintf(lineBuf, sizeof(lineBuf), "HOME complete → IDLE");
    emitEvent("home_complete", lineBuf, nullptr);
}

void eb_warn(uint8_t step, uint8_t of, uint8_t retry,
             uint8_t limit) {
    if (of != 0) {
        snprintf(lineBuf, sizeof(lineBuf),
                 "⚠ READY timeout on step %u/%u — retry %u/%u",
                 static_cast<unsigned>(step),
                 static_cast<unsigned>(of),
                 static_cast<unsigned>(retry),
                 static_cast<unsigned>(limit));
    } else {
        snprintf(lineBuf, sizeof(lineBuf),
                 "⚠ READY timeout on step %u — retry %u/%u",
                 static_cast<unsigned>(step),
                 static_cast<unsigned>(retry),
                 static_cast<unsigned>(limit));
    }
    emitEvent("warn", lineBuf, nullptr);
}

void eb_error(uint8_t retries, bool halted) {
    snprintf(lineBuf, sizeof(lineBuf),
             "✗ DRINK FAILED after %u retries — %s",
             static_cast<unsigned>(retries),
             halted ? "machine HALTED (send reset)"
                    : "skipping drink");
    emitEvent("error", lineBuf, nullptr);
}

void eb_log(const char* line) {
    snprintf(lineBuf, sizeof(lineBuf), "%s",
             line != nullptr ? line : "");
    emitEvent("log", lineBuf, nullptr);
}

void eb_drinkOk(const char* orderId, uint8_t drink) {
    if (sink == nullptr) return;
    char id[80];
    jsonEscape(orderId != nullptr ? orderId : "", id, sizeof(id));
    snprintf(jsonBuf, sizeof(jsonBuf),
             "{\"type\":\"drink_ok\",\"orderId\":%s,\"drink\":%u}",
             id, static_cast<unsigned>(drink));
    sink(jsonBuf);
}

void eb_state() {
    if (haveSnapshot &&
        lastSnapshot.x == st_x() &&
        lastSnapshot.y == st_y() &&
        lastSnapshot.z == st_zName() &&
        lastSnapshot.zAction == st_zActionName() &&
        lastSnapshot.door == st_doorName() &&
        lastSnapshot.led == st_ledColorName() &&
        lastSnapshot.ledMode == st_ledModeName() &&
        lastSnapshot.machine ==
            (sm_state() == State::ERROR
                 ? "HALTED"
                 : sm_hasActiveOrder() ? "DISPENSING" : "IDLE")) {
        return;
    }
    emitState();
}

void eb_pushState() { emitState(); }

void eb_stepLabel(uint8_t dir, uint8_t data, char* out,
                  size_t outSize) {
    stepLabel(dir, data, out, outSize);
}

void eb_advanceLabelTracking(uint8_t dir, uint8_t data) {
    advanceLabelTracking(dir, data);
}

void eb_resetLabelTracking() {
    resetLabelTracking();
}

void eb_postBatteryWarning(float voltage) {
    if (sink == nullptr) return;
    snprintf(jsonBuf, sizeof(jsonBuf),
             "{\"type\":\"battery_warning\",\"voltage\":%.2f}",
             voltage);
    sink(jsonBuf);
}

}  // namespace revov
