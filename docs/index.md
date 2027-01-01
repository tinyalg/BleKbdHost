# BleKbdHost

**BleKbdHost** connects wireless **Bluetooth Low Energy (BLE) keyboards** to ESP32 and M5Stack projects on Arduino and native ESP-IDF (built on **NimBLE-Arduino** / **esp-nimble-cpp**).

Pairing (including 6-digit PIN keyboards) and automatic reconnection run in the background so your screen updates and `loop()` stay responsive. Because `BleKbdHost` doesn't lock you into a specific display or button library, you can drive your own LEDs, touchscreens, or serial prompts with simple status checks.

![M5Stack running BleKbdHost with a wireless BLE keyboard (shown in JIS mode; US ANSI layout is the default)](m5stack_keypaletto.jpeg){ width="560" style="display: block; margin: 0 auto;" }
*M5Stack running `M5_TypingBench` with a BLE keyboard(shown in JIS mode; US ANSI is the default layout).*

**[Get started (60s keyboard check)](getting-started.md)** · **[ESP-IDF guide](getting-started.md#using-with-esp-idf)** · **[Examples](examples.md)** · **[API reference](api.md)** · **[Compatibility & HOGP](compatibility.md)** · **[Design notes](design.md)**

---

## Where to start

Pick the guide that matches what you want to do first:

| Goal | Start here |
| --- | --- |
| **Verify your BLE keyboard in 60 seconds (Arduino / PlatformIO)** | [Step 1: Test your keyboard with `QuickStart`](getting-started.md#step-1-test-your-keyboard-with-quickstart) |
| **Use with native ESP-IDF v5.0+** | [Using with ESP-IDF](getting-started.md#using-with-esp-idf) |
| **Wire pairing, passcode, and status hooks into your UI** | [Step 3: Add `BleKbdHost` to your project](getting-started.md#step-3-add-blekbdhost-to-your-project) |
| **Browse complete sketches (headless, non-touch, touchscreen, key-release, benchmark)** | [Examples](examples.md) |
| **Share NimBLE with another BLE service or inspect HOGP internals** | [Share NimBLE](getting-started.md#share-nimble-with-other-libraries) · [Design notes](design.md) |

---

## Will my keyboard work?

`BleKbdHost` targets **standard Bluetooth Low Energy (BLE / HOGP)** keyboards in general—not a fixed vendor whitelist. Because commercial keyboards vary in pairing security and HID report formats, check the criteria below before starting.

### Likely compatible (worth testing)

- **Standard BLE HID (HOGP)** keyboards (typically Bluetooth 4.0 or later)
    - Both **`Just Works`** keyboards and keyboards that require typing a **6-digit numeric PIN / Passkey** during pairing (enable `setPasscodePairing(true)`, already turned on in all included examples)
    - **Keyboard-only** devices without a built-in touchpad or mouse
    - **US ANSI** (default) and **JIS** layouts; switch multi-OS keyboards to **Windows mode** for standard HID keycodes
- **Representative BLE HOGP profiles tried in our tests** (covering 7/8/11-byte key reports, single-/multi-slot array and bitmap media keys, and both pairing modes):
    - **Logitech K250** *(sold as Logicool `K250GRd` in Japan)* — 6-digit Passcode, 7-byte compact HID report, 10-bit bitmap media report, full-size with numpad
    - **BUFFALO BSKBB335SV** — `Just Works`, 11-byte extended HID report, 2-byte array media report, US ANSI layout
    - **THREEPPY MK108** — `Just Works`, 8-byte standard HID report, 2-byte array media report, JIS layout
    - **ELECOM KEY PALETTO (TK-FS10BMKBK)** — `Just Works`, 8-byte standard HID report, hybrid array/bitmap descriptor, compact JIS layout
    - **Keychron B1 Pro** — `Just Works`, 8-byte standard HID report, 12-byte 6-slot array media report (ZMK), US ANSI layout

### Known incompatible

- **Bluetooth Classic (BR/EDR) keyboards:** Older Bluetooth 2.0 / 3.0 keyboards don't use BLE HOGP (`0x1812`) and won't appear during scanning (`Error::PairingTimeout`).
- **Combo / touchpad keyboards with in-band Report IDs:** Devices that prepend a 1-byte Report ID inside GATT notification payloads (such as touchpad combo keyboards or certain 2.4 GHz + BLE combo keyboards) aren't decoded.

> **Keyboard connects, but some keys don't register?** Capture the Report Map and raw HID packets using `M5Core2_KeyInspector` or `setDebugLogCallback()` / `setRawReportCallback()` ([how to inspect](compatibility.md#inspect-unsupported-keyboards)), and share the log in [GitHub Issues](https://github.com/tinyalg/BleKbdHost/issues).

---

## Documentation map

- **[Get started](getting-started.md)** — Flash `QuickStart` (Arduino & ESP-IDF), verify keyboard compatibility, and wire UI hooks.
- **[Examples](examples.md)** — `QuickStart`, `ScreenWithoutTouch`, `M5Core2_Basic`, `M5Core2_KeyInspector`, `KeyReleaseEvents`, `M5_TypingBench`, and ESP-IDF `idf_quickstart`.
- **[API reference](api.md)** — Class methods, `KeyEvent` and `PairedDevice` structs, `SpecialKey` values, JIS notes, and debug logging.
- **[Compatibility and HOGP notes](compatibility.md)** — Tested boards and keyboards, HOGP protocol details, multi-OS / Fn-lock tips, and limitations.
- **[Design notes](design.md)** — Background FreeRTOS architecture, connection sequence, scan duty-cycle policy, and slave-latency deferral.

## License

Released under **The 3-Clause BSD License**.
