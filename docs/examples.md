# Examples

The `examples/` directory contains six sample applications. All six examples enable `setPasscodePairing(true)` out of the box—displaying a 6-digit PIN prompt when pairing keyboards that require Passkey Entry (such as Logitech models) while automatically using `Just Works` for keyboards without PIN entry:

1. **`QuickStart`:** Minimal serial output sketch for any ESP32 board with no display dependencies.
2. **`ScreenWithoutTouch`:** Standalone display sketch for non-touch M5Stack boards (such as M5StickC Plus and M5Stack Basic)—pair in advance over USB Serial, then unplug the cable and type directly onto the screen.
3. **`M5Core2_Basic`:** Practical touchscreen UI template for **M5Stack Core2** showing non-blocking pairing, on-screen 6-digit passcode prompts, an NVS saved keyboard list, and live text typing.
4. **`M5Core2_KeyInspector`:** Hardware diagnostic and keymap verification tool for **M5Stack Core2** with live HID Usage inspection, runtime US/JIS and `NumLock` status, BLE/HOGP diagnostic logging, raw packet dumps, and unmapped key tracking.
5. **`KeyReleaseEvents`:** Serial example for any ESP32 board demonstrating opt-in key-up (`pressed == false`) events and N-key rollover tracking for games, controllers, and emulators.
6. **`M5_TypingBench`:** Smooth 60 fps horizontal-scrolling typing benchmark for `M5Unified` displays (`320x240` or larger, such as M5Stack Gray and Core2 For AWS) measuring WPM, key-hold duration, N-key rollover, and live `US`/`JIS` symbol accuracy.

> **Native ESP-IDF users:** A standalone ESP-IDF counterpart to `QuickStart` is provided in [`idf_examples/idf_quickstart`](#esp-idf-idf_quickstart).

---

## Build and flash the examples

### Arduino IDE

1. Install **BleKbdHost** (and its dependency **NimBLE-Arduino** v2.5.2 or later) from **Tools → Manage Libraries** (also install **M5Unified** if using an M5Stack board).
2. Open any sample directly from **File → Examples → BleKbdHost** (`QuickStart`, `ScreenWithoutTouch`, `M5Core2_Basic`, `M5Core2_KeyInspector`, `KeyReleaseEvents`, or `M5_TypingBench`).
3. Select your ESP32 board and port, then upload the sketch.

### PlatformIO (VS Code extension)

1. Open **PlatformIO Home** in VS Code, click **+ New Project**, select your ESP32 **Board** (such as `Espressif ESP32 Dev Module` or `M5Stack Core2`) with **Framework** set to `Arduino` in the **Project Wizard**, and click **Finish**.
2. Open `platformio.ini` and add `monitor_speed` and `lib_deps` for your target example:

    - For `QuickStart` and `KeyReleaseEvents` on a generic ESP32 board:

        ```ini
        monitor_speed = 115200
        lib_deps =
            tinyalg/BleKbdHost
        ```

    - For `ScreenWithoutTouch`, `M5Core2_Basic`, `M5Core2_KeyInspector`, and `M5_TypingBench` on M5Stack boards:

        ```ini
        monitor_speed = 115200
        lib_deps =
            m5stack/M5Unified@^0.2.29
            tinyalg/BleKbdHost
        ```

3. Open `src/main.cpp` and replace its contents with the `.ino` sketch copied from the [**Examples** tab on the PlatformIO Registry](https://registry.platformio.org/libraries/tinyalg/BleKbdHost/examples) (or from the [GitHub `examples/` directory](https://github.com/tinyalg/BleKbdHost/tree/main/examples)).
4. Click **PlatformIO: Build** → **Upload** → **Serial Monitor** on the VS Code status bar.

---

## 1. `QuickStart`

Source: `examples/QuickStart/QuickStart.ino`

A minimal sketch that prints saved keyboards, connection state changes, 6-digit pairing passcodes (when requested by the keyboard), and typed ASCII characters to the Serial Monitor at `115200` bps.

- **Startup:** Lists all saved keyboards from NVS (`getPairedCount()` and `getPairedDevice()`).
- **First boot (no saved bond):** Opens a 30-second pairing scan (`startPairing(30000)`). Put your BLE keyboard into pairing mode to connect; if the keyboard requests a PIN, type the 6 digits printed on Serial and press `Enter`.
- **Subsequent boots:** Enters `State::WaitingReconnect` and reconnects automatically whenever a bonded keyboard wakes up (without re-entering a passcode).
- **Pair another keyboard or reset bonds:** Send `p` or `u` from the Serial Monitor (no re-flashing required; see valid states below).

### Serial commands

Send single-character commands from the Serial Monitor (`115200` bps):

| Command | Action |
| --- | --- |
| **`p`** | Starts a 30-second pairing scan (`startPairing(30000)`), disconnecting any active session (ignored during `PairingScan` or `Connecting`). |
| **`u`** | Calls `requestUnpair()` to disconnect and erase all saved BLE bonds and cached NVS device names (accepted in `WaitingReconnect` or `Connected`). |

> **JIS keyboard users:** Uncomment `keyboard.setLayout(BleKbdHost::Layout::JIS);` in `setup()` before calling `keyboard.begin()`.

---

## 2. `ScreenWithoutTouch`

Source: `examples/ScreenWithoutTouch/ScreenWithoutTouch.ino`

Designed for display-equipped boards without a touchscreen (such as **M5StickC / M5StickC Plus** and **M5Stack Basic / Gray / Fire**), demonstrating a two-step workflow: pair once via PC, then operate standalone.

Because `BleKbdHost` persists bonds in flash/NVS across power cycles, pairing does not need an on-device menu—leaving your board's physical buttons free for your own application:

1. **Provision via USB Serial:** Connect the board to a PC to pair a keyboard (automatically on first boot, or by sending `p` over Serial; if the keyboard requests a 6-digit passcode, Serial prints the digits to type). You can also unpair (`u`) or switch layouts (`l`) from the Serial Monitor.
2. **Unplug and use standalone:** Disconnect the USB cable and run on battery or external power. The board reconnects automatically using the stored bond without prompting for a passcode, shows the live connection state via a `26x26` color badge at the top-left corner, and prints typed characters directly to `M5.Display`.

### Status badge colors

A `26x26` square at `(0, 0)` indicates the current `BleKbdHost::State` during standalone operation:

| State | Badge color | Meaning |
| --- | --- | --- |
| `State::Idle` | Light grey | No saved bonds; scanning stopped |
| `State::WaitingReconnect` | Blue | Waiting for a bonded keyboard to wake up |
| `State::PairingScan` | Orange | Actively scanning for a new keyboard (30s window) |
| `State::Connecting` | Yellow / Magenta | Yellow while connecting and setting up HID; Magenta while waiting for 6-digit passcode entry |
| `State::Connected` | Green | Connected and ready for keyboard input |

### Serial commands

When connected to a PC, send single-character commands from the Serial Monitor (`115200` bps):

| Command | Action |
| --- | --- |
| **`p`** | Starts a 30-second pairing scan (`startPairing(30000)`), disconnecting any active session (ignored during `PairingScan` or `Connecting`). |
| **`u`** | Calls `requestUnpair()` to disconnect and erase all saved BLE bonds and cached NVS device names (accepted in `WaitingReconnect` or `Connected`). |
| **`l`** | Toggles keymap decoding at runtime between `Layout::US` and `Layout::JIS`. |

---

## 3. `M5Core2_Basic`

Source: `examples/M5Core2_Basic/M5Core2_Basic.ino`

A clean reference implementation demonstrating how to integrate `BleKbdHost` into an interactive GUI loop without blocking touch input or display rendering.

### Screen layout

The application divides the `320x240` screen into three independent regions:

- **Top status badge (`y = 0..26`):** Displays the current `BleKbdHost::State`, pairing countdown timer (`getPairingRemainingSec()`), 6-digit `PASSCODE` prompt (`getActivePasscode()`), or connected keyboard name (`getDeviceName()`). Also acts as a touch button.
- **Center typing area (`y = 30..166`):** Hardware-accelerated vertical scrolling text region (`setScrollRect`) that prints decoded ASCII characters (`ev.ascii`) as you type.
- **Saved keyboards panel (`y = 168..240`):** Lists up to three bonded keyboards retrieved with `getPairedCount()` and `getPairedDevice()`, highlighting the active device with a green asterisk (`*`).

### Status badge colors

| State | Badge color | Label |
| --- | --- | --- |
| `State::Idle` | Dark grey | `KB: NONE [TAP TO PAIR]` |
| `State::WaitingReconnect` | Navy | `KB: STANDBY [TAP:NEW]` |
| `State::PairingScan` | Orange | `PAIRING (<sec>s)` |
| `State::Connecting` | Orange / Magenta | `KB: CONNECTING...` (or Magenta `PASSCODE: <6 digits> [Enter]` during PIN entry) |
| `State::Connected` | Dark green | `KB: <Device Name>` |

### Controls

| Input | Action |
| --- | --- |
| **Tap top status bar** | Starts a 30-second pairing scan (`startPairing(30000)`) when disconnected. |
| **Hold `BtnC` (1.5 seconds)** | Calls `requestUnpair()` to disconnect and erase all saved BLE bonds and cached NVS device names (accepted in `WaitingReconnect` or `Connected`). |

> **JIS keyboard users:** Uncomment `keyboard.setLayout(BleKbdHost::Layout::JIS);` in `setup()` before calling `keyboard.begin()`.

---

## 4. `M5Core2_KeyInspector`

Source: `examples/M5Core2_KeyInspector/M5Core2_KeyInspector.ino`

A full diagnostic workbench designed to verify every key on US and JIS keyboards—including Shift layers, modifiers, function keys, numeric keypad / `NumLock` toggling, JIS conversion keys, and both array and bitmap Consumer Control media keys—and to inspect unknown BLE HID keyboards.

### Screen layout

- **Top status bar (`y = 0..26`):** Touch-activated connection status bar, countdown timer, and magenta 6-digit `PASSCODE` prompt.
- **Inspector panel (`y = 28..96`):**
  - Shows the active layout (`US` or `JIS`) and host `NumLock` state (`ON` or `OFF`).
  - Displays decoded output in green (`'a' (0x61)`), the `SpecialKey` name in cyan (`[Enter]`, `[VolUp]`, `[Calculator]`, `[Muhenkan]`), or `(unmapped)` in orange.
  - Displays the raw hexadecimal HID Usage ID (`Code:0x04` or `Cons:0x00E9`), active modifier flags (`S` = Shift, `C` = Ctrl, `A` = Alt, `G` = GUI), and mapped `SpecialKey`.
- **Typing preview area (`y = 100..215`):** Scrolling text preview for printable characters.
- **Bottom button bar (`y = 218..240`):** On-screen labels for `BtnA` (`US->JIS` / `JIS->US`), `BtnB` (`Clear`), and `BtnC` (`Unpair` with live `Hold..` / `Done!` feedback).

### Controls

| Input | Action |
| --- | --- |
| **Tap top status bar** | Starts a 30-second pairing scan (`startPairing(30000)`) when disconnected. |
| **Tap `BtnA`** | Toggles keymap decoding at runtime between `Layout::US` and `Layout::JIS`. |
| **Tap `BtnB`** | Clears the typing area and prints a summary of all unique unmapped keycodes and consumer codes to the Serial Monitor. |
| **Hold `BtnC` (1.5 seconds)** | Calls `requestUnpair()` to clear all saved BLE bonds and NVS names (accepted in `WaitingReconnect` or `Connected`). |

### Serial Monitor output

`M5Core2_KeyInspector` registers both `setDebugLogCallback()` (for SMP authentication, Report Map hex dumps, and characteristic discovery logs) and `setRawReportCallback()` (for raw GATT notifications alongside decoded `KeyEvent` rows) at `115200` bps:

```text
=== BleKbdHost Full Key & BLE/HID Inspector ===
...
[HID] Consumer Map  : Bitmap on Report ID=5 (10 bits mapped, 2 bytes)
[BLE] Ready         : Connected to "Logi K250" [xx:xx:xx:xx:xx:xx]
Layout | Source      | Mod    | Special        | ASCII
[RAW] handle=0x0024 len= 7 data: 02 1F 00 00 00 00 00
JIS    | Key :0x1F   | Mod:02 | Sp:None           | 0x22 (")
[RAW] handle=0x0024 len= 7 data: 02 00 00 00 00 00 00
[RAW] handle=0x0032 len= 2 data: 08 00
JIS    | Cons:0x0192 | Mod:-- | Sp:Calculator     | --
[RAW] handle=0x0032 len= 2 data: 00 00
```

If a key produces neither an ASCII character nor a known `SpecialKey`, the inspector flags it with `<--- [UNMAPPED KEY!]` or `<--- [UNMAPPED CONSUMER!]` and records its code so you can review all missing keys at once by pressing **`BtnB`**.

---

## 5. `KeyReleaseEvents`

Source: `examples/KeyReleaseEvents/KeyReleaseEvents.ino`

Demonstrates how to opt in to key-up events (`setKeyReleaseEvents(true)`) and track currently held keys in real time without interfering with standard `ev.ascii` text input.

- **Unified event queue:** Processes both key-down (`ev.pressed == true`) and key-up (`ev.pressed == false`) events in order through `pollEvent()`.
- **Safe coexistence with text input:** Because key-up events always set `ev.ascii = 0` (including `Enter`, `Backspace`, and `Tab`), code checking `ev.ascii != 0` never prints characters twice.
- **Physical key tracking (`HeldKeyTracker`):** Matches released keys by `ev.keycode` (standard keys) or `ev.consumerCode` (media keys) rather than `ev.ascii`, handling N-key rollover, mid-press `Shift` changes, and synthetic release events on BLE disconnect.

### Serial commands

Send single-character commands from the Serial Monitor (`115200` bps):

| Command | Action |
| --- | --- |
| **`p`** | Starts a 30-second pairing scan (`startPairing(30000)`), disconnecting any active session (ignored during `PairingScan` or `Connecting`). |
| **`u`** | Calls `requestUnpair()` to disconnect and erase all saved BLE bonds and cached NVS device names (accepted in `WaitingReconnect` or `Connected`). |
| **`r`** | Toggles `setKeyReleaseEvents(true / false)` at runtime to compare default vs. key-release behavior. |
| **`l`** | Toggles keymap decoding at runtime between `Layout::US` and `Layout::JIS`. |

### Serial Monitor output

```text
=== BleKbdHost KeyReleaseEvents Example ===
Commands: [p] Pair  [u] Unpair  [r] Toggle Release  [l] US/JIS
[State] Connected to: BT5 Keyboard (Saved: 1)
[DOWN] key=0x04 mod=0x00 special=None(0) ascii=0x61 ('a')   | Held: [0x04]
[DOWN] key=0x05 mod=0x00 special=None(0) ascii=0x62 ('b')   | Held: [0x04 0x05]
[UP  ] key=0x04 mod=0x00 special=None(0) ascii=0x00 (none)  | Held: [0x05]
[UP  ] key=0x05 mod=0x00 special=None(0) ascii=0x00 (none)  | Held: (none)
[DOWN] consumer=0x00EA special=VolumeDown(47) ascii=0x00 (none)  | Held: [Consumer:0x00EA]
[UP  ] consumer=0x00EA special=VolumeDown(47) ascii=0x00 (none)  | Held: (none)
```

---

## 6. `M5_TypingBench`

Source: `examples/M5_TypingBench/M5_TypingBench.ino`

An interactive typing benchmark for `M5Unified` boards with a `320x240` or larger screen (supporting physical `BtnA`/`BtnB`/`BtnC` buttons on M5Stack Gray as well as touch controls on Core2 For AWS). While the other examples focus on functional integration and diagnostics, `M5_TypingBench` lets you evaluate how `BleKbdHost` performs under sustained, high-speed typing alongside continuous display animation.

### What this example verifies

- **Non-blocking coexistence with 60 fps SPI rendering:** Animates an eased horizontal-scrolling text lane using an offscreen `M5Canvas` sprite while draining `pollEvent()` in the same `loop()`, confirming that BLE HID reception and SPI display transfers don't stall each other.
- **Key-release accuracy and N-key rollover (`setKeyReleaseEvents(true)`):** Measures per-key hold duration in milliseconds (key-down to key-up) and counts overlapping keystrokes (`Rollover`) during fast typing to verify that notifications aren't dropped or coalesced.
- **Live `Layout::US` / `Layout::JIS` symbol accuracy:** Includes C++ and symbol-heavy benchmark prompts—automatically flagging likely layout mismatches when shifted symbol keys differ between US and JIS keyboards.
- **Callback-free `loop()` integration and standby power saving:** Handles BLE state transitions (including automatic backlight sleep in `WaitingReconnect` and instant wake on `Connecting`), 6-digit passcode prompts, button/touch input, and frame rendering sequentially inside `loop()` without asynchronous UI callbacks.


---

## ESP-IDF: `idf_quickstart`

Source: `idf_examples/idf_quickstart/main/main.cpp`

A native ESP-IDF v5.0+ console application providing the exact same behavior and serial commands (`'p'` to pair, `'u'` to unpair, 6-digit passcode prompts, saved bond listing, and live ASCII typing) as [`examples/QuickStart`](#1-quickstart).

### Create and flash from the ESP Component Registry

```bash
idf.py create-project-from-example "tinyalg/blekbdhost:idf_quickstart"
cd idf_quickstart
idf.py set-target esp32s3   # or esp32, esp32c3, esp32c6, esp32h2
idf.py flash monitor
```

### Build from a cloned repository

Clone into a lowercase `blekbdhost` directory (ESP-IDF resolves local `override_path` component names from the directory name):

```bash
git clone https://github.com/tinyalg/BleKbdHost.git blekbdhost
cd blekbdhost/idf_examples/idf_quickstart
idf.py set-target esp32s3
idf.py flash monitor
```

> **Console input over native USB (`ESP32-S3` / `C3` / `C6` / `H2`):** If your board connects via its built-in USB Serial/JTAG port rather than an external USB-UART bridge, uncomment `CONFIG_ESP_CONSOLE_USB_SERIAL_JTAG=y` in `sdkconfig.defaults` before building so `'p'` and `'u'` keystrokes from `idf.py monitor` reach `stdin`.
