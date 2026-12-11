# RevoV Firmware

**RevoV vending machine firmware — ESP32 (brain) + Arduino Mega (motion slave).**

## TL;DR

| Board | Role | Communication |
|-------|------|---------------|
| **ESP32** (`esp/`) | Cloud brain — WebSocket, order queue, trajectory planning | DB via Wi-Fi · Mega via 5+1+2 wires (8 total) |
| **Mega** (`mega/`) | Dumb motion slave — steppers, gripper, door, conveyors | ESP only |

**Single contract:** `shared/RevoVProtocol.h` — the only file both boards compile. **Never change it on one side only.**

---

## 1. Architecture & Entry Points

### System Overview

```
┌─────────────┐     WebSocket      ┌─────────────┐     5-bit Frame      ┌─────────────┐
│   Backend   │ ◄─────────────────► │   ESP32     │ ◄─────────────────► │   Mega      │
│   (Cloud)   │   JSON Orders      │  (Brain)    │   DIR+DATA+STROBE   │  (Motion)   │
└─────────────┘                    └─────────────┘                    └─────────────┘
       ▲                                    │                                    ▲
       │                                    │                                    │
       │                         ┌──────────┴──────────┐                        │
       │                         │  Sim Console (Web)  │                        │
       │                         │  HTTP :80 + WS :81  │                        │
       │                         └─────────────────────┘                        │
       │                                    │                                    │
       └────────────────────────────────────┴────────────────────────────────────┘
                              SERVICE_ACTIVE (Mega→ESP)
                              ORDER_START/END (via 5-bit frame)
```

### Communication Flow

1. **Backend → ESP32**: WebSocket (WSS) delivers orders as JSON `{ shelfId, quantity, startSlot, orderId }`
2. **ESP32 → Mega**: 5-bit frame over GPIO (DIR + DATA[4] + STROBE), one command at a time
3. **Mega → ESP32**: READY pulse (100ms HIGH on `PIN_READY`) when motion settles
4. **Service Handshake**: Mega drives `SERVICE_ACTIVE` HIGH during Test/Refill; ESP pauses dispatch

### Entry Points

| Board | File | Function |
|-------|------|----------|
| **ESP32** | `esp/src/main.cpp` | `setup()` / `loop()` — Wi-Fi, WSS, Web UI, order queue, FSM |
| **Mega** | `mega/src/main.cpp` | `setup()` / `loop()` — steppers, servos, conveyors, keypad, protocol |

---

## 2. Directory Structure

```
revovfirmware/
├── README.md                      ← This file
├── platformio.ini                 ← Root aggregator (esp + mega envs)
├── Context_v3.md                  ← System truth: ESP + Mega + DB architecture
├── Mega_Context_v1.md             ← Mega-side truth: pins, motors, states, bench commands
├── esp_Context_v1.md              ← ESP-side truth: orders, planning, network, simulation
├── SIM_GUIDE.md                   ← Sim mode usage guide
├── FOLDER_TREE.txt                ← Maintained source tree listing
├── .gitignore
├── revovfirmware.code-workspace   ← VS Code workspace (esp + mega projects)
│
├── shared/
│   └── RevoVProtocol.h            ← **Single contract** — compiled by BOTH boards
│
├── esp/                           ← PlatformIO Project 1 (ESP32)
│   ├── platformio.ini             ← Board: esp32dev, libs, flags
│   ├── .gitignore
│   ├── assets/                    ← Embedded web assets (gzipped via tools/)
│   │   ├── company.jpg/png        ← SATEV Group logo
│   │   ├── product.jpg/png        ← RevoV product image
│   │   ├── machine.jpg/png        ← Machine photo
│   ├── tools/
│   │   ├── gzip_page.py           ← Generates PagesGz.h from Pages.h
│   │   └── embed_brand.py         ← Embeds brand assets as C arrays
│   ├── test/
│   │   └── test_core.cpp          ← Unity test stubs
│   └── src/
│       ├── main.cpp               ← Entry point, Wi-Fi, WSS, loop
│       ├── Config.h               ← ESP32 config, pins, timeouts, constants
│       ├── Net/
│       │   ├── WebSocket.h/.cpp   ← WSS client (async), JSON order handling
│       │   └── ...                ← HTTP fallback (not used)
│       ├── Web/
│       │   ├── Ui.h/.cpp          ← HTTP server + WebSocket server (sim console)
│       │   ├── Pages.h            ← Embedded gzipped HTML (sim control panel)
│       │   ├── PagesGz.h          ← Auto-generated gzipped page data
│       │   └── Brand.h            ← Brand assets as PROGMEM arrays
│       ├── Order/
│       │   ├── OrderTypes.h       ← Order/OrderItem structs, multi-item support
│       │   ├── OrderQueue.h/.cpp  ← FIFO order queue (capacity 8)
│       │   ├── Inventory.h/.cpp   ← Per-shelf slot counter (nextSlot)
│       ├── Trajectory/
│       │   ├── ActionStep.h       ← Cmd struct (axis, data, label, skip)
│       │   ├── Planner.h/.cpp     ← 8-step drink planner (smart/legacy)
│       ├── Protocol/
│       │   ├── PinDriver.h/.cpp   ← DIR/DATA/STROBE output to Mega
│       │   ├── ReadyHandler.h/.cpp← READY pulse input from Mega
│       ├── Core/
│       │   ├── StateMachine.h/.cpp← Order execution FSM (IDLE→DISPATCHING→WAITING→ERROR)
│       │   ├── Scheduler.h/.cpp   ← Non-blocking task scheduler (micros-based)
│       │   ├── EventBus.h/.cpp    ← JSON event fan-out to WS + serial trace
│       │   ├── StateTracker.h/.cpp← Tracks physical position (X/Y/Z/door/grip)
│       │   └── Diag.h             ← Diagnostics helpers
│       ├── Sensors/
│       │   └── Sensors.h/.cpp     ← Battery (ADC), Temperature (NTC), GSM (stub)
│       └── Protocol/
│           ├── PinDriver.h/.cpp   ← DIR/DATA/STROBE to Mega
│           └── ReadyHandler.h/.cpp← READY from Mega
│
└── mega/                          ← PlatformIO Project 2 (Arduino Mega 2560)
    ├── platformio.ini             ← Board: megaatmega2560 / mega_sim
    ├── .gitignore
    ├── revovfirmware.code-workspace
    └── src/
        ├── main.cpp               ← Entry point, init order, loop()
        ├── Config.h               ← Pin map, tuning constants, all TODO calibrate
        ├── Protocol/
        │   ├── PinReader.h/.cpp   ← Reads DIR/DATA/STROBE from ESP, READY output
        │   └── ProtocolHandler.h/.cpp← Processes 5-bit frame commands
        ├── Motion/
        │   ├── StepperAxis.h/.cpp ← Non-blocking stepper (micros, accel profile)
        │   ├── Axes.h/.cpp        ← X/Y coordination, homing, limit switches
        │   ├── MultiStepper.h/.cpp← AccelStepper wrapper (BENCH_MODE only)
        │   ├── UnifiedStepper.h/.cpp← Unified stepper API (micros-driven)
        │   ├── UnifiedServo.h/.cpp← Unified servo API (millis-driven)
        │   ├── ServoController.h/.cpp← Servo motion (millis, ease profiles)
        ├── EndEffector/
        │   ├── Gripper.h/.cpp     ← Pick/place sequence (Z extend→grip→retract)
        │   └── Door.h/.cpp        ← Open/close sequence
        ├── Shelf/
        │   └── Conveyor.h/.cpp    ← 5 conveyor steppers (one per shelf)
        ├── Homing/
        │   └── Home.h/.cpp        ← Z→X→Y homing sequence
        ├── Core/
        │   ├── StateMachine.h/.cpp← Idle/Running/E-Stop, bench console (BENCH_MODE)
        │   └── Scheduler.h/.cpp   ← Non-blocking update loop
        └── ServiceMode/
            ├── ServiceMode.h/.cpp ← Keypad-driven Test/Refill FSMs
            ├── Keypad.h/.cpp      ← 4×4 matrix scanner (method A/B configurable)
            └── ProtocolHandler.h/.cpp← Mega-side 5-bit frame handler (duplicate of Protocol/)
```

---

## 3. Tech Stack & Dependencies

### ESP32 (`esp/`)

| Category | Details |
|----------|---------|
| **MCU** | ESP32-D0WDQ6 (ESP32-DevKitC) |
| **Framework** | Arduino core for ESP32 (PlatformIO `espressif32`) |
| **Language** | C++17 (GNU++17) |
| **Build System** | PlatformIO |
| **Key Libraries** | |
| | `WebSockets` (links2004/WebSockets@^2.4.1) — WSS client + server |
| | `ArduinoJson` (bblanchon/ArduinoJson@^7.0.0) — JSON serialization |
| | `Unity` (throwtheswitch/Unity@^2.6.1) — Unit testing |
| **Connectivity** | Wi-Fi (STA + AP in SIM_MODE), WebSocket (port 81), HTTP (port 80) |
| **Simulation** | `SIM_MODE` define — fakes Mega READY, enables web sim console |
| **Storage** | SPIFFS (for web assets, served from flash) |

### Mega (`mega/`)

| Category | Details |
|----------|---------|
| **MCU** | ATmega2560 (Arduino Mega 2560) |
| **Framework** | Arduino AVR core (PlatformIO `atmelavr`) |
| **Language** | C++17 (GNU++17) |
| **Build System** | PlatformIO |
| **Key Libraries** | `AccelStepper` (for `MultiStepper` bench wrapper) |
| **Timing** | `micros()`-driven non-blocking loops (no `delay()`) |
| **Simulation** | `SIM_MODE` define — compiled into Mega for bench testing |
| **Bench Console** | `BENCH_MODE` define — enables serial commands for axis testing |

### Shared (`shared/`)

| File | Purpose |
|------|---------|
| `RevoVProtocol.h` | **Single source of truth** — protocol constants, frame format, machine identity. Compiled by BOTH boards. |

### Tooling

| Tool | Purpose |
|------|---------|
| `tools/gzip_page.py` | Compresses `Pages.h` HTML → `PagesGz.h` (gzipped PROGMEM) |
| `tools/embed_brand.py` | Embeds brand images as C arrays in `Brand.h` |
| PlatformIO | Build, upload, monitor, test for both projects |

---

## 4. Data Models & Schemas

### Shared Protocol (`shared/RevoVProtocol.h`)

```cpp
// Machine Identity
constexpr const char* MACHINE_ID = "revov-dev";
constexpr const char* MACHINE_TOKEN = "REPLACE_ME";

// Geometry
constexpr uint8_t SHELF_COUNT = 5;
constexpr uint8_t SLOTS_PER_SHELF = 10;
constexpr uint8_t COLUMNS_PER_SHELF = 10;

// Index Space (1-based for human, 0-based in protocol)
constexpr uint8_t SHELF_FIRST = 1;  constexpr uint8_t SHELF_LAST = 5;
constexpr uint8_t SLOT_FIRST = 1;   constexpr uint8_t SLOT_LAST = 10;
constexpr uint8_t DISPENSE_SHELF = 3;
constexpr uint8_t DISPENSE_SLOT = 0;

// Direction
constexpr uint8_t DIR_X = 0;
constexpr uint8_t DIR_Y = 1;

// 5-Bit Frame: DIR DATA3 DATA2 DATA1 DATA0
// DIR=0 (X): 0-9=slots 1-10, 10-13=FREE, 14=ORDER_START, 15=ORDER_END
// DIR=1 (Y): 0-4=shelves 1-5, 5=PICK, 6=PLACE, 7=DOOR_OPEN, 8=DOOR_CLOSE,
//            9=HOME, 10-14=Conveyor 1-5, 15=FREE
```

### ESP Order Model (`esp/src/Order/OrderTypes.h`)

```cpp
// Single drink item
struct OrderItem {
    uint8_t shelf;       // 0..4 (protocol value)
    uint8_t quantity;    // 1..10
    uint8_t startSlot;   // 0..9 (protocol value)
};

// Extended order (multi-item)
struct Order {
    // Legacy single-item fields
    uint8_t shelfId;
    uint8_t quantity;
    uint8_t startSlot;
    char orderId[32];

    // Multi-item support
    OrderItem items[MAX_ORDER_ITEMS];  // MAX_ORDER_ITEMS = 5
    uint8_t itemCount = 0;
    uint8_t totalQuantity = 0;
    bool isMultiItem = false;

    // Runtime state
    uint8_t currentItemIndex = 0;
    uint8_t currentItemDrinkIndex = 0;
};
```

### Inventory Model (`esp/src/Order/Inventory.h`)

```cpp
// Per-shelf next slot tracker (1-based for display, 0-based internally)
uint8_t inv_nextSlot(uint8_t shelfId);        // Get next slot for shelf
bool inv_shouldAdvance(uint8_t shelfId);      // Check if nextSlot > SLOTS_PER_SHELF
void inv_resetSlots(uint8_t shelfId);         // After conveyor advance
void inv_setNextSlot(uint8_t shelfId, uint8_t slot);
void inv_resetAll();                          // All shelves → slot 1
```

### Planner Command (`esp/src/Trajectory/ActionStep.h`)

```cpp
struct Cmd {
    char axis;          // 'X' or 'Y'
    int8_t data;        // target slot/shelf, or action code
    const char* label;  // human label
    bool skip;          // smart planner: no-op at tracked position
};
```

### Mega Motion State (`mega/src/Motion/Axes.h`)

```cpp
// Stepper position tracking
int32_t ax_getXPosition();    // steps
int32_t ax_getYPosition();    // steps
bool ax_isBusy();             // any axis moving
bool ax_xBusy();              // X moving
bool ax_yBusy();              // Y moving
void ax_moveX(uint8_t slot);  // slot 0-10
void ax_moveY(uint8_t shelf); // shelf 0-4 (protocol)
void ax_stopAll();
```

---

## 5. API Contracts & Integrations

### 5.1 Backend → ESP32 (WebSocket)

**Endpoint:** `wss://<WEBSOCKET_HOST>:443/<WEBSOCKET_PATH>`

**Order Message (ESP → Mega order queue):**
```json
{
  "type": "order",
  "shelfId": 3,
  "quantity": 2,
  "startSlot": 5,
  "orderId": "ORD-2026-001"
}
```

**Multi-Item Order:**
```json
{
  "type": "order",
  "items": [
    { "shelf": 2, "quantity": 1, "startSlot": 4 },
    { "shelf": 4, "quantity": 2, "startSlot": 1 }
  ],
  "orderId": "ORD-2026-002"
}
```

**ESP Response (ACK):**
```json
{
  "type": "order_ack",
  "accepted": 2,
  "total_qty": 3,
  "merged": 0,
  "dropped": 0
}
```

**Error (NACK):**
```json
{
  "type": "order_nack",
  "reason": "order queue full"
}
```

### 5.2 ESP32 → Mega (5-Bit Frame)

**Physical:** 5 data lines + STROBE + READY + SERVICE_ACTIVE = 8 wires

| Wire | ESP Pin | Mega Pin | Direction |
|------|---------|----------|-----------|
| DIR | GPIO13 | 47 | ESP → Mega |
| DATA0 | GPIO14 | 48 | ESP → Mega |
| DATA1 | GPIO27 | 49 | ESP → Mega |
| DATA2 | GPIO26 | 50 | ESP → Mega |
| DATA3 | GPIO25 | 51 | ESP → Mega |
| STROBE | GPIO33 | 53 | ESP → Mega |
| READY | GPIO36 | 52 | Mega → ESP |
| SERVICE_ACTIVE | GPIO39 | 46 | Mega → ESP |

**Frame Protocol:**
```
STROBE rising edge → Mega latches DIR + DATA[4]
DIR=0 (X): data 0-9 = X slots 1-10, 10-13=FREE, 14=ORDER_START, 15=ORDER_END
DIR=1 (Y): data 0-4 = Y shelves 1-5, 5=PICK, 6=PLACE, 7=DOOR_OPEN,
           8=DOOR_CLOSE, 9=HOME, 10-14=Conveyor 1-5, 15=FREE
```

**Handshake:**
1. ESP sets DIR+DATA, pulses STROBE (10µs)
2. Mega processes, executes motion
3. Mega pulses READY (100ms HIGH) when settled
4. ESP waits up to 30s (`READY_TIMEOUT_MS`) for READY
5. On timeout: retry drink from step 1 (max 3 retries), then halt if enabled

### 5.3 ESP32 → Sim Console (WebSocket)

**Endpoint:** `ws://<ESP_IP>:81/`

**Event Types:** Each event carries `{ "type": "...", "line": "..." }` + structured fields

| Type | Description |
|------|-------------|
| `state` | Machine state snapshot (x, y, z, door, led, machine) |
| `order_start` | Order banner + items |
| `drink_start` | `DRINK 1/3 | slot 5` |
| `step_complete` | `[STEP 1/10] ✔ DIR=X DATA=5 | X: slot 0 → slot 5 | COMPLETE Δ=7650ms` |
| `step_skip` | `[STEP 2/10] — SKIP DIR=Y DATA=1 | Y already at shelf 1` |
| `conveyor_check` | `[STEP 9/10] ✔ nextSlot[shelf 2]=5 | CONVEYOR CHECK | threshold=10 | NO — skip conveyor` |
| `order_done` | `ORDER COMPLETE | drinks=3/3 | HOMING next` + banner |
| `homing_complete` | `[STEP 10/10] ✔ DIR=Y DATA=9 | HOMING | COMPLETE Δ=4427ms` + `HOME complete → IDLE` |
| `warn` | `⚠ READY timeout on step 3/10 — retry 1/3` |
| `error` | `✗ DRINK FAILED after 3 retries — machine HALTED` |
| `ready` | READY latency (internal) |
| `drink_ok` | JSON-only: `{ "type":"drink_ok","orderId":"...","drink":1 }` |
| `battery_warning` | JSON-only: `{ "type":"battery_warning","voltage":10.2 }` |

### 5.4 Sim Console → ESP32 (Commands)

```json
{ "type": "order", "shelf": 2, "quantity": 1, "startSlot": 5 }
{ "type": "reset" }
{ "type": "ready" }           // Manual READY button (sim mode)
{ "type": "step", "dir": 0, "data": 5 }
{ "type": "sim", "enabled": true }
```

### 5.5 Mega Service Mode (Keypad)

```
        COL0    COL1    COL2    COL3
ROW0:    [ 1 ]   [ 2 ]   [ 3 ]   [ 4 ]    → Conveyor 1-5 (Test mode)
ROW1:    [ 5 ]   [ T ]   [ R ]   [ H ]    → T=Test, R=Refill, H=Home
ROW2:    [ U ]   [ D ]   [ P1 ]  [ P2 ]   → U/D=Y up/down (Refill), P1=Pick, P2=Place
ROW3:    [ S ]   [res]   [res]   [res]    → S=STOP, 3 reserved
```

---

## 6. Build, Test & Run Commands

### PlatformIO Environments

| Env | Board | Purpose |
|-----|-------|---------|
| `esp32dev` | ESP32 DevKitC | Production ESP32 build |
| `megaatmega2560` | Arduino Mega 2560 | Production Mega build |
| `mega_sim` | Arduino Mega 2560 | Mega with `SIM_MODE` (bench testing) |

### Build Commands

```bash
# From repo root
pio run -e esp32dev          # Build ESP32
pio run -e megaatmega2560    # Build Mega
pio run -e mega_sim          # Build Mega SIM

# Upload
pio run -e esp32dev -t upload
pio run -e megaatmega2560 -t upload

# Clean
pio run -e esp32dev -t clean
pio run -e megaatmega2560 -t clean
```

### Monitor Commands

```bash
pio device monitor -e esp32dev        # ESP32 serial (115200)
pio device monitor -e megaatmega2560  # Mega serial (115200)
```

### Test Commands

```bash
# ESP32 unit tests
pio test -e esp32dev

# Run all
pio run -e esp32dev && pio run -e megaatmega2560
```

### VS Code / PlatformIO IDE

1. **Open workspace:** File → Open Workspace → `revovfirmware.code-workspace`
2. **Or open single project:** File → Open Folder → `esp/` or `mega/`
3. **Pick environment** from PlatformIO toolbar
4. **Build/Upload/Monitor** via PlatformIO toolbar

---

## 7. Conventions & Guardrails

### Hard Rules (Enforced by Architecture)

| Rule | Enforcement |
|------|-------------|
| ❌ No `delay()` in Mega `loop()` | Everything non-blocking via `micros()` |
| ❌ Mega never parses orders/JSON/quantity | Only executes DIR/DATA primitives |
| ✅ Every command ends with exactly one READY pulse | `pr_pulseReady()` in Mega, `pd_waitReady()` in ESP |
| ✅ ESP READY timeout = 30s, Mega times out sooner | `READY_TIMEOUT_MS=30000` in ESP Config |
| ✅ Change `shared/RevoVProtocol.h` only in lockstep | Both boards recompile together |
| ✅ Smart planner default ON (`SMART_PLANNER=1`) | Flags no-op moves at plan time |

### Code Style

- **C++17**, no exceptions, no RTTI
- **Namespaces:** `revov::` for all code
- **Headers:** `#pragma once`, include guards
- **Constants:** `constexpr` in Config.h, `static const` for strings
- **Error handling:** Return `const char*` error strings (static), not exceptions
- **Logging:** EventBus for structured JSON + serial; `Serial.println(F("..."))` for flash strings

### Pin Conventions

| Board | Convention |
|-------|------------|
| ESP32 | `PIN_ESP_<SIGNAL>` (output), `PIN_ESP_READY` (input-only) |
| Mega | `PIN_<SIGNAL>` for motion, `PIN_<SIGNAL>` for ESP comms, `SERVICE_ACTIVE` for Mega→ESP |
| Shared | Protocol codes in `RevoVProtocol.h` only |

### State Machine Conventions

- **ESP FSM:** `IDLE → DISPATCHING → WAITING_FOR_READY → ERROR`
- **Mega Test FSM:** `IDLE_READY → BUSY → STOPPED_WAIT_HOME → DONE_WAIT_EXIT`
- **Mega Refill FSM:** `ENTERING → FREE → STOPPED_WAIT_HOME → DONE_WAIT_EXIT`
- **Transitions:** Explicit, logged via EventBus

### Version Control

- `shared/RevoVProtocol.h` — **never commit one-sided changes**
- Config files (`Config.h`) — pin assignments only, no logic
- Generated files (`PagesGz.h`) — **do not edit**, regenerate via tools

---

## 8. Detailed Module Logic (TLDR per File)

### shared/

| File | TLDR |
|------|------|
| `RevoVProtocol.h` | **Single contract.** Defines machine ID, geometry (5 shelves × 10 slots), index space, DIR codes, 5-bit frame format (X slots, Y shelves, actions, conveyors). Both boards include this. Change → rebuild both. |

### esp/src/

| File | TLDR |
|------|------|
| `main.cpp` | Entry point. Boot: Serial, Wi-Fi (AP+STA in SIM, STA in prod), mDNS. Init: FSM, sensors, GSM, EventBus, Web UI, WSS. Loop: Wi-Fi keepalive, WSS maintain, backend watchdog, Web UI service, sensors/GSM update, service mode poll, order poll (if !paused), serial console, FSM update. Service handshake: polls `SERVICE_ACTIVE` edges, pauses dispatch, resets planner tracking. |
| `Config.h` | All compile-time constants: timeouts (READY 30s, ORDER 5min), pins (ESP→Mega 7 wires, sensors, GSM), battery (divider 5:1, low 10V, crit 9V), NTC params, Wi-Fi creds, WSS config, retry limits. |
| `Net/WebSocket.cpp` | WSS client (async). Connects to backend, handles reconnect, heartbeat, parses order JSON → `sm_submitOrder()`. Sends ack/nack. JSON-only events for drink_ok, state, battery. |
| `Web/Ui.cpp` | HTTP server (port 80) + WS server (port 81). Serves gzipped sim console from `PagesGz.h`. Broadcasts EventBus events to connected browsers. Handles sim commands (order, reset, ready, step). |
| `Web/Pages.h` | Embedded HTML/JS/CSS for sim control panel. Single-page app: telemetry chips, 8 panels (X/Y/Z/Door/LED/Temp/Order/Log), WebSocket log renderer. Button always shows "ORDER" (no "Sending..." state). |
| `Order/OrderTypes.h` | `OrderItem` (shelf, qty, startSlot), `Order` (legacy + multi-item, up to 5 items, runtime index). Helpers: `orderIsMultiItem()`, `orderTotalDrinks()`, `orderCurrentItem()`, `orderAdvanceDrink()`. |
| `Order/OrderQueue.cpp` | Circular FIFO queue (capacity 8). `oq_enqueueOrder()`, `oq_peek()`, `oq_markDispensed()`, `oq_clear()`. |
| `Order/Inventory.cpp` | Per-shelf `nextSlot[5]` tracker. `inv_nextSlot()`, `inv_shouldAdvance()` (>10), `inv_resetSlots()` (after conveyor), `inv_setNextSlot()`. |
| `Trajectory/Planner.cpp` | **8-step planner per drink.** Legacy: always 8 entries. Smart (default): flags `skip=true` for no-op moves. Steps: X→slot, Y→shelf, PICK, Y→dispense(3), X→0, DOOR_OPEN, PLACE, DOOR_CLOSE. Tracking: `pl_resetTracking()` (boot/home/E-stop/service), `pl_noteSettled()`, `pl_noteConveyorSettled()`. |
| `Trajectory/ActionStep.h` | `Cmd` struct: axis, data, label, skip flag. |
| `Protocol/PinDriver.cpp` | ESP→Mega physical link. `pd_send(dir,data)` sets DIR+DATA, pulses STROBE (10µs). `pd_waitReady()` blocking, `pd_readyReceived()` non-blocking. SIM_MODE: fakes READY with jitter. |
| `Protocol/ReadyHandler.cpp` | READY pulse input from Mega. Edge detection, timeout, validation. |
| `Core/StateMachine.cpp` | **Order execution FSM.** States: IDLE, DISPATCHING, WAITING_FOR_READY, ERROR. `sm_update()` tick: IDLE pulls order → DISPATCHING plans → WAITING_FOR_READY sends cmd → on READY advances plan. Drink complete: advances `nextSlot`, checks conveyor, next drink or order done. Order done: HOMING (step 10), then IDLE. Timeout 30s → retry (max 3) → halt. Commands: `order`, `status`, `run`, `step`, `reset`, `sim`, `led`, `stall`. |
| `Core/Scheduler.cpp` | Non-blocking task scheduler (micros-based). `sched_add(fn, interval_ms)`, `sched_update(now)`. |
| `Core/EventBus.cpp` | JSON event fan-out. One line to serial + JSON to WS sink per event. Types: order_start, drink_start, step_complete, step_skip, conveyor_check, order_done, homing_complete, warn, error, log, state, drink_ok, battery_warning. `eb_stepLabel()` for human labels. |
| `Core/StateTracker.cpp` | Tracks physical position: `xSlot`, `yPos`, `zDown`, `doorOpen`, `ledMode`. Updated on each step settle. |
| `Core/Diag.h` | Diagnostics helpers (heap, uptime, etc.). |
| `Sensors/Sensors.cpp` | Battery (ADC1_CH6, divider 5:1, moving avg 10), Temperature (NTC 10k, beta 3950), GSM (stub, UART2). Battery low/crit → pauses ops. |

### mega/src/

| File | TLDR |
|------|------|
| `main.cpp` | Entry point. `setup()`: init all modules in order (pin reader, keypad, axes, conveyors, door, gripper, multistepper, service, motion SM, scheduler, protocol). `loop()`: `ms_handleSerial()` (bench), `svc_update()` (always), if !service: `ms_update()`, `sm_update()`, `ph_update()`, then `svc_handleSerial()`, `sched_update(micros())`. |
| `Config.h` | **All Mega constants.** Stepper pins (X:22/23/24, Y:25/26/27, Conv1-5:28-38), Servo pins (39,40,41), Limits (42-45), Keypad (2-9), ESP comms (47-53), SERVICE_ACTIVE (46), LEDs (10,11). Tuning: speeds, accel, steps/slot, servo angles — all TODO calibrate. |
| `Protocol/PinReader.cpp` | `pr_pulseReady()` — pulses `PIN_READY` (52) HIGH 100ms. `pr_readyReceived()` flag. `pr_update()` manages pulse timing + 30s watchdog (no command → trigger). |
| `Protocol/ProtocolHandler.cpp` | **Mega-side 5-bit frame processor.** On STROBE rising edge: reads DIR+DATA. If service active → logs "UNEXPECTED: primitive received during service - dropped", does NOT pulse READY. Else: dispatches to modules, calls `pr_noteCommandReceived()`, pulses READY. |
| `Motion/StepperAxis.cpp` | Non-blocking stepper (micros). Acceleration profile, target position, enable pin. `moveTo()`, `update(micros)`, `isBusy()`. |
| `Motion/Axes.cpp` | X/Y coordination. `ax_moveX(slot)`, `ax_moveY(shelf)`, `ax_homeX()`, `ax_homeY()`, limit switch handling, position tracking. |
| `Motion/UnifiedStepper.cpp` | Unified stepper API (micros-driven). Base class for StepperAxis. |
| `Motion/UnifiedServo.cpp` | Unified servo API (millis-driven). Base for servo controllers. |
| `Motion/ServoController.cpp` | Servo motion with easing. `moveTo(angle)`, `update(millis)`. |
| `Motion/MultiStepper.cpp` | AccelStepper wrapper for bench mode (BENCH_MODE). |
| `EndEffector/Gripper.cpp` | Pick/place sequence: Z extend → grip close → Z retract (pick), Z extend → grip open → Z retract (place). |
| `EndEffector/Door.cpp` | Open/close sequence. Servo-driven. |
| `Shelf/Conveyor.cpp` | 5 conveyor steppers (one per shelf). `conv_advance(shelf)` — moves one column. |
| `Homing/Home.cpp` | Z→X→Y homing sequence. Called via `home_all()`. Used by HOME command (data=9) and service exit gates. |
| `Core/StateMachine.cpp` | Motion state machine (Idle/Running/E-Stop). Bench console (BENCH_MODE): `x`, `y`, `z`, `grip`, `door`, `conv`, `home`, `status`, `speed`, `stop`. |
| `Core/Scheduler.cpp` | Non-blocking update loop (micros). |
| `ServiceMode/Keypad.cpp` | 4×4 matrix scanner. Method A (default): rows OUTPUT HIGH, cols INPUT_PULLUP. Debounce 25ms. Returns key enum ONLY on rising edge (one event per press). |
| `ServiceMode/ServiceMode.cpp` | **Test/Refill FSMs.** Entry gate: checks `ph_isOrderActive()`, current mode, all axes settled. Exit gate: only from `DONE_WAIT_EXIT` after Home. Test FSM: P1/P2/H macros, 1-5 conveyor, S stop. Refill FSM: auto X=10 on entry, U/D Y moves, H home. Macros: Pick (X=10→Y=3→PICK), Place (X=0→DOOR_OPEN→PLACE→DOOR_CLOSE), Home (X=10→Y=0→X=0, 3 forced primitives). |

---

## 9. Key Numbers (Locked)

| Parameter | Value |
|-----------|-------|
| Shelves | 5 (Y 1–5) |
| Slots per shelf | 10 (X 1–10) |
| Columns per shelf | 10 (conveyor 1–10) |
| Drop shelf | 3 (third shelf) |
| Drop slot | 0 (dedicated dispensing area) |
| Steps per drink cycle | 8 (+1 optional conveyor) |
| Handshake wires | 2 (ORDER_START/END via frame, SERVICE_ACTIVE) |
| Total ESP↔Mega wires | 8 (5 data + STROBE + READY + 2 handshake) |
| READY pulse width | 100ms |
| READY timeout (ESP) | 30s |
| Order timeout | 5min |
| Drink retry limit | 3 |
| Order queue capacity | 8 |

---

## 10. Pre-Flight Warnings (Check Before Wiring)

1. **Level Shifters:** You **MUST** use a voltage divider or level shifter on `READY` (Mega 52 → ESP 36) and `SERVICE_ACTIVE` (Mega 46 → ESP 39). 5V will fry the ESP32.
2. **Servo Power:** DS3218/DS3235 servos draw high current. You **MUST** use a separate 5–6V power supply for the servos, NOT the Mega's 5V pin.
3. **Common Ground:** All boards (ESP32, Mega, Servos, GSM) must share a common GND.
4. **GSM Power:** Do not power the GSM module from the ESP32; it draws 2A peaks. Give it its own regulator.

---

## 11. Context Documents

| File | Purpose |
|------|---------|
| `Context_v3.md` | System truth: ESP + Mega + DB architecture |
| `Mega_Context_v1.md` | Mega-side truth: pins, motors, states, bench commands |
| `esp_Context_v1.md` | ESP-side truth: orders, planning, network, simulation |
| `FOLDER_TREE.txt` | Maintained source tree listing |
| `SIM_GUIDE.md` | Sim mode usage guide |

---

## 12. License

Proprietary — RevoV internal use only.