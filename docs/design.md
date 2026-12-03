# Design notes

`BleKbdHost` sits between your application loop and **NimBLE-Arduino**, turning low-level BLE protocol steps into a non-blocking, five-state keyboard host that stays responsive and cool in compact enclosures.

## Architecture overview (the big picture)

Connecting a BLE keyboard spans several protocol layers. `BleKbdHost` leaves radio and BLE stack management to **NimBLE-Arduino**, handles the **HID over GATT Profile (HOGP)** workflow in a background FreeRTOS task, and exposes a minimal non-blocking boundary to your `loop()`.

```mermaid
flowchart TB
    subgraph App["Your Application (Arduino loop)"]
        UI["Buttons / Touch / LEDs / Display"]
    end

    subgraph Host["BleKbdHost (FreeRTOS Worker Task)"]
        SM["5-State Controller<br>and Scan Policy"]
        HOGP["HOGP Setup and<br>HID Key Decoder"]
        NVS["NVS Device<br>Name Cache"]
    end

    subgraph Stack["NimBLE-Arduino (BLE Stack)"]
        GAP["GAP<br>Scan & Connect"]
        SMP["SMP<br>Encrypt & Bond"]
        GATT["GATT Client<br>Services & Notify"]
    end

    KB["BLE Keyboard (HOGP Peripheral)"]

    App -- "Non-blocking commands (atomic flags)" --> Host
    Host -- "State & KeyEvent queue" --> App
    Host -- "GAP / SMP / GATT calls" --> Stack
    Stack <--> KB
```

### Responsibility split

| Layer | Protocol / mechanism | What it handles |
| --- | --- | --- |
| **Your application** | Arduino `loop()` | Reads `pollStateChange()` and `pollEvent()`, drives LEDs/displays, and triggers `startPairing()` or `requestUnpair()` from your UI. |
| **`BleKbdHost`** | FreeRTOS task + Queue + NVS | Manages the 5-state lifecycle, scan duty cycles, RPA address matching, HOGP initialization order, HID-to-ASCII/JIS decoding, and NVS device name caching. |
| **`NimBLE-Arduino`** | GAP, SMP, GATT | Performs radio scanning, link establishment, `Just Works` encryption and flash bond storage, GATT service discovery, and notification callbacks. |

---

## End-to-end connection sequence

The sequence below shows how `BleKbdHost` coordinates NimBLE layers across **initial pairing**, **keystroke delivery**, and **low-power reconnection** without blocking `loop()`.

```mermaid
sequenceDiagram
    participant App as App (loop)
    participant Host as BleKbdHost (Worker)
    participant NimBLE as NimBLE (GAP/SMP/GATT)
    participant KB as BLE Keyboard

    Note over App,KB: 1. Pairing & HOGP setup (non-blocking)
    App->>Host: startPairing(30000)
    Host-->>App: returns immediately
    Host->>NimBLE: GAP Active Scan (80% duty)
    KB-->>NimBLE: Advertisement + Scan Response (UUID 0x1812)
    NimBLE-->>Host: HID device found → stop scan

    Host->>NimBLE: GAP Connect
    NimBLE<<->>KB: BLE link established
    Host->>NimBLE: GATT Verify HID Service (0x1812)
    Host->>NimBLE: SMP Encrypt & Bond (Just Works)
    NimBLE<<->>KB: Keys exchanged & stored in flash

    Host->>NimBLE: GATT Read Report Map (0x2A4B) & set Report Mode (0x2A4E)
    Host->>NimBLE: GATT Subscribe all Notify Reports (0x2A4D)
    Host->>Host: Save device name in NVS → State::Connected

    Note over App,KB: 2. Active typing (scan stopped)
    KB-->>NimBLE: GATT Notification (HID report)
    NimBLE-->>Host: Decode US/JIS key → push to FreeRTOS queue
    App->>Host: pollEvent(ev)
    Host-->>App: KeyEvent (non-blocking)

    Note over App,KB: 3. Sleep & low-power reconnection
    KB--xNimBLE: Keyboard sleeps / disconnects
    NimBLE-->>Host: onDisconnect → State::WaitingReconnect
    Host->>NimBLE: GAP Passive Scan (20% duty, no SCAN_REQ)
    KB-->>NimBLE: Wake advertisement (directed or RPA)
    NimBLE-->>Host: Bonded address matched → stop scan & reconnect
```

---

## Key design decisions

### Why BLE HID hosts need more than a generic GATT client

Standard BLE client tutorials—such as reading a temperature sensor—rarely work with commercial keyboards because HOGP enforces stricter protocol rules across GAP, SMP, and GATT:

- **Verify HID before encrypting:** During `Connecting`, `BleKbdHost` checks for the HID service (`0x1812`) before calling `secureConnection()`. This avoids bonding with unrelated peripherals, and if report subscription fails during a new pairing, the temporary bond is rolled back automatically.
- **Encryption and bonding are mandatory:** Commercial keyboards withhold input notifications until SMP encryption completes. `BleKbdHost` configures `Just Works` bonding and ID key distribution so NimBLE can store long-term keys across reboots.
- **Report Map read and multi-characteristic subscription:** Many keyboards expect the host to read the Report Map (`0x2A4B`) and switch to Report Mode (`0x2A4E = 0x01`) just like desktop operating systems. Because standard keys and media keys often live on separate `0x2A4D` characteristics, `BleKbdHost` subscribes to every Notify-capable `0x2A4D` endpoint (falling back to Boot Keyboard Input `0x2A22` only if none exist).
- **RPA address normalization on reconnect:** After bonding, keyboards using Resolvable Private Addresses can advertise with resolved address types (`PUBLIC_ID` / `RANDOM_ID`). Normalizing address types and matching against NimBLE's stored bond list prevents "pairs once, never reconnects" failures.
- **Background FreeRTOS worker:** Connection setup, service discovery, and encryption can take seconds. Running them in a dedicated task (`BleKbTask`) keeps `loop()`, display refreshes, and touch input responsive.

### Five-state lifecycle and scan strategy

`BleKbdHost` uses five explicit states so both UI feedback and radio power draw stay predictable. In particular, standby reconnection and new-device pairing have opposite radio requirements:

| State | Scan mode | Interval / window (duty) | Purpose |
| --- | --- | --- | --- |
| `Idle` | Stopped | — | No saved bonds; zero scan power. |
| `WaitingReconnect` | Passive (`SCAN_REQ` off) | `150 ms` / `30 ms` (20%) | Minimizes power and heat in compact devices (such as M5StickC Plus) while catching bonded keyboards immediately on initial packets. |
| `PairingScan` | Active (`SCAN_REQ` on) | `100 ms` / `80 ms` (80%) | Time-limited window that requests Scan Responses to reliably inspect the HID Service UUID (`0x1812`). |
| `Connecting` | Stopped | — | Radio stops scanning before `connect()` and HOGP setup. |
| `Connected` | Stopped | — | Pure 1-to-1 HID link with no background scan overhead. |

### Decoupling UI from BLE state

Embedded boards lack a built-in OS Bluetooth settings screen, and their available controls vary widely—from headless boards to touchscreens. Keeping UI logic outside `BleKbdHost` lets one core work across all of them:

- **Transition-driven status hooks (`pollStateChange()`):** Displays and LEDs only redraw when the state changes rather than on every `loop()` cycle.
- **Provision once, run standalone:** Because bonds and device names persist in flash/NVS, non-touch boards (such as `ScreenWithoutTouch`) can pair over USB Serial during initial setup, then run unplugged without sacrificing physical buttons to a pairing menu.
- **Safe coexistence of text input and key-up events:** Opt-in key-release events (`setKeyReleaseEvents(true)`) always clear `ev.ascii = 0` on key-up and emit synthetic releases on disconnect, so text code checking `ev.ascii != 0` never prints duplicate characters.
