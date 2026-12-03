
# Get started

Before integrating `BleKbdHost` into your own project, test your Bluetooth keyboard with the **`QuickStart`** example to verify pairing, typing, and automatic reconnection.

## Requirements

- **Hardware:** ESP32-based board (such as generic ESP32, M5StickC Plus, or M5Stack Core2)
- **Framework:** Arduino for ESP32 (`esp32` v3.3.12 or later)
- **Dependencies:** `h2zero/NimBLE-Arduino` **v2.5.2 or later** (and `M5Unified` v0.2.29 or later on M5Stack boards)

---

## Step 1: Test your keyboard with `QuickStart`

### 1. Flash `QuickStart`

#### Using PlatformIO (no project setup required)

Clone the repository and flash the preconfigured `quickstart` environment directly:

```bash
git clone https://github.com/tinyalg/BleKbdHost.git
cd BleKbdHost
pio run -e quickstart -t upload -t monitor
```

> **M5Stack / M5StickC users:** Replace `quickstart` with the environment for your board so `M5Unified` initializes power management and mutes speaker noise:
> - **M5StickC / Plus:** `m5stickc_quickstart`
> - **M5Stack Basic / Gray / Fire:** `m5core_quickstart`
> - **M5Stack Core2:** `m5core2_quickstart`

#### Using Arduino IDE

1. Install **esp32** (v3.3.12 or later) by Espressif Systems in **Tools → Board → Boards Manager**.
2. Install **BleKbdHost** in **Tools → Manage Libraries** (install dependencies such as **NimBLE-Arduino** v2.5.2 or later when prompted, and **M5Unified** if using an M5Stack board).
3. Open **File → Examples → BleKbdHost → QuickStart**, upload it to your board, and open the Serial Monitor at **`115200` bps**.

### 2. Run the 3-point check

1. **Pairing:** On first boot with no saved bond, `QuickStart` starts a **30-second pairing scan**. Put your keyboard into pairing mode and check that `[State] Connected to: <Keyboard Name>` appears in the Serial Monitor.
2. **Typing:** Type letters, numbers, symbols, `Enter`, and `Backspace` on your keyboard and confirm they appear in the Serial Monitor.
    * *JIS keyboard users:* Uncomment `keyboard.setLayout(BleKbdHost::Layout::JIS);` in `setup()` and switch multi-OS keyboards to **Windows mode** if symbols don't match keycaps.


3. **Sleep & Reconnection:** Turn off the keyboard (or let it enter sleep mode), then press any key on the keyboard. Confirm that it reconnects automatically without re-pairing.
    * To test another keyboard, send **`p`** from the Serial Monitor to start a new 30-second scan.
    * To erase all saved bonds, send **`u`** from the Serial Monitor.



### `QuickStart` sketch (`examples/QuickStart/QuickStart.ino`)

```cpp
#include <Arduino.h>
#include "BleKbdHost.h"

BleKbdHost keyboard;

const char* errorToString(BleKbdHost::Error err) {
    switch (err) {
        case BleKbdHost::Error::PairingTimeout:  return "PairingTimeout";
        case BleKbdHost::Error::ConnectFailed:   return "ConnectFailed";
        case BleKbdHost::Error::AuthFailed:      return "AuthFailed";
        case BleKbdHost::Error::NoHidService:    return "NoHidService";
        case BleKbdHost::Error::SubscribeFailed: return "SubscribeFailed";
        default:                                 return nullptr;
    }
}

void printPairedDevices() {
    int count = keyboard.getPairedCount();
    Serial.printf("Saved keyboards (%d):\n", count);
    if (count == 0) {
        Serial.println("  (none)");
        return;
    }
    for (int i = 0; i < count; i++) {
        BleKbdHost::PairedDevice dev;
        if (keyboard.getPairedDevice(i, dev)) {
            const char* name = (dev.name[0] != '\0') ? dev.name : "(unknown)";
            Serial.printf("  %s %d: %s [%s]\n",
                          dev.connected ? "*" : "-",
                          i + 1,
                          name,
                          dev.address);
        }
    }
}

void printState(BleKbdHost::State state) {
    switch (state) {
        case BleKbdHost::State::Idle:
            Serial.println("[State] Idle (Send 'p' to pair)");
            break;
        case BleKbdHost::State::WaitingReconnect:
            Serial.println("[State] WaitingReconnect (Send 'p' to pair new, 'u' to unpair)");
            break;
        case BleKbdHost::State::PairingScan:
            Serial.printf("[State] PairingScan (%lus)...\n",
                          (unsigned long)keyboard.getPairingRemainingSec());
            break;
        case BleKbdHost::State::Connecting:
            Serial.println("[State] Connecting...");
            break;
        case BleKbdHost::State::Connected:
            Serial.printf("[State] Connected to: %s\n", keyboard.getDeviceName());
            break;
    }

    const char* errStr = errorToString(keyboard.getLastError());
    if (errStr != nullptr) {
        Serial.printf("  [LastError] %s\n", errStr);
    }
}

void setup() {
    Serial.begin(115200);
    delay(200);
    Serial.println("\n=== BleKbdHost QuickStart ===");

    // Optional: Use Japanese (JIS) layout instead of default US layout
    // keyboard.setLayout(BleKbdHost::Layout::JIS);

    keyboard.begin("ESP32-BleHost");
    printPairedDevices();

    // If no keyboard has been paired yet, open a 30-second pairing window
    if (!keyboard.hasSavedBond()) {
        Serial.println("Starting 30-second pairing scan...");
        keyboard.startPairing(30000);
    }
}

void loop() {
    // Serial commands: 'p' to start/cancel pairing, 'u' to unpair saved bonds
    while (Serial.available() > 0) {
        char cmd = (char)Serial.read();
        if (cmd == 'p' || cmd == 'P') {
            if (keyboard.getState() == BleKbdHost::State::PairingScan) {
                keyboard.cancelPairing();
            } else {
                keyboard.startPairing(30000);
            }
        } else if (cmd == 'u' || cmd == 'U') {
            Serial.println("Unpairing all saved keyboards...");
            keyboard.requestUnpair();
        }
    }

    BleKbdHost::State state;
    if (keyboard.pollStateChange(state)) {
        printState(state);
        if (state == BleKbdHost::State::Connected || state == BleKbdHost::State::Idle) {
            printPairedDevices();
        }
    }

    BleKbdHost::KeyEvent ev;
    while (keyboard.pollEvent(ev)) {
        if (ev.ascii != 0) {
            Serial.print(ev.ascii);
        }
    }

    delay(10);
}
```

---

## Step 2: Check the test result

Use the Serial Monitor output from `QuickStart` to determine if your keyboard is supported:

| Serial Monitor behavior | Verdict & next step |
| --- | --- |
| **`[State] Connected`** appears and typed characters print properly | **Compatible.** Proceed to [Step 3](#step-3-add-blekbdhost-to-your-project) to integrate `BleKbdHost` into your project. |
| **Connects**, but symbol keys are swapped or JIS keys don't work | **Needs configuration.** Call `keyboard.setLayout(BleKbdHost::Layout::JIS)` before `begin()`, and switch multi-OS keyboards to **Windows mode**. |
| **`[LastError] PairingTimeout`** (never connects during the 30s scan) | **Likely incompatible.** Verify the keyboard is actively in pairing mode (blinking LED). If it still cannot be found, it is likely a **Bluetooth Classic (BR/EDR)** keyboard without BLE HOGP (`0x1812`). |
| **`[LastError] AuthFailed`** | **Incompatible.** The keyboard requires 6-digit Passkey Entry rather than `Just Works` pairing, or still holds an old bond from another host. |
| **`[LastError] SubscribeFailed`** or **`NoHidService`** | **Incompatible.** The peripheral doesn't expose standard BLE HID Input Report characteristics (`0x2A4D` / `0x2A22`). |
| **`[State] Connected`** appears, but pressing keys prints nothing | **Likely incompatible.** The keyboard may prepend a Report ID byte (such as touchpad combo keyboards). Inspect raw packets with `setRawReportCallback()` or `M5Core2_KeyInspector` (see [Compatibility and HOGP notes](compatibility.md#inspect-unsupported-keyboards)). |
| Stays in **`[State] WaitingReconnect`** and ignores key presses | **Keyboard paired to another host.** If you connected the keyboard to a PC/phone since pairing, switch back to the ESP32 channel (multi-host keyboards) or put the keyboard into pairing mode and press **`p`** (`startPairing()`) to re-pair. |

---

## Step 3: Add `BleKbdHost` to your project

Once your keyboard passes `QuickStart`, add `BleKbdHost` to your own sketch and connect its pairing and status hooks to your hardware UI.

### 1. Add the library

#### PlatformIO

Add `NimBLE-Arduino` (**v2.5.2 or later**) and `BleKbdHost` to `lib_deps` in your `platformio.ini`:

```ini
lib_deps =
    h2zero/NimBLE-Arduino@^2.5.2
    tinyalg/BleKbdHost
```

#### Arduino IDE

If you already installed **BleKbdHost** and **NimBLE-Arduino** in Step 1, include `#include "BleKbdHost.h"` directly in your sketch.

### 2. Connect `BleKbdHost` hooks to your UI

`BleKbdHost` does not assume a specific display, button library, or LED pin. Instead, it exposes non-blocking hooks that connect the background BLE task to whatever UI your project uses.

In `QuickStart`, those hooks are wired to the Serial Monitor (`'p'`, `'u'`, and `Serial.printf`). In your own project, replace the serial I/O with your buttons, LEDs, or display:

#### User actions (Buttons / Touch → `BleKbdHost`)

| `QuickStart` serial trigger | Library hook | Typical hardware UI equivalent |
| --- | --- | --- |
| Send `'p'` | `startPairing(30000)` / `cancelPairing()` | Press a physical pairing button or tap a screen button to start or cancel scanning. |
| Send `'u'` | `requestUnpair()` | Hold a reset button (such as `BtnC` in `M5Core2_Basic`) to erase saved bonds. |

#### Status feedback (`BleKbdHost` → LEDs / Display)

| `QuickStart` serial output | Library hook | Typical hardware UI equivalent |
| --- | --- | --- |
| `printState()` | `pollStateChange(state)` / `getState()` | Update a status LED color or redraw a screen badge only when the state changes. |
| Countdown in `PairingScan` | `getPairingRemainingSec()` | Show a remaining-seconds timer while scanning. |
| `printPairedDevices()` | `getDeviceName()`, `getPairedCount()`, `getPairedDevice()` | Show the active keyboard name or list saved keyboards on a screen. |
| `[LastError]` line | `getLastError()` | Blink an error LED or show a diagnostic message on timeout or auth failure. |

#### Keystroke input (`BleKbdHost` → Your app)

* Call `pollEvent(ev)` in `loop()` to read decoded ASCII characters (`ev.ascii`), modifier keys, special keys (`ev.special`), and media keys without blocking your UI. For games or real-time controllers, call `setKeyReleaseEvents(true)` in `setup()` to also receive key-up (`ev.pressed == false`) notifications.

### 3. Minimal integration sketch

```cpp
#include <Arduino.h>
#include "BleKbdHost.h"

BleKbdHost keyboard;

void setup() {
    Serial.begin(115200);
    // keyboard.setLayout(BleKbdHost::Layout::JIS); // Optional: JIS layout
    keyboard.begin("ESP32-BleHost");

    if (!keyboard.hasSavedBond()) {
        keyboard.startPairing(30000); // Open a 30-second pairing window
    }
}

void loop() {
    // 1. UI Input Hook: Trigger pairing or unpairing from your button / touch / serial UI
    // if (pairButtonPressed) keyboard.startPairing(30000);
    // if (unpairButtonHeld)  keyboard.requestUnpair();

    // 2. UI Output Hook: Update your LEDs or display when connection state changes
    BleKbdHost::State state;
    if (keyboard.pollStateChange(state)) {
        if (state == BleKbdHost::State::Connected) {
            Serial.printf("Connected to: %s\n", keyboard.getDeviceName());
        }
    }

    // 3. Key Input: Read non-blocking key events
    BleKbdHost::KeyEvent ev;
    while (keyboard.pollEvent(ev)) {
        if (ev.ascii != 0) {
            Serial.print(ev.ascii);
        }
    }
    delay(10);
}
```

> **See complete display UI examples:**
> - **Non-touch screens (M5StickC / Basic):** Check [`examples/ScreenWithoutTouch`](examples.md#2-screenwithouttouch) to see USB Serial provisioning combined with a standalone status badge and display output.
> - **Touchscreens (M5Stack Core2):** Check [`examples/M5Core2_Basic`](examples.md#3-m5core2_basic) to see these hooks wired to touch controls, a countdown timer, a saved device list, and a physical hold-to-unpair button.

---

## Connection and pairing lifecycle

`BleKbdHost` manages BLE connections asynchronously through five states (`BleKbdHost::State`):

1. **`Idle`:** The host enters this state after `begin()` when no saved bonds exist in flash, or after you call `requestUnpair()`. Scanning stops in this state.
2. **`PairingScan`:** Starts when you call `startPairing(timeoutMs)`. The host actively scans for peripherals advertising the BLE HID Service (`0x1812`). If the timeout expires or you call `cancelPairing()`, the host returns to `WaitingReconnect` (if saved bonds exist) or `Idle` (if none exist).
3. **`Connecting`:** Starts when the scan finds a target keyboard. The host verifies the HID service, establishes `Just Works` encryption and bonding, reads the Report Map, switches to Report Mode, subscribes to input reports, and then caches the resolved device name in NVS. If subscription fails during a new pairing, the temporary bond is automatically rolled back.
4. **`Connected`:** Ready to receive keystrokes and Consumer Control events through `pollEvent()` or `readChar()`.

5. **`WaitingReconnect`:** The host enters this state at boot if saved bonds exist, or whenever a bonded keyboard disconnects (such as during power-saving sleep). It watches for bonded addresses—including RPA-resolved addresses—and reconnects without re-pairing when you press a key to wake the keyboard.

```mermaid
stateDiagram-v2
    [*] --> Idle: No bonds
    [*] --> WaitingReconnect: Saved bonds

    Idle --> PairingScan: startPairing()
    PairingScan --> Idle: Timeout / cancel (no bonds)

    WaitingReconnect --> PairingScan: startPairing()
    PairingScan --> WaitingReconnect: Timeout / cancel (saved bonds)

    PairingScan --> Connecting: HID keyboard found
    Connecting --> PairingScan: Failed (time remaining)

    WaitingReconnect --> Connecting: Bonded device wakes
    Connecting --> Connected: Paired and subscribed
    Connected --> WaitingReconnect: Disconnected / sleep
```

> **Additional transitions (omitted from diagram for clarity):**
>
> * Calling `requestUnpair()` from any state clears all saved bonds and returns immediately to `Idle`.
> * Calling `startPairing()` while `Connected` disconnects the current keyboard and enters `PairingScan`.
> * If a connection attempt in `Connecting` fails on reconnect or after the pairing timer has already expired, the host returns directly to `WaitingReconnect` (if saved bonds exist) or `Idle` (if none exist).
> 
> 

---

## Share NimBLE with other libraries

By default, `keyboard.begin("ESP32-BleHost", true)` initializes the NimBLE stack and configures `Just Works` bonding security parameters.

If your application calls `NimBLEDevice::init()` beforehand, pass `initBleStack = false` and configure bonding and ID key distribution in your own initialization code:

```cpp
NimBLEDevice::init("MyCustomApp");
NimBLEDevice::setSecurityAuth(true, false, true);
NimBLEDevice::setSecurityIOCap(BLE_HS_IO_NO_INPUT_OUTPUT);
NimBLEDevice::setSecurityInitKey(BLE_SM_PAIR_KEY_DIST_ENC | BLE_SM_PAIR_KEY_DIST_ID);
NimBLEDevice::setSecurityRespKey(BLE_SM_PAIR_KEY_DIST_ENC | BLE_SM_PAIR_KEY_DIST_ID);

keyboard.begin("MyCustomApp", false);
```

---

## Included examples

The `examples/` directory provides five sketches:

- **`examples/QuickStart`:** Minimal serial monitor sketch for any ESP32 board with no display dependencies.
- **`examples/ScreenWithoutTouch`:** Standalone display sketch for non-touch M5Stack boards (such as M5StickC Plus and M5Stack Basic)—pair in advance over USB Serial, then unplug the cable and type onto the screen with a color connection badge.
- **`examples/M5Core2_Basic`:** Touchscreen UI demonstration for M5Stack Core2 with connection state badges, pairing and unpairing controls, a saved device list from NVS, and a live text input area.
- **`examples/M5Core2_KeyInspector`:** Diagnostic utility for M5Stack Core2 that logs raw HID report packets alongside decoded `KeyEvent` fields, with runtime `US` and `JIS` layout switching.
- **`examples/KeyReleaseEvents`:** Serial monitor sketch demonstrating opt-in key-up (`ev.pressed == false`) events and held-key tracking.

See [Examples](examples.md) for setup details, screen layouts, and controls.
