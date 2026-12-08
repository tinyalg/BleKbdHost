# Shared NimBLE Stack Example (`idf_shared_stack`)

Demonstrates how to run `BleKbdHost` (**BLE Central / HOGP Host**) alongside an application's own **BLE GATT Server (Peripheral)** on a single shared NimBLE stack using `keyboard.begin(HOST_NAME, false)`.

Typed lines from a paired BLE keyboard are forwarded to a connected phone over GATT Notifications (`Enter` to send), while keyboard bonds and phone/application bonds remain isolated in NVS.

## Project structure

- **`main/main.cpp`:** Initializes `NimBLEDevice` and security parameters once, starts `AppGattServer`, attaches `BleKbdHost` with `initBleStack = false`, and bridges keyboard input to GATT notifications.
- **`main/app_gatt_server.h` / `.cpp`:** Self-contained BLE GATT peripheral service (intentionally independent of `BleKbdHost.h`) exposing a Nordic UART-compatible text characteristic with UTF-8 presentation descriptors (`0x2901` / `0x2904`).

## Build and flash

### From the ESP Component Registry

```bash
idf.py create-project-from-example "tinyalg/blekbdhost:idf_shared_stack"
cd idf_shared_stack
idf.py set-target esp32s3   # or esp32, esp32c3, esp32c6, esp32h2
idf.py flash monitor
```

### From a cloned repository

Clone into a lowercase `blekbdhost` directory so ESP-IDF resolves the local `override_path` component name:

```bash
git clone [https://github.com/tinyalg/BleKbdHost.git](https://github.com/tinyalg/BleKbdHost.git) blekbdhost
cd blekbdhost/idf_examples/idf_shared_stack
idf.py set-target esp32s3   # or esp32, esp32c3, esp32c6, esp32h2
idf.py flash monitor
```

> **Native USB Serial/JTAG boards (`ESP32-S3` / `C3` / `C6` / `H2`):** Uncomment `CONFIG_ESP_CONSOLE_USB_SERIAL_JTAG=y` in `sdkconfig.defaults` before running `set-target` so single-key commands in `idf.py monitor` reach `stdin`.

## Quick walkthrough

1. **Connect and bond a phone (GATT Peripheral role):**
   - Open **nRF Connect** or **LightBlue** on your phone and connect to **`ESP32-SharedHost`**.
   - Locate service `6E400001-B5A3-F393-E0A9-E50E24DCCA9E` and characteristic `6E400003-...` (*"Keyboard Line (Enter to send)"*).
   - Tap **Read** once to trigger bonding (enter GATT PIN **`123456`** when prompted by your phone), and enable **Notify**.
   - If you reset the ESP32 now without a paired keyboard, `BleKbdHost` ignores the phone bond and stays in `State::Idle`.

2. **Pair a BLE keyboard (HOGP Central role):**
   - Put your BLE keyboard into pairing mode and send **`p`** in `idf.py monitor`.
   - If `[Keyboard Passcode]` appears, type the 6 digits on the physical keyboard and press `Enter`.
   - Type a line on the keyboard and press **`Enter`**—the text appears in real time on your phone as a UTF-8 string.

3. **Verify bond isolation:**
   - Send **`s`** to inspect all NimBLE bonds tagged as `[Keyboard]` or `[App/Other]`.
   - Send **`u`** (`keyboard.requestUnpair()`) to remove only managed keyboard bonds while leaving your phone's bond intact.

## Console commands (`idf.py monitor`)

| Key | Action |
| :---: | --- |
| **`p`** | Start a 30-second keyboard pairing scan, or cancel an active scan / passcode wait. |
| **`u`** | Unpair **only** `BleKbdHost`-managed keyboards (`[App/Other]` bonds are preserved). |
| **`a`** | Clear **only** application / phone bonds (`[Keyboard]` bonds are preserved), useful when re-pairing a phone without `erase-flash`. |
| **`s`** | Print the current bond summary (`[Keyboard]` vs. `[App/Other]`). |
