# BleKbdHost

[![Release](https://img.shields.io/github/v/release/tinyalg/BleKbdHost?label=release&style=plastic)](https://github.com/tinyalg/BleKbdHost/releases/latest)
[![Release Date](https://img.shields.io/github/release-date/tinyalg/BleKbdHost?style=plastic)](https://github.com/tinyalg/BleKbdHost/releases/latest)
[![Docs](https://img.shields.io/badge/docs-mkdocs-blue?style=plastic)](https://blekbdhost.tinyalg.com/)
[![License](https://img.shields.io/github/license/tinyalg/BleKbdHost?style=plastic)](https://github.com/tinyalg/BleKbdHost/blob/main/LICENSE)

**BleKbdHost** connects wireless **Bluetooth Low Energy (BLE) keyboards** to ESP32 and M5Stack projects on Arduino and native ESP-IDF (built on **NimBLE-Arduino** / **esp-nimble-cpp**).

Read typed text, special keys, and media keys in just a few lines of code. Pairing (including 6-digit PIN keyboards) and automatic reconnection run in the background so your `loop()` stays responsive—and you provide your own UI using simple checks for your buttons, LEDs, Serial, or display.

## Quick look

Identical C++ API across <strong>Arduino</strong> (`setup()` / `loop()`) and <strong>ESP-IDF</strong> (`app_main()`):

```cpp
#include "BleKbdHost.h"

BleKbdHost keyboard;

// --- 1. Initialize once at startup ---
keyboard.setPasscodePairing(true); // Support 6-digit PIN keyboards (auto-fallback to Just Works)
// keyboard.setLayout(BleKbdHost::Layout::JIS); // Optional: US ANSI (default) or JIS layout
keyboard.begin("ESP32-BleHost");

if (!keyboard.hasSavedBond()) {
    keyboard.startPairing(30000);  // Non-blocking 30s scan for new BLE HID keyboards
}

// --- 2. Poll inside your main loop or FreeRTOS task (never blocks UI) ---
// Trigger from your own button, touchscreen, or console:
//   keyboard.startPairing(30000); / keyboard.requestUnpair();

BleKbdHost::State state;
if (keyboard.pollStateChange(state)) {
    if (state == BleKbdHost::State::Connected) {
        printf("Connected to: %s\n", keyboard.getDeviceName());
    }
}

// Prompt 6-digit passcode only when requested by the keyboard (e.g., Logitech)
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

Call `BleKbdHost` methods from a single loop or task (such as Arduino `loop()`) to keep all keyboard input and state handling in one place.

---

## Key features

- <strong>Standard BLE HOGP pairing (`Just Works` & 6-digit Passcode):</strong> Supports `Just Works` and opt-in 6-digit `Passkey Entry` (MITM) via `setPasscodePairing(true)`, automatically falling back for `NoInputNoOutput` keyboards.
- **Fast reconnection & scoped NVS persistence:** Saves keyboard bonds and names across reboots, reconnects quickly from keyboard sleep at low scan duty, and isolates keyboard bonds when sharing NimBLE (`initBleStack = false`).
- **UI-agnostic, non-blocking hooks:** No display or button dependency. Drive LEDs, displays, or serial prompts via `pollStateChange()`, `pollPasscode()`, `getPairingRemainingSec()`, and `getPairedDevice()`.
- **US ANSI (default) & JIS keymaps, numpad, and media keys:** Switches layouts at runtime (including host-side `NumLock` and Japanese IME keys), handles 7/8/11-byte keyboard reports, and parses HID Report Maps (`0x2A4B`) for both array and bitmap Consumer Control media keys.
- **Opt-in key release (key-up) events:** Enable `setKeyReleaseEvents(true)` for held-key tracking (`ev.pressed`), N-key rollover, and synthetic release on disconnect without breaking `ev.ascii` text loops.

---

## Installation

### PlatformIO (Arduino)

Add to `platformio.ini`:

```ini
lib_deps =
    tinyalg/BleKbdHost
```

### Arduino IDE

Install **BleKbdHost** (and its dependency **NimBLE-Arduino** v2.5.2+) from **Tools → Manage Libraries**, then open **File → Examples → BleKbdHost → QuickStart**.

### ESP-IDF (ESP Component Registry)

Requires **ESP-IDF v5.0+**. Add the component (`h2zero/esp-nimble-cpp` is resolved automatically):

```bash
idf.py add-dependency "tinyalg/blekbdhost"
```

Or create a ready-to-build project from the included `idf_quickstart` example:

```bash
idf.py create-project-from-example "tinyalg/blekbdhost:idf_quickstart"
```

> Enable NimBLE Central/Observer roles and `CONFIG_BT_NIMBLE_NVS_PERSIST=y` in `sdkconfig.defaults`. See the [ESP-IDF setup guide](https://blekbdhost.tinyalg.com/getting-started/#using-with-esp-idf) for details.

---

## Keyboard compatibility (60-second check)

Designed for standard **BLE HID (HOGP)** keyboard-only devices (`Just Works` and 6-digit PIN models; Bluetooth Classic 2.0/3.0 keyboards and touchpad combo devices with in-band Report IDs are not supported). Flash `QuickStart` first to verify your keyboard in 60 seconds:

- 👉 **[Get started & check keyboard compatibility](https://blekbdhost.tinyalg.com/getting-started/)**
- **Keyboard connects, but some keys don't register?** Capture the Report Map and raw HID packets with `setDebugLogCallback()` / `setRawReportCallback()` (or `M5Core2_KeyInspector`) and share them in [GitHub Issues](https://github.com/tinyalg/BleKbdHost/issues) — see [Inspect unsupported keyboards](https://blekbdhost.tinyalg.com/compatibility/#inspect-unsupported-keyboards).

---

## Documentation

Full guides, examples, and protocol notes live at **[blekbdhost.tinyalg.com](https://blekbdhost.tinyalg.com/)**:

- **[Get started](https://blekbdhost.tinyalg.com/getting-started/)** — Flash `QuickStart` (Arduino & ESP-IDF), verify keyboard compatibility, and wire UI hooks.
- **[Examples](https://blekbdhost.tinyalg.com/examples/)** — `QuickStart`, `ScreenWithoutTouch`, `M5Core2_Basic`, `M5Core2_KeyInspector`, `KeyReleaseEvents`, `M5_TypingBench`, and ESP-IDF `idf_quickstart`.
- **[API reference](https://blekbdhost.tinyalg.com/api/)** — Class methods, `KeyEvent` and `PairedDevice` structs, `SpecialKey` values, JIS notes, and debug logging.
- **[Compatibility and HOGP notes](https://blekbdhost.tinyalg.com/compatibility/)** — Tested boards and keyboards, HOGP protocol details, multi-OS / Fn-lock tips, and limitations.
- **[Design notes](https://blekbdhost.tinyalg.com/design/)** — Background FreeRTOS architecture, connection sequence, scan duty-cycle policy, and slave-latency deferral.

## License

Released under **The 3-Clause BSD License**.
