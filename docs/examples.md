# Examples

The `examples/` directory contains four sample applications:

1. **`QuickStart`:** Minimal serial output sketch for any ESP32 board with no display dependencies.
2. **`KeyReleaseEvents`:** Serial example for any ESP32 board demonstrating opt-in key-up (`pressed == false`) events and N-key rollover tracking for games, controllers, and emulators.
3. **`M5Core2_Basic`:** Practical touchscreen UI template for **M5Stack Core2** showing non-blocking pairing, an NVS saved keyboard list, and live text typing.
4. **`M5Core2_KeyInspector`:** Hardware diagnostic and keymap verification tool for **M5Stack Core2** with live HID Usage inspection, runtime US and JIS switching, raw packet logging, and unmapped key tracking.

---

## Build and flash the examples

### Arduino IDE (no cloning or file copying required)

1. Install **BleKbdHost** (and its dependency **NimBLE-Arduino** v2.5.2 or later) from **Tools → Manage Libraries** (also install **M5Unified** if using an M5Stack board).
2. Open any sample directly from **File → Examples → BleKbdHost** (`QuickStart`, `KeyReleaseEvents`, `M5Core2_Basic`, or `M5Core2_KeyInspector`).
3. Select your ESP32 board and port, then upload the sketch.

### PlatformIO — Option 1: Clone the repository

Clone the repository to build and flash any example without copying files. Select an environment (`quickstart`, `key_release_events`, `m5core2_basic`, or `m5core2_inspector`) from the PlatformIO status bar in VS Code, or run one of the following commands in your terminal:

```bash
git clone https://github.com/tinyalg/BleKbdHost.git
cd BleKbdHost

# Minimal serial example (default board: esp32dev)
pio run -e quickstart -t upload -t monitor

# Key-down / key-up event tracking example (board: esp32dev)
pio run -e key_release_events -t upload -t monitor

# M5Stack Core2 touchscreen UI example
pio run -e m5core2_basic -t upload

# M5Stack Core2 keymap and raw report inspector
pio run -e m5core2_inspector -t upload
```

> **Board selection:** The `quickstart` and `key_release_events` environments target generic `esp32dev` boards. On **M5Stack Core2**, run `pio run -e m5core2_quickstart -t upload -t monitor` so `M5Unified` initializes power management and mutes speaker noise, or try the touchscreen apps (`m5core2_basic` and `m5core2_inspector`).

### PlatformIO — Option 2: Copy into your own PlatformIO project

To try an example inside a separate PlatformIO project, add the required libraries to `lib_deps` in your `platformio.ini` and copy the `.ino` sketch from the [GitHub `examples/` directory](https://github.com/tinyalg/BleKbdHost/tree/main/examples) (or `.pio/libdeps/<env>/BleKbdHost/examples/` after building once) into your project as `src/main.cpp`.

For `QuickStart` and `KeyReleaseEvents` on a generic ESP32 board:

```ini
[env:esp32dev]
platform = espressif32
board = esp32dev
framework = arduino
monitor_speed = 115200
lib_deps =
    h2zero/NimBLE-Arduino@^2.5.2
    tinyalg/BleKbdHost
```

For `M5Core2_Basic` and `M5Core2_KeyInspector` on M5Stack Core2:

```ini
[env:m5stack-core2]
platform = espressif32
board = m5stack-core2
framework = arduino
monitor_speed = 115200
lib_deps =
    m5stack/M5Unified@^0.2.29
    h2zero/NimBLE-Arduino@^2.5.2
    tinyalg/BleKbdHost
```

---

## 1. `QuickStart`

Source: `examples/QuickStart/QuickStart.ino`

A minimal sketch that prints saved keyboards, connection state changes, and typed ASCII characters to the Serial Monitor at `115200` bps.

- **Startup:** Lists all saved keyboards from NVS (`getPairedCount()` and `getPairedDevice()`).
- **First boot (no saved bond):** Opens a 30-second pairing scan (`startPairing(30000)`). Put your BLE keyboard into pairing mode to connect.
- **Subsequent boots:** Enters `State::WaitingReconnect` and reconnects automatically whenever a bonded keyboard wakes up.
- **Pair another keyboard or reset bonds:** Send `p` or `u` from the Serial Monitor at any time (no re-flashing required).

### Serial commands

Send single-character commands from the Serial Monitor (`115200` bps):

| Command | Action |
| --- | --- |
| **`p`** | Starts a 30-second pairing scan (`startPairing(30000)`), disconnecting any active session, or cancels an active scan (`cancelPairing()`). |
| **`u`** | Calls `requestUnpair()` to disconnect and erase all saved BLE bonds and cached NVS device names. |

> **JIS keyboard users:** Uncomment `keyboard.setLayout(BleKbdHost::Layout::JIS);` in `setup()` before calling `keyboard.begin()`.

---

## 2. `KeyReleaseEvents`

Source: `examples/KeyReleaseEvents/KeyReleaseEvents.ino`

Demonstrates how to opt in to key-up events (`setKeyReleaseEvents(true)`) and track currently held keys in real time without interfering with standard `ev.ascii` text input.

* **Unified event queue:** Processes both key-down (`ev.pressed == true`) and key-up (`ev.pressed == false`) events in order through `pollEvent()`.
* **Safe coexistence with text input:** Because key-up events always set `ev.ascii = 0` (including `Enter`, `Backspace`, and `Tab`), code checking `ev.ascii != 0` never prints characters twice.
* **Physical key tracking (`HeldKeyTracker`):** Matches released keys by `ev.keycode` (standard keys) or `ev.consumerCode` (media keys) rather than `ev.ascii`, handling N-key rollover, mid-press `Shift` changes, and synthetic release events on BLE disconnect.

### Serial commands

Send single-character commands from the Serial Monitor (`115200` bps):

| Command | Action |
| --- | --- |
| **`p`** | Starts a 30-second pairing scan or cancels an active scan. |
| **`u`** | Calls `requestUnpair()` to disconnect and erase all saved BLE bonds and cached NVS device names. |
| **`r`** | Toggles `setKeyReleaseEvents(true / false)` at runtime to compare default vs. key-release behavior. |
| **`l`** | Toggles keymap decoding at runtime between `Layout::US` and `Layout::JIS`. |

### Serial Monitor output

```text
=== BleKbdHost KeyReleaseEvents Example ===
Commands: [p] Pair/Cancel  [u] Unpair  [r] Toggle Release  [l] US/JIS
[State] Connected to: BT5 Keyboard (Saved: 1)
[DOWN] key=0x04 mod=0x00 special=None(0) ascii=0x61 ('a')   | Held: [0x04]
[DOWN] key=0x05 mod=0x00 special=None(0) ascii=0x62 ('b')   | Held: [0x04 0x05]
[UP  ] key=0x04 mod=0x00 special=None(0) ascii=0x00 (none)  | Held: [0x05]
[UP  ] key=0x05 mod=0x00 special=None(0) ascii=0x00 (none)  | Held: (none)
[DOWN] consumer=0x00EA special=VolumeDown(46) ascii=0x00 (none)  | Held: [Consumer:0x00EA]
[UP  ] consumer=0x00EA special=VolumeDown(46) ascii=0x00 (none)  | Held: (none)
```

---

## 3. `M5Core2_Basic`

Source: `examples/M5Core2_Basic/M5Core2_Basic.ino`

A clean reference implementation demonstrating how to integrate `BleKbdHost` into an interactive GUI loop without blocking touch input or display rendering.

### Screen layout

The application divides the `320x240` screen into three independent regions:

- **Top status badge (`y = 0..26`):** Displays the current `BleKbdHost::State`, pairing countdown timer (`getPairingRemainingSec()`), or connected keyboard name (`getDeviceName()`). Also acts as a touch button.
- **Center typing area (`y = 30..166`):** Hardware-accelerated vertical scrolling text region (`setScrollRect`) that prints decoded ASCII characters (`ev.ascii`) as you type.
- **Saved keyboards panel (`y = 168..240`):** Lists up to three bonded keyboards retrieved with `getPairedCount()` and `getPairedDevice()`, highlighting the active device with a green asterisk (`*`).

### Status badge colors

| State | Badge color | Label |
| --- | --- | --- |
| `State::Idle` | Dark grey | `KB: NONE [TAP TO PAIR]` |
| `State::WaitingReconnect` | Navy | `KB: STANDBY [TAP:NEW]` |
| `State::PairingScan` | Orange | `PAIRING (<sec>s) [TAP:STOP]` |
| `State::Connecting` | Orange | `KB: CONNECTING...` |
| `State::Connected` | Dark green | `KB: <Device Name>` |

### Controls

| Input | Action |
| --- | --- |
| **Tap top status bar** | Starts a 30-second pairing scan (`startPairing(30000)`) when disconnected, or cancels an active scan (`cancelPairing()`). |
| **Hold `BtnC` (1.5 seconds)** | Calls `requestUnpair()` to disconnect and erase all saved BLE bonds and cached NVS device names. |

> **JIS keyboard users:** Uncomment `keyboard.setLayout(BleKbdHost::Layout::JIS);` in `setup()` before calling `keyboard.begin()`.

---

## 4. `M5Core2_KeyInspector`

Source: `examples/M5Core2_KeyInspector/M5Core2_KeyInspector.ino`

A diagnostic workbench designed to verify every key on US and JIS keyboards—including Shift layers, modifiers, function keys, JIS conversion keys, and 16-bit Consumer Control media keys—and to inspect unknown BLE HID keyboards.

### Screen layout

- **Top status bar (`y = 0..26`):** Touch-activated connection status bar and countdown timer.
- **Inspector panel (`y = 28..96`):**
  - Shows the active layout (`US` or `JIS`).
  - Displays decoded output in green (`'a' (0x61)`), the `SpecialKey` name in cyan (`[Enter]`, `[VolUp]`, `[Muhenkan]`), or `(unmapped)` in orange.
  - Displays the raw hexadecimal HID Usage ID (`Code:0x04` or `Cons:0x00E9`), active modifier flags (`S` = Shift, `C` = Ctrl, `A` = Alt, `G` = GUI), and mapped `SpecialKey`.
- **Typing preview area (`y = 100..240`):** Scrolling text preview for printable characters.

### Controls

| Input | Action |
| --- | --- |
| **Tap top status bar** | Starts a 30-second pairing scan or cancels an active scan. |
| **Tap `BtnA`** | Toggles keymap decoding at runtime between `Layout::US` and `Layout::JIS`. |
| **Tap `BtnB`** | Clears the typing area and prints a summary of all unique unmapped keycodes and consumer codes to the Serial Monitor. |
| **Hold `BtnC` (1.5 seconds)** | Calls `requestUnpair()` to clear all saved BLE bonds and NVS names. |

### Serial Monitor output

`M5Core2_KeyInspector` registers `setRawReportCallback()` to log every incoming GATT notification alongside the decoded `KeyEvent` row at `115200` bps:

```text
=== BleKbdHost Full Key Verification ===
Layout | Source      | Mod    | Special        | ASCII
[RAW] handle=0x0015 len= 8 data: 02 00 1F 00 00 00 00 00
JIS    | Key :0x1F   | Mod:02 | Sp:None        | 0x22 (")
[RAW] handle=0x0015 len= 8 data: 02 00 00 00 00 00 00 00
[RAW] handle=0x0019 len= 2 data: E9 00
JIS    | Cons:0x00E9 | Mod:-- | Sp:VolUp       | --
[RAW] handle=0x0019 len= 2 data: 00 00
```

If a key produces neither an ASCII character nor a known `SpecialKey`, the inspector flags it with `<--- [UNMAPPED KEY!]` or `<--- [UNMAPPED CONSUMER!]` and records its code so you can review all missing keys at once by pressing **`BtnB`**.