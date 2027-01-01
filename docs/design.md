# Design notes

`BleKbdHost` sits between your application and the NimBLE C++ stack (**NimBLE-Arduino** on Arduino, **esp-nimble-cpp** on ESP-IDF), turning low-level BLE protocol steps into a non-blocking, five-state keyboard host that stays responsive and cool in compact enclosures.

## Architecture overview (the big picture)

Connecting a BLE keyboard spans several protocol layers. `BleKbdHost` leaves radio and BLE stack management to **NimBLE-Arduino** / **esp-nimble-cpp**, handles the **HID over GATT Profile (HOGP)** workflow in a background FreeRTOS task, and exposes a minimal non-blocking boundary to your main loop.

```mermaid
flowchart TB
    subgraph App["Your Application (Arduino loop / ESP-IDF task)"]
        UI["Buttons / Touch / LEDs / Display"]
    end

    subgraph Host["BleKbdHost (FreeRTOS Worker Task)"]
        SM["5-State Controller,<br>Scan & ConnParams Policy"]
        HOGP["HOGP Setup, Report Map Parser<br>& HID Key Decoder"]
        NVS["NVS Bond Ledger,<br>Name Cache & Env Sig"]
    end

    subgraph Stack["NimBLE C++ Stack (NimBLE-Arduino / esp-nimble-cpp)"]
        GAP["GAP<br>Scan & Connect"]
        SMP["SMP<br>Just Works / Passcode Bond"]
        GATT["GATT Client<br>Services & Notify"]
    end

    KB["BLE Keyboard (HOGP Peripheral)"]

    App -- "Non-blocking commands (atomic flags)" --> Host
    Host -- "State, Passcode & KeyEvent queue" --> App
    Host -- "GAP / SMP / GATT calls" --> Stack
    Stack <--> KB
```

### Responsibility split

| Layer | Protocol / mechanism | What it handles |
| --- | --- | --- |
| **Your application** | Single loop / task (Arduino `loop()` or one ESP-IDF task) | Polls `pollStateChange()`, `pollPasscode()`, and `pollEvent()`, drives LEDs/displays, and triggers `startPairing()` or `requestUnpair()` from your UI. |
| **`BleKbdHost`** | FreeRTOS task + Queue + NVS | Manages the 5-state lifecycle, scan duty cycles, connection-parameter validation and deferral during setup, RPA address matching, HOGP initialization order, Report Map Consumer report (array & bitmap) parsing, US/JIS/numpad decoding, and NVS keyboard bond ledger / name caching. |
| **`NimBLE-Arduino` / `esp-nimble-cpp`** | GAP, SMP, GATT | Performs radio scanning, link establishment, `Just Works` or 6-digit `Passkey Entry` (MITM) encryption and flash bond storage, GATT service discovery, and notification callbacks. |

### Source layout (`src/` vs `src/internal/`)

`src/BleKbdHost.h` is the single public header exposed to applications, using the Pimpl idiom (`struct Impl`) so NimBLE and FreeRTOS headers never leak into user code. 

Internally, `src/BleKbdHost.cpp` manages the NimBLE task, SMP callbacks, GATT setup, and the NVS bond ledger, while NimBLE-independent connection-parameter validation/deferral policy, HID Report Map parsing, keymap tables, and diagnostic label helpers live under `src/internal/`.



---

## End-to-end connection sequence

The sequence below shows how `BleKbdHost` coordinates NimBLE layers across **initial pairing**, **keystroke delivery**, and **fast low-power reconnection** without blocking your main loop.

```mermaid
sequenceDiagram
    participant App as App (main loop)
    participant Host as BleKbdHost (Worker)
    participant NimBLE as NimBLE (GAP/SMP/GATT)
    participant KB as BLE Keyboard

    Note over App,KB: 1. Pairing & HOGP setup (non-blocking)
    App->>Host: startPairing(30000)
    Host-->>App: returns immediately
    Host->>NimBLE: GAP Active Scan (80% duty)
    KB-->>NimBLE: Advertisement + Scan Response (UUID 0x1812)
    NimBLE-->>Host: HID device found → stop scan

    Host->>NimBLE: GAP Connect (defer pre-SMP & non-zero latency updates)
    NimBLE<<->>KB: BLE link established (Latency=0)
    Host->>NimBLE: GATT Verify HID Service (0x1812)
    Host->>NimBLE: SMP Encrypt & Bond (Just Works or Passcode)
    opt Keyboard requires Passkey Entry (MITM)
        NimBLE-->>Host: onPassKeyDisplay() → 6-digit code
        Host-->>App: pollPasscode(code)
        App->>KB: User types 6 digits + Enter
    end
    NimBLE<<->>KB: Keys exchanged & stored in flash

    Host->>NimBLE: GATT Read Report Map (0x2A4B) & set Report Mode (0x2A4E)
    Host->>NimBLE: GATT Subscribe Notify Reports (0x2A4D, bind 0x2908 IDs)
    Host->>NimBLE: Restore peripheral preferred ConnParams (power-saving latency)
    Host->>Host: Save device name in NVS → State::Connected

    Note over App,KB: 2. Active typing (scan stopped)
    KB-->>NimBLE: GATT Notification (7/8/11-byte key or Consumer report)
    NimBLE-->>Host: Decode US/JIS/numpad/media → push to FreeRTOS queue
    App->>Host: pollEvent(ev)
    Host-->>App: KeyEvent (non-blocking)

    Note over App,KB: 3. Sleep & fast low-power reconnection
    KB--xNimBLE: Keyboard sleeps / disconnects
    NimBLE-->>Host: onDisconnect → State::WaitingReconnect
    Host->>NimBLE: GAP Passive Scan (20% duty, no SCAN_REQ)
    KB-->>NimBLE: Wake advertisement (directed or RPA)
    NimBLE-->>Host: Bonded address matched → stop scan & reconnect
    Host->>Host: Resolve cached name from NVS (skip GAP 0x2A00 read)
```

---

## Key design decisions

### Why BLE HID hosts need more than a generic GATT client

Standard BLE client tutorials—such as reading a temperature sensor—rarely work with commercial keyboards because HOGP enforces stricter protocol rules across GAP, SMP, and GATT:

- **Verify HID before encrypting:** During `Connecting`, `BleKbdHost` checks for the HID service (`0x1812`) before calling `secureConnection()`. This avoids bonding with unrelated peripherals, and if report subscription fails during a new pairing, the temporary bond is rolled back automatically.
- **Encryption, bonding, and optional Passkey Entry:** Commercial keyboards withhold input notifications until SMP encryption completes. By default, `BleKbdHost` uses `Just Works` (`NoInputNoOutput`) so headless boards can pair without a screen. Calling `setPasscodePairing(true)` before `begin()` switches the host IO capability to `DisplayOnly` with MITM protection, generating a 6-digit passcode for keyboards that mandate Passkey Entry (such as Logitech models) while automatically falling back to `Just Works` for `NoInputNoOutput` keyboards.
- **Report Map parsing and multi-characteristic subscription:** Many keyboards expect the host to read the Report Map (`0x2A4B`) and switch to Report Mode (`0x2A4E = 0x01`, when present) just like desktop operating systems. `BleKbdHost` also parses `0x2A4B` alongside Report Reference descriptors (`0x2908`) to map both array (including multi-slot ZMK reports) and 1-bit bitmap Consumer Control reports automatically, and subscribes to every Notify-capable `0x2A4D` endpoint (falling back to Boot Keyboard Input `0x2A22` only if none exist).
- **Validating and deferring connection parameter requests during setup:** In `NimBLEClientCallbacks`, `onConnParamsUpdateRequest()` merely relays acceptance (`true`) or rejection (`false`) to the lower stack without a client-side completion callback confirming that the new parameters took effect (verifying active link values requires checking `getConnInfo()`). If a request is accepted while initial link setup or SMP encryption is still in flight, link-layer procedure collisions can delay authentication and leave the requested parameters unapplied; after encryption, accepting high peripheral slave latency (for example, skipping 20–44 connection events) can stall multi-characteristic GATT discovery for seconds. `BleKbdHost` validates incoming requests against BLE Core Specification bounds, defers all requests before encryption completes and non-zero latency requests during post-SMP GATT setup (while accepting post-SMP `Latency=0` updates immediately for fast discovery and resolving bonded names from NVS before querying `GAP 0x2A00`), and explicitly applies any deferred parameters via `updateConnParams()` right before entering `State::Connected`.
- **RPA address normalization on reconnect:** After bonding, keyboards using Resolvable Private Addresses can advertise with resolved address types (`PUBLIC_ID` / `RANDOM_ID`). Normalizing address types and matching against NimBLE's stored bond list prevents "pairs once, never reconnects" failures.
- **Fast local disconnect on ungraceful peripheral power loss:** If a keyboard loses power abruptly (such as battery removal or hard RF shutoff without `LL_TERMINATE_IND`), passive link loss waits for the negotiated Supervision Timeout (`0x208`). When the application actively calls `requestUnpair()` or `startPairing()`, however, `NimBLEClient::disconnect()` typically terminates locally after ~6 unacknowledged connection events (`0x216: Local Host Terminated`) rather than blocking for a multi-second Supervision Timeout—while `disconnectConnectedLink()` still bounds its wait up to the full Supervision Timeout as a safety ceiling until `onDisconnect()` fires.
- **Background FreeRTOS worker:** Connection setup, service discovery, passcode entry, and encryption can take seconds. Running them in a dedicated task (`BleKbTask`) keeps your main loop, display refreshes, and touch input responsive.

### Five-state lifecycle and scan strategy

`BleKbdHost` uses five explicit states so both UI feedback and radio power draw stay predictable. Passcode entry is handled as an event within `Connecting` rather than a separate state, keeping state transitions identical whether `Just Works` or `Passkey Entry` is negotiated:

| State | Scan mode | Interval / window (duty) | Purpose |
| --- | --- | --- | --- |
| `Idle` | Stopped | — | No saved bonds; zero scan power. |
| `WaitingReconnect` | Passive (`SCAN_REQ` off) | `150 ms` / `30 ms` (20%) | Minimizes power and heat in compact devices (such as M5StickC Plus) while catching bonded keyboards immediately on initial packets. |
| `PairingScan` | Active (`SCAN_REQ` on) | `100 ms` / `80 ms` (80%) | Time-limited window that requests Scan Responses to reliably inspect the HID Service UUID (`0x1812`). |
| `Connecting` | Stopped | — | Stops scanning, establishes the link with `Latency=0`, performs SMP encryption (including optional 6-digit passcode entry), and completes HOGP setup. |
| `Connected` | Stopped | — | Pure 1-to-1 HID link with peripheral power-saving parameters restored and zero background scan overhead. |

### Decoupling UI from BLE state

Embedded boards lack a built-in OS Bluetooth settings screen, and their available controls vary widely—from headless boards to touchscreens. Keeping UI logic outside `BleKbdHost` lets one core work across all of them:

- **Transition-driven status and passcode hooks (`pollStateChange()` / `pollPasscode()`):** Displays, LEDs, and serial prompts update only when the state changes or when a keyboard requests a 6-digit passcode, rather than polling strings on every loop iteration.
- **Provision once, run standalone:** Because bonds (including MITM-authenticated LTKs) and device names persist in flash/NVS, non-touch boards (such as `ScreenWithoutTouch`) can pair over USB Serial during initial setup, then reconnect automatically without re-entering passcodes or sacrificing physical buttons to a pairing menu.
- **Host-side keypad and key-release handling:** Standard HID keyboards transmit fixed usage codes for keypad keys regardless of lock state and omit ASCII information on key release. `BleKbdHost` maintains `NumLock` state on the host (enabled by default, toggled by `0x53` or `setNumLock()`) and clears `ev.ascii = 0` on opt-in key-up events (`setKeyReleaseEvents(true)`), so simple text loops checking `ev.ascii != 0` work out of the box without duplicate characters.

### Scoped NVS bond ledger and cross-framework compatibility

NimBLE stores all BLE security records in a single chip-wide NVS namespace (`nimble_bond`) as raw binary `ble_store_value_sec` structs. That design creates two subtle hazards for an embeddable library: calling `deleteAllBonds()` in shared-stack mode (`begin(hostName, false)`) would wipe unrelated application bonds, and flashing across Arduino and ESP-IDF without `erase-flash` can leave behind binary-incompatible bond blobs that cause reconnected keyboards to stay silent.

`BleKbdHost` addresses both in its own `"blekbdhost"` NVS namespace:

- **Managed keyboard ledger (shared-stack isolation):** Every paired keyboard is recorded under its 12-character hex MAC key (storing its cached name, or `""` for nameless devices, across both connection and resolved identity addresses). `hasSavedBond()`, `getPairedCount()`, `getPairedDevice()`, `WaitingReconnect` filtering, and `requestUnpair()` operate strictly on NimBLE bonds present in this ledger—leaving unrelated peripherals or central bonds untouched when sharing the BLE stack.
- **Environment fingerprint (`_env_sig`):** Because NimBLE persists `ble_store_value_sec` without schema versioning, `begin()` validates a compact signature string (`BkH1|<FW>|<IDF_VER>|<SEC_SIZE>`, e.g., `BkH1|IDF|v5.5.6|88`) before starting the worker task:

| Field | Example | Why it is included |
| --- | --- | --- |
| **Schema tag** | `BkH1` | Avoids wiping user bonds on normal application rebuilds or library patch updates; incremented manually only if `BleKbdHost`'s own NVS layout changes. |
| **Framework** | `ARD` / `IDF` | Distinguishes **NimBLE-Arduino** vs. **esp-nimble-cpp** wrapper lineages and build macros even when underlying IDF versions overlap. |
| **ESP-IDF version** | `v5.5.6` | Catches cross-generation struct or SMP changes even when byte size happens to match (for example, `sizeof(ble_store_value_sec)` is `88` on both IDF v4.4 and v5.5). |
| **Security struct size** | `88` | Catches `sdkconfig` / Kconfig changes that add or remove `ble_store_value_sec` fields within the exact same ESP-IDF version. |

When `_env_sig` mismatches (or is absent on first boot), `BleKbdHost` automatically purges stale bonds—clearing all NimBLE bonds when `initBleStack == true`, or only ledger-managed keyboard bonds when `initBleStack == false`—rewrites the new signature, and starts cleanly in `State::Idle`.
