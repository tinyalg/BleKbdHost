# BleKbdHost

**BleKbdHost** is a non-blocking **BLE HID Keyboard Host / Central (HOGP)** library for ESP32 (Arduino & native ESP-IDF), built on **NimBLE-Arduino** / **esp-nimble-cpp**.

Connect commercial Bluetooth Low Energy keyboards to ESP32 and M5Stack projects in a few lines of code. You provide your own UI for pairing, using simple hooks for your buttons, LEDs, Serial, or display.

BLE scanning, SMP encryption, 6-digit PIN pairing, Report Map parsing, and fast reconnection run in a background FreeRTOS task—leaving your UI loop completely non-blocking.

![M5Stack running BleKbdHost with a wireless JIS BLE keyboard](m5stack_keypaletto.jpeg){ width="560" style="display: block; margin: 0 auto;" }


## Quick look

Identical C++ API across **Arduino** (`setup()` / `loop()`) and **ESP-IDF** (`app_main()`):

```cpp
#include "BleKbdHost.h"

BleKbdHost keyboard;

// --- 1. Initialize once at startup ---
keyboard.setPasscodePairing(true); // Support 6-digit PIN keyboards (auto-fallback to Just Works)
// keyboard.setLayout(BleKbdHost::Layout::JIS); // Optional: US (default) or JIS layout
keyboard.begin("ESP32-BleHost");

if (!keyboard.hasSavedBond()) {
    keyboard.startPairing(30000);  // Non-blocking 30s scan for new BLE HID keyboards
}

// --- 2. Poll inside your main loop or FreeRTOS task (never blocks UI) ---
// Trigger from your own button, touchscreen, or console:
//   keyboard.startPairing(30000); / keyboard.cancelPairing(); / keyboard.requestUnpair();

BleKbdHost::State state;
if (keyboard.pollStateChange(state)) {
    if (state == BleKbdHost::State::Connected) {
        printf("Connected to: %s\n", keyboard.getDeviceName());
    }
}

// Prompt 6-digit passcode only when requested by the keyboard (e.g., Logicool / Logitech)
uint32_t passcode = 0;
if (keyboard.pollPasscode(passcode)) {
    printf("Type %06lu on your keyboard and press Enter\n", (unsigned long)passcode);
}

// Read decoded ASCII, special/navigation keys, modifiers, and media keys
BleKbdHost::KeyEvent ev;
while (keyboard.pollEvent(ev)) {
    if (ev.ascii != 0) {
        putchar(ev.ascii);
    }
}
```

---

## Key features

- **Keyboard pairing (`Just Works` & 6-digit Passcode)**<br>Implements BLE HOGP Central security with both `Just Works` and opt-in 6-digit `Passkey Entry` (MITM) pairing (`setPasscodePairing(true)`), automatically falling back when pairing with `NoInputNoOutput` keyboards.

- **Automatic reconnection & NVS persistence**<br>Remembers paired keyboards and their names across reboots, reconnecting quickly from keyboard sleep while keeping standby power low.

- **UI-agnostic, non-blocking hooks**<br>Never locks you into a display library or button pin. Drive status LEDs, touchscreens, or serial prompts via `pollStateChange()`, `pollPasscode()`, `getPairingRemainingSec()`, and `getPairedDevice()`.

- **US/JIS keymaps, numeric keypad, and media keys**<br>Switches at runtime between US and JIS (`¥`, `ろ`, `半角/全角`, `無変換`, `変換`, `カタカナ/ひらがな`, `かな`, `英数`), handles numeric keypads with host-side `NumLock`, and parses HID Report Maps (`0x2A4B`) to decode both 16-bit array and 1-bit bitmap Consumer Control media keys.

- **Opt-in key release (key-up) events**<br>Enable `setKeyReleaseEvents(true)` to track held keys (`ev.pressed`) with N-key rollover and synthetic release on disconnect—ideal for games, emulators, and controllers without breaking standard `ev.ascii` text loops.

---


## Will my keyboard work?

Because Bluetooth keyboards vary widely in pairing security and HID report formats, check the criteria below before starting.

### Likely compatible (worth testing)

- **Bluetooth Low Energy (BLE / HOGP)** keyboards (typically Bluetooth 4.0 or later)
    - Both **`Just Works`** keyboards and keyboards that require typing a **6-digit numeric PIN / Passkey** during pairing (enable `setPasscodePairing(true)`, already turned on in all included examples)
    - **Keyboard-only** devices without a built-in touchpad or mouse
    - Multi-OS keyboards switched to **Windows mode** (recommended over iOS / Mac mode, especially for JIS layouts)
- **Models tried in our tests:**
    - **THREEPPY MK108** (`Just Works`, 8-byte HID report, 2-byte media report, JIS layout)
    - **BUFFALO BSKBB335SV** (`Just Works`, 11-byte extended HID report, 2-byte media report, US layout)
    - **Logicool / Logitech K250 (`K250GRd`)** (6-digit Passcode, 7-byte HID report, 10-bit bitmap media report, JIS layout with numpad)

### Known incompatible

- **Bluetooth Classic (BR/EDR) keyboards:** Older Bluetooth 2.0 / 3.0 keyboards don't use BLE HOGP (`0x1812`) and won't appear during scanning (`Error::PairingTimeout`).
- **Combo / touchpad keyboards with in-band Report IDs:** Devices that prepend a 1-byte Report ID inside GATT notification payloads (such as touchpad combo keyboards or certain 2.4 GHz + BLE combo keyboards) aren't decoded.

---

## Test your keyboard first

Before adding `BleKbdHost` to your own project, flash **`QuickStart`** (available for both Arduino and native ESP-IDF) to check whether your keyboard pairs, types, and reconnects properly:

👉 **[Get started & test your keyboard](getting-started.md)** (or jump directly to **[Using with ESP-IDF](getting-started.md#using-with-esp-idf)**)

---

## Documentation

- **[Get started](getting-started.md)** 

    Flash `QuickStart` (Arduino & ESP-IDF), verify keyboard compatibility, and wire UI hooks.

- **[Examples](examples.md)** 

    `QuickStart`, `ScreenWithoutTouch`, `M5Core2_Basic`, `M5Core2_KeyInspector`, `KeyReleaseEvents`, `M5_TypingBench`, and ESP-IDF `idf_quickstart`.

- **[API reference](api.md)** 

    Class methods, `KeyEvent` and `PairedDevice` structs, `SpecialKey` values, JIS notes, and debug logging.

- **[Compatibility and HOGP notes](compatibility.md)** 

    Tested boards and keyboards, HOGP protocol details, multi-OS / Fn-lock tips, and limitations.

- **[Design notes](design.md)**

    Background FreeRTOS architecture, connection sequence, scan duty-cycle policy, and slave-latency deferral.

## License

Released under **The 3-Clause BSD License**.
