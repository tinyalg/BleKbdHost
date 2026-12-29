
# Get started

Before integrating `BleKbdHost` into your own project, test your Bluetooth keyboard with the **`QuickStart`** example to verify pairing, typing, and automatic reconnection.

## Requirements

- **Hardware:** ESP32-based board (ESP32, ESP32-S3, ESP32-C3, ESP32-C6, or ESP32-H2)
- **Framework & Dependencies:**
  - **Arduino (PlatformIO / Arduino IDE):** Arduino core for ESP32 with `h2zero/NimBLE-Arduino` **v2.5.2 or later** (and `M5Unified` v0.2.29 or later on M5Stack boards)
  - **ESP-IDF:** ESP-IDF **v5.0 or later** with `h2zero/esp-nimble-cpp` **v2.5.2 or later** (resolved automatically via the ESP Component Registry)

> **Using native ESP-IDF?** Jump directly to [Using with ESP-IDF](#using-with-esp-idf) for ESP Component Registry commands, required `sdkconfig` settings, and an `app_main()` template.

---

## Step 1: Test your keyboard with `QuickStart`

### 1. Flash `QuickStart`

#### Using Arduino IDE

1. Install **esp32** by Espressif Systems in **Tools → Board → Boards Manager**.
2. Install **BleKbdHost** in **Tools → Manage Libraries** (install dependencies such as **NimBLE-Arduino** v2.5.2 or later when prompted, and **M5Unified** if using an M5Stack board).
3. Open **File → Examples → BleKbdHost → QuickStart**, upload it to your board, and open the Serial Monitor at **`115200` bps**.

#### Using PlatformIO (VS Code extension)

1. Open **PlatformIO Home** in VS Code, click **+ New Project**, select your ESP32 **Board** with **Framework** set to `Arduino` in the **Project Wizard**, and click **Finish**.
2. Open `platformio.ini` and add `monitor_speed` and `lib_deps`:

    ```ini
    monitor_speed = 115200
    lib_deps =
        tinyalg/BleKbdHost
    ```

3. Open `src/main.cpp` and replace its contents with `QuickStart.ino`—copied either from the [**Examples** tab on the PlatformIO Registry](https://registry.platformio.org/libraries/tinyalg/BleKbdHost/examples) or from the [`QuickStart` sketch below](#quickstart-sketch-examplesquickstartquickstartino).
4. Click **PlatformIO: Build** → **Upload** → **Serial Monitor** on the VS Code status bar.

### 2. Run the 3-point check

1. **Pairing:** On first boot with no saved bond, `QuickStart` starts a **30-second pairing scan**. Put your keyboard into pairing mode:
   - If `[Passcode] Type XXXXXX on your keyboard and press Enter` appears (common on Logitech keyboards), type those 6 digits on the keyboard and press **`Enter`**.
   - Check that `[State] Connected to: <Keyboard Name>` appears in the Serial Monitor.
2. **Typing:** Type letters, numbers (including numeric keypad keys if present), symbols, `Enter`, and `Backspace` on your keyboard and confirm they appear in the Serial Monitor.
   - *JIS keyboard users:* Uncomment `keyboard.setLayout(BleKbdHost::Layout::JIS);` in `setup()` and switch multi-OS keyboards to **Windows mode** if symbols don't match keycaps.
3. **Sleep & Reconnection:** Turn off the keyboard (or let it enter sleep mode), then turn it back on or press a key. Confirm that it reconnects automatically without re-entering a passcode.
    - To test another keyboard, send **`p`** from the Serial Monitor.
    - To erase all saved bonds, send **`u`** from the Serial Monitor.

### `QuickStart` sketch (`examples/QuickStart/QuickStart.ino`)

```cpp
// Uncomment the next line on M5Stack Core2 in Arduino IDE to initialize power management:
// #define USE_M5UNIFIED
#ifdef USE_M5UNIFIED
#include <M5Unified.h>
#endif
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
            Serial.printf("[State] Connected to: %s (Send 'p' to pair new, 'u' to unpair)\n",
                          keyboard.getDeviceName());
            break;
    }

    const char* errStr = errorToString(keyboard.getLastError());
    if (errStr != nullptr) {
        Serial.printf("  [LastError] %s\n", errStr);
    }
}

void setup() {
#ifdef USE_M5UNIFIED
    // Initialize power management (mutes speaker noise on Core2) and show banner
    auto cfg = M5.config();
    M5.begin(cfg);
    M5.Display.setTextSize(2);
    M5.Display.println("BleKbdHost");
    M5.Display.println("QuickStart\n");
    M5.Display.println("Open Serial Monitor");
    M5.Display.println("(115200 bps)");
#endif

    Serial.begin(115200);
    delay(200);
    Serial.println("\n=== BleKbdHost QuickStart ===");

    // Optional: Use Japanese (JIS) layout instead of default US layout
    // keyboard.setLayout(BleKbdHost::Layout::JIS);

    // Enable 6-digit passcode prompt on Serial Monitor (required by Logitech, etc.)
    // Remove or set to false on headless boards without Serial/display output.
    keyboard.setPasscodePairing(true);

    keyboard.begin("ESP32-BleHost");
    printPairedDevices();

    // If no keyboard has been paired yet, open a 30-second pairing window
    if (!keyboard.hasSavedBond()) {
        Serial.println("Starting 30-second pairing scan...");
        keyboard.startPairing(30000);
    }
}

void loop() {
    // Serial commands: 'p' to start pairing, 'u' to unpair saved bonds
    while (Serial.available() > 0) {
        char cmd = (char)Serial.read();
        if (cmd == 'p' || cmd == 'P') {
            BleKbdHost::State cur = keyboard.getState();
            if (cur == BleKbdHost::State::PairingScan || cur == BleKbdHost::State::Connecting) {
                Serial.println("Pairing already in progress; wait for timeout.");
            } else {
                Serial.println("Starting 30-second pairing scan...");
                keyboard.startPairing(30000);
            }
        } else if (cmd == 'u' || cmd == 'U') {
            BleKbdHost::State cur = keyboard.getState();
            if (cur == BleKbdHost::State::WaitingReconnect || cur == BleKbdHost::State::Connected) {
                Serial.println("Unpairing all saved keyboards...");
                keyboard.requestUnpair();
            } else {
                Serial.println("Unpair is only available while Connected or WaitingReconnect.");
            }
        }
    }

    BleKbdHost::State state;
    if (keyboard.pollStateChange(state)) {
        printState(state);
        if (state == BleKbdHost::State::Connected || state == BleKbdHost::State::Idle) {
            printPairedDevices();
        }
    }

    // Prompt 6-digit passcode when requested during pairing
    uint32_t passcode = 0;
    if (keyboard.pollPasscode(passcode)) {
        Serial.printf("  [Passcode] Type %06lu on your keyboard and press Enter\n",
                      (unsigned long)passcode);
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
| **`[LastError] AuthFailed`** | **Authentication failed.** Check that you typed all 6 digits and pressed `Enter` before timeout, put the keyboard into fresh pairing mode to clear any stale bond, and ensure `keyboard.setPasscodePairing(true)` is called before `begin()` in custom sketches. |
| **`[LastError] SubscribeFailed`** or **`NoHidService`** | **Incompatible.** The peripheral doesn't expose standard BLE HID Input Report characteristics (`0x2A4D` / `0x2A22`). |
| **`[State] Connected`** appears, but pressing keys prints nothing | **Likely incompatible.** The keyboard may prepend an in-band Report ID byte (such as touchpad combo keyboards). Inspect logs and raw packets with `setDebugLogCallback()`, `setRawReportCallback()`, or `M5Core2_KeyInspector` (see [Compatibility and HOGP notes](compatibility.md#inspect-unsupported-keyboards)). |
| Stays in **`[State] WaitingReconnect`** and ignores key presses | **Keyboard paired to another host.** If you connected the keyboard to a PC/phone since pairing, switch back to the ESP32 channel (multi-host keyboards) or put the keyboard into pairing mode and press **`p`** (`startPairing()`) to re-pair. |

---

## Step 3: Add `BleKbdHost` to your project

Once your keyboard passes `QuickStart`, add `BleKbdHost` to your own sketch and connect its pairing and status hooks to your hardware UI.

### 1. Add the library

#### PlatformIO

Add `BleKbdHost` to `lib_deps` in your `platformio.ini` (`NimBLE-Arduino` is resolved automatically):

```ini
lib_deps =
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
| Send `'p'` | `startPairing(30000)` | Press a physical pairing button or tap a screen button to start a 30-second pairing scan. |
| Send `'u'` | `requestUnpair()` | Hold a reset button (such as `BtnC` in `M5Core2_Basic`) while connected or waiting to reconnect to erase saved bonds. |

#### Status feedback (`BleKbdHost` → LEDs / Display)

| `QuickStart` serial output | Library hook | Typical hardware UI equivalent |
| --- | --- | --- |
| `printState()` | `pollStateChange(state)` / `getState()` | Update a status LED color or redraw a screen badge only when the state changes. |
| `[Passcode]` prompt | `pollPasscode(code)` / `getActivePasscode(code)` | Display the 6-digit PIN on a screen or over Serial until authentication completes. |
| Countdown in `PairingScan` | `getPairingRemainingSec()` | Show a remaining-seconds timer while scanning. |
| `printPairedDevices()` | `getDeviceName()`, `getPairedCount()`, `getPairedDevice()` | Show the active keyboard name or list saved keyboards on a screen. |
| `[LastError]` line | `getLastError()` | Blink an error LED or show a diagnostic message on timeout or auth failure. |

#### Keystroke input (`BleKbdHost` → Your app)

- Call `pollEvent(ev)` in `loop()` to read decoded ASCII characters (`ev.ascii`), modifier keys, special/numpad keys (`ev.special`), and media keys without blocking your UI. Host-side `NumLock` is enabled by default (`setNumLock(true)`), and you can call `setKeyReleaseEvents(true)` in `setup()` to also receive key-up (`ev.pressed == false`) notifications.

### 3. Minimal integration sketch

```cpp
#include <Arduino.h>
#include "BleKbdHost.h"

BleKbdHost keyboard;

void setup() {
    Serial.begin(115200);
    // keyboard.setLayout(BleKbdHost::Layout::JIS); // Optional: JIS layout
    keyboard.setPasscodePairing(true);              // Optional: Enable 6-digit PIN pairing
    keyboard.begin("ESP32-BleHost");

    if (!keyboard.hasSavedBond()) {
        keyboard.startPairing(30000); // Open a 30-second pairing window
    }
}

void loop() {
    // 1. UI Input Hook: Trigger pairing or unpairing from your button / touch / serial UI
    // if (pairButtonPressed) keyboard.startPairing(30000);
    // if (unpairButtonHeld)  keyboard.requestUnpair();

    // 2. UI Output Hook: Update your LEDs or display on state changes and passcode prompts
    BleKbdHost::State state;
    if (keyboard.pollStateChange(state)) {
        if (state == BleKbdHost::State::Connected) {
            Serial.printf("Connected to: %s\n", keyboard.getDeviceName());
        }
    }

    uint32_t passcode = 0;
    if (keyboard.pollPasscode(passcode)) {
        Serial.printf("Type passcode %06lu and press Enter\n", (unsigned long)passcode);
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
> - **Non-touch screens (M5StickC / Basic):** Check [`examples/ScreenWithoutTouch`](examples.md#2-screenwithouttouch) to see USB Serial provisioning (including 6-digit passcode entry) combined with a standalone status badge and display output.
> - **Touchscreens (M5Stack Core2):** Check [`examples/M5Core2_Basic`](examples.md#3-m5core2_basic) to see these hooks wired to touch controls, an on-screen passcode banner, a countdown timer, a saved device list, and a physical hold-to-unpair button.

---

## Connection and pairing lifecycle

`BleKbdHost` manages BLE connections asynchronously through five states (`BleKbdHost::State`):

1. **`Idle`:** The host enters this state after `begin()` when no saved bonds exist in flash, or after you call `requestUnpair()`. Scanning stops in this state.
2. **`PairingScan`:** Starts when you call `startPairing(timeoutMs)`. The host actively scans for peripherals advertising the BLE HID Service (`0x1812`). If the timeout expires, the host returns to `WaitingReconnect` (if saved bonds exist) or `Idle` (if none exist).
3. **`Connecting`:** Starts when the scan finds a target keyboard. The host keeps slave latency at `0` for fast setup, verifies the HID service, performs `Just Works` or 6-digit `Passkey Entry` encryption and bonding, parses the Report Map, switches to Report Mode, subscribes to input reports, restores the keyboard's power-saving connection parameters, and caches the resolved device name in NVS. If subscription fails during a new pairing, the temporary bond is automatically rolled back.
4. **`Connected`:** Ready to receive keystrokes and Consumer Control events through `pollEvent()` or `readChar()`.
5. **`WaitingReconnect`:** The host enters this state at boot if saved bonds exist, or whenever a bonded keyboard disconnects (such as during power-saving sleep). It watches for bonded addresses—including RPA-resolved addresses—and reconnects using the stored bond without prompting for a passcode again.

```mermaid
stateDiagram-v2
    [*] --> Idle: No bonds
    [*] --> WaitingReconnect: Saved bonds

    Idle --> PairingScan: startPairing()
    PairingScan --> Idle: Timeout (no bonds)

    WaitingReconnect --> PairingScan: startPairing()
    PairingScan --> WaitingReconnect: Timeout (saved bonds)

    PairingScan --> Connecting: HID keyboard found
    Connecting --> PairingScan: Failed (time remaining)

    WaitingReconnect --> Connecting: Bonded device wakes
    Connecting --> Connected: Paired and subscribed
    Connected --> WaitingReconnect: Disconnected / sleep
```

> **Additional transitions (omitted from diagram for clarity):**
>
> * Calling `startPairing()` while `Connected` disconnects the current keyboard and enters `PairingScan` (ignored during `PairingScan` or `Connecting`).
> * Calling `requestUnpair()` while `WaitingReconnect` or `Connected` disconnects any active link, clears managed bonds, and returns to `Idle` (ignored in `Idle`, `PairingScan`, or `Connecting`).
> * If a connection attempt in `Connecting` fails on reconnect or after the pairing timer has already expired, the host returns directly to `WaitingReconnect` (if saved bonds exist) or `Idle` (if none exist).

---

## Share NimBLE with other libraries

By default, `keyboard.begin("ESP32-BleHost", true)` initializes the NimBLE stack and configures security parameters matching `setPasscodePairing()`.

If your application calls `NimBLEDevice::init()` beforehand, pass `initBleStack = false` and configure bonding, IO capabilities, and ID key distribution in your own initialization code:

```cpp
bool usePasscode = true; // Set false for headless Just Works-only setups
keyboard.setPasscodePairing(usePasscode);

NimBLEDevice::init("MyCustomApp");
NimBLEDevice::setSecurityAuth(true, usePasscode, true);
NimBLEDevice::setSecurityIOCap(
    usePasscode ? BLE_HS_IO_DISPLAY_ONLY : BLE_HS_IO_NO_INPUT_OUTPUT);
NimBLEDevice::setSecurityInitKey(BLE_SM_PAIR_KEY_DIST_ENC | BLE_SM_PAIR_KEY_DIST_ID);
NimBLEDevice::setSecurityRespKey(BLE_SM_PAIR_KEY_DIST_ENC | BLE_SM_PAIR_KEY_DIST_ID);

keyboard.begin("MyCustomApp", false);
```

---

## Using with ESP-IDF

`BleKbdHost` compiles on **ESP-IDF v5.0+** (using `h2zero/esp-nimble-cpp`) with the exact same C++ API as Arduino.

### 1. Try the ESP-IDF `idf_quickstart` example

Create a standalone project directly from the ESP Component Registry, set your chip target (such as `esp32` or `esp32s3`), and flash:

```bash
idf.py create-project-from-example "tinyalg/blekbdhost:idf_quickstart"
cd idf_quickstart
idf.py set-target esp32s3
idf.py flash monitor
```

The console workflow (`'p'` to pair, `'u'` to unpair, 6-digit passcode prompt, and live typing) is identical to the Arduino `QuickStart` in [Step 1](#2-run-the-3-point-check) and [Step 2](#step-2-check-the-test-result).

> **Native USB Serial/JTAG boards (ESP32-S3 / C3 / C6 / H2):** By default, ESP-IDF treats USB Serial/JTAG as an output-only secondary console, so typing `'p'` or `'u'` in `idf.py monitor` won't register. Uncomment `CONFIG_ESP_CONSOLE_USB_SERIAL_JTAG=y` in `sdkconfig.defaults` (before running `set-target`, or delete `sdkconfig` and rebuild) to enable console input over native USB.
>
> **Switching from Arduino on the same board:** Arduino and ESP-IDF default partition tables use different NVS sizes. Run `idf.py erase-flash` once when switching frameworks so stale partition data does not corrupt NVS bond storage.

### 2. Add `BleKbdHost` to an existing ESP-IDF project

1. Add the component dependency (this automatically pulls `h2zero/esp-nimble-cpp`):

    ```bash
    idf.py add-dependency "tinyalg/blekbdhost"
    ```

2. Enable NimBLE Central/Observer roles and **NVS bond persistence** in your project's `sdkconfig.defaults` (without `CONFIG_BT_NIMBLE_NVS_PERSIST=y`, paired bonds are lost on reboot):

    ```ini
    CONFIG_BT_ENABLED=y
    CONFIG_BT_NIMBLE_ENABLED=y
    CONFIG_BT_NIMBLE_ROLE_CENTRAL=y
    CONFIG_BT_NIMBLE_ROLE_OBSERVER=y
    CONFIG_BT_NIMBLE_NVS_PERSIST=y
    ```


*(If your project already has a generated `sdkconfig`, delete it or apply these options via `idf.py menuconfig`.)*

### 3. Minimal `app_main()` integration

Initialize `nvs_flash` at startup, then use `BleKbdHost` inside `app_main()` or a dedicated FreeRTOS task:

```cpp
#include <cstdio>
#include <unistd.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs_flash.h"
#include "BleKbdHost.h"

static BleKbdHost keyboard;

extern "C" void app_main(void) {
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    // keyboard.setLayout(BleKbdHost::Layout::JIS); // Optional: JIS layout
    keyboard.setPasscodePairing(true);              // Optional: Enable 6-digit PIN pairing
    keyboard.begin("ESP32-BleHost");

    if (!keyboard.hasSavedBond()) {
        keyboard.startPairing(30000);
    }

    while (true) {
        BleKbdHost::State state;
        if (keyboard.pollStateChange(state) && state == BleKbdHost::State::Connected) {
            printf("Connected to: %s\n", keyboard.getDeviceName());
        }

        uint32_t passcode = 0;
        if (keyboard.pollPasscode(passcode)) {
            printf("Type passcode %06lu and press Enter\n", (unsigned long)passcode);
        }

        BleKbdHost::KeyEvent ev;
        while (keyboard.pollEvent(ev)) {
            if (ev.ascii != 0) {
                putchar(ev.ascii);
                fflush(stdout);
                fsync(fileno(stdout));
            }
        }
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}
```

---

## Included examples

The repository provides six Arduino sketches in `examples/` and an ESP-IDF project in `idf_examples/` (all with 6-digit passcode pairing enabled out of the box):

- **`examples/QuickStart`:** Minimal serial monitor sketch for any ESP32 board with no display dependencies.
- **`examples/ScreenWithoutTouch`:** Standalone display sketch for non-touch M5Stack boards (such as M5StickC Plus and M5Stack Basic)—pair in advance over USB Serial, then unplug the cable and type onto the screen with a color connection badge.
- **`examples/M5Core2_Basic`:** Touchscreen UI demonstration for M5Stack Core2 with connection state and passcode badges, pairing and unpairing controls, a saved device list from NVS, and a live text input area.
- **`examples/M5Core2_KeyInspector`:** Diagnostic utility for M5Stack Core2 that logs BLE/HOGP setup details and raw HID packets alongside decoded `KeyEvent` fields, with runtime `US`/`JIS` switching and a `NumLock` indicator.
- **`examples/KeyReleaseEvents`:** Serial monitor sketch demonstrating opt-in key-up (`ev.pressed == false`) events and held-key tracking.
- **`examples/M5_TypingBench`:** Smooth 60 fps horizontal-scrolling typing benchmark for `M5Unified` displays (`320x240` or larger) measuring WPM, key-hold duration, N-key rollover, and live `US`/`JIS` symbol accuracy.
- **`idf_examples/idf_quickstart`:** ESP-IDF console counterpart to `QuickStart` with identical `'p'` / `'u'` commands and 6-digit passcode prompts.

See [Examples](examples.md) for setup details, screen layouts, and controls.
