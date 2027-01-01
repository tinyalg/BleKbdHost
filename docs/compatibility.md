# Compatibility and HOGP notes

## Tested hardware and keyboards

### Tested ESP32 boards

Primary development and test target:

- **M5Stack Core2 For AWS:** M5Stack Core2 main control unit paired with the M5GO-Bottom For AWS expansion base (320×240 touchscreen UI).

Additionally tested on:

- **M5StickC Plus:** Compact non-touch unit equipped with an ESP32-PICO-D4 module and a 1.14" (135×240) LCD.
- **M5Stack Gray:** Classic non-touch M5Stack Core unit equipped with a 2.0" (320×240) LCD and three physical buttons.
- **HiLetgo ESP32 NodeMCU development board:** Generic `esp32dev` board equipped with an ESP32-WROOM-32D module (serial-only / headless).

### Tested BLE keyboards

`BleKbdHost` targets standard BLE HOGP keyboards in general rather than a fixed model whitelist. The keyboards below were tested to cover distinct HOGP profiles (7/8/11-byte key reports, single- and multi-slot array as well as bitmap Consumer Control reports, and both `Just Works` and 6-digit `Passkey Entry` pairing):

- **Logitech K250** *(sold as Logicool `K250GRd` in Japan)*: 6-digit `Passkey Entry` (MITM) pairing (`setPasscodePairing(true)`), compact 7-byte HID input report without a reserved byte, and 10-bit bitmap Consumer Control report (Report ID 5), full-size JIS layout with numeric keypad.

    ![Logitech K250 (Logicool K250GRd)](k250_jis.jpeg){width="650"}

- **BUFFALO BSKBB335SV:** `Just Works` pairing, extended 11-byte HID input report, and 2-byte array Consumer Control report, US ANSI layout.

    ![BUFFALO Bluetooth keyboard BSKBB335SV](us.jpeg){width="500"}

- **THREEPPY MK108:** `Just Works` pairing, standard 8-byte HID input report, and 2-byte array Consumer Control report, JIS layout.

    ![THREEPPY Bluetooth keyboard MK108](jis.jpeg){width="500"}

- **ELECOM KEY PALETTO (TK-FS10BMKBK):** `Just Works` pairing, standard 8-byte HID input report, and hybrid Consumer Control descriptor (2-byte array + 1-byte padded bitmap; no physical media keys), compact JIS layout.

    ![ELECOM Key Paletto](key_paletto.jpeg){width="500"}

- **Keychron B1 Pro:** `Just Works` pairing, standard 8-byte HID input report, and 12-byte multi-slot array Consumer Control report (`6 × 16-bit`, ZMK firmware layout; omits `0x2A4E` Protocol Mode), US ANSI layout (tested in physical `Win` mode).

    ![Keychron B1 Pro](keychron_b1_pro.jpeg){width="550"}

---

## HID over GATT Profile (HOGP) implementation

- Supports both **`Just Works`** (default) and **6-digit `Passkey Entry` (MITM)** pairing (`setPasscodePairing(true)`), with automatic fallback to `Just Works` when pairing with `NoInputNoOutput` keyboards.
- Reads and parses the HID Report Map (`0x2A4B`), switches to Report Mode (`0x01`) when exposed, and binds Report Reference descriptors (`0x2908`) so commercial keyboards transmit standard keys, numpad keys, and media keys reliably.
- Supports **7-byte**, **8-byte**, and **11-byte** keyboard input reports alongside both **single-/multi-slot array** and **1-bit bitmap** Consumer Control reports, while ignoring vendor-specific control packets (such as 19-byte Logitech HID++ notifications).
- Validates peripheral connection parameter requests against BLE Core Specification bounds, defers pre-encryption and non-zero slave latency updates during `State::Connecting` (while allowing post-SMP `Latency=0` updates and prioritizing NVS cached device names for fast setup), and restores the keyboard's power-saving parameters once HID subscription finishes.
- Normalizes Resolvable Private Address (RPA) types for reliable automatic reconnection after a reboot or keyboard sleep.

`BleKbdHost` implements a BLE **HOGP Report Host** conforming to Bluetooth SIG specifications:

| GATT service, characteristic, or descriptor | UUID | Role in `BleKbdHost` |
| --- | --- | --- |
| **GAP Service / Device Name** | `0x1800` / `0x2A00` | Fallback name resolution when neither the advertisement nor the NVS cache provides the device name. |
| **HID Service** | `0x1812` | Required service filter during `PairingScan` and pre-encryption verification. |
| **Report Map** | `0x2A4B` | Read during connection setup to satisfy commercial keyboard requirements and extract Consumer Control (`0x000C`) array and 1-bit bitmap layouts. |
| **Protocol Mode** | `0x2A4E` | Written with `0x01` (**Report Mode**) when present to activate multimedia Consumer Control reports and extended rollover reports. |
| **Report** | `0x2A4D` | Subscribes to **all** Notify-capable `0x2A4D` characteristics, covering standard keyboard, multimedia, and vendor endpoints. |
| **Report Reference** | `0x2908` | Read on Notify-capable `0x2A4D` characteristics to bind Consumer Control array and bitmap Report IDs (and on all `0x2A4D` endpoints when debug logging is active). |
| **Boot Keyboard Input** | `0x2A22` | Automatic fallback when a peripheral exposes no Notify-capable `0x2A4D` characteristics. |
| **Boot Keyboard Output** | `0x2A32` | `sendLedReport()` writes to this characteristic to control NumLock, CapsLock, and ScrollLock LEDs where supported. |

---

## Supported HID report formats

`BleKbdHost` classifies incoming notifications using bound `0x2908` handles, Report Map metadata, and payload length:

1. **7-byte compact keyboard report (`len == 7`)**
   `[Modifier, Key1, Key2, Key3, Key4, Key5, Key6]` (6-key rollover without a reserved byte, used by keyboards such as the Logitech K250)
2. **8-byte standard keyboard report (`len == 8`)**
   `[Modifier, Reserved, Key1, Key2, Key3, Key4, Key5, Key6]` (standard 6-key rollover)
3. **11-byte extended keyboard report (`len == 11`)**
   `[Modifier, Key1, Key2, Key3, Key4, Key5, Key6, Key7, Key8, Key9, Key10]` (10-key rollover without a reserved byte, used by keyboards such as BUFFALO)
4. **Single- and multi-slot array Consumer Control reports (up to 8 slots, 8- to 16-bit elements)**
   Array of Consumer Usage IDs from HID Usage Page `0x0C` extracted via Report Map (`0x2A4B`) and bound via Report Reference (`0x2908`)—covering standard 2-byte single-usage reports (`[UsageLSB, UsageMSB]`), 12-bit padded reports (BUFFALO), and 12-byte 6-slot reports (`6 × 16-bit`, ZMK / Keychron B1 Pro), with a 2-byte fallback when Report Map metadata is unavailable
5. **1- to 4-byte bitmap Consumer Control report (up to 32 mapped bits)**
   Bitfield where each bit maps to a Consumer Usage ID extracted automatically from the keyboard's Report Map (`0x2A4B`) and bound via Report Reference (`0x2908`) (for example, 2-byte / 10-bit Report ID 5 on the Logitech K250)

> Notifications with other lengths—such as 19-byte Logitech HID++ vendor reports—are ignored by the key decoder (though still visible via `setRawReportCallback()`).

---

## Multi-OS and Fn-lock tips

- **Enable passcode pairing for keyboards that require PIN entry:** Keyboards from brands such as Logitech *(Logicool in Japan)* mandate 6-digit Passkey Entry during initial pairing. Call `keyboard.setPasscodePairing(true)` before `keyboard.begin()` and display the code returned by `pollPasscode()` so the user can type the 6 digits and press `Enter`. Once bonded, reconnections use the stored LTK without prompting again.
- **Use Windows mode on multi-OS keyboards:** On keyboards with a physical `Win` / `Mac` switch (such as Keychron models) or OS mode shortcuts (such as `Fn + Q` / `Fn + W` / `Fn + E` on THREEPPY models), select **Windows mode** for standard HID keycodes, `GUI` / `Alt` modifier positions, and JIS conversion keys (`0x35` Hankaku/Zenkaku, `0x8A` Henkan, `0x8B` Muhenkan).
- **Toggle `Fn + Esc` for F1–F12 vs. media keys:** Compact and Logitech keyboards often default the top row to media/system shortcuts (`Brightness`, `Calculator`, `Volume`, or OS chord shortcuts like `Win + Tab` and `Win + Shift + S`). Press **`Fn + Esc`** on the keyboard to toggle Fn-lock if you prefer direct `F1`–`F12` keycodes without holding `Fn`.

---

## Known limitations

- **Composite reports with in-band leading Report IDs (such as 9-byte packets):**
  BLE HOGP normally separates reports by GATT characteristic handle (`0x2908`) and omits the Report ID byte from notification payloads. Combo devices that prepend a 1-byte Report ID inside the GATT payload itself (`[ReportID, Modifier, Reserved, Key1..Key6]`) aren't decoded.
- **Consumer Control reports exceeding 32 bitmap bits or 8 array slots:**
  The automatic Report Map parser maps up to 32 Consumer Control flag bits (4 bytes) in bitmap mode and up to 8 simultaneous usage slots in array mode.
- **Bluetooth Classic (BR/EDR) keyboards:**
  Older Bluetooth 2.0/3.0 keyboards use the Classic HID profile rather than BLE HOGP (`0x1812`) and won't appear during `PairingScan`.
- **Single active connection:**
  Multiple keyboards can be bonded in flash, and `WaitingReconnect` connects to whichever saved keyboard wakes first, but only one keyboard can remain actively connected at a time.

---

## Inspect unsupported keyboards

If a keyboard connects (`State::Connected`) during [QuickStart](getting-started.md) but certain keys don't register, flash `examples/M5Core2_KeyInspector` (M5Stack Core2) or add both callbacks right before `keyboard.begin("ESP32-BleHost");` in `examples/QuickStart/QuickStart.ino`:

```cpp
// On ESP-IDF (idf_quickstart), replace Serial.println / Serial.printf with printf.
keyboard.setDebugLogCallback([](const char* msg) {
    Serial.println(msg);
});

keyboard.setRawReportCallback([](uint16_t handle, const uint8_t* data, size_t len) {
    Serial.printf("[RAW] handle=0x%04X len=%2u data:", handle, (unsigned)len);
    for (size_t i = 0; i < len; i++) {
        Serial.printf(" %02X", data[i]);
    }
    Serial.println();
});
```

### Capturing a diagnostic log for GitHub Issues

To share a usable log in [GitHub Issues](https://github.com/tinyalg/BleKbdHost/issues) (using the **Keyboard Compatibility / Issue Report** template), capture a single Serial Monitor session (`115200` bps) following these steps:

1. **Start from a fresh pairing:** If already paired, send `u` (unpair), wait for `[State] Idle`, and then send `p` (pair) over Serial, and put the keyboard into pairing mode so the connection log captures the full `[HID] Report Map` (`Map[...]`) hex dump and `[HID] Char 0x2A4D` descriptor summary.
2. **Press one baseline key, then each problem key once:** After `[State] Connected` appears, press **`a`** once as a baseline, then slowly press each missing or misbehaving key once (on `M5Core2_KeyInspector`, press **`BtnB`** afterward to print the `Unmapped Codes` summary).
3. **Include the key order and full output:** Note the exact order of keys you pressed and paste the unedited Serial output from boot through the `[RAW]` lines.
