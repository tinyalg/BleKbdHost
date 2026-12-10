# QuickStart Example (`idf_quickstart`)

Minimal ESP-IDF console example for **BleKbdHost** demonstrating BLE HID keyboard pairing (including 6-digit passcode prompts), automatic NVS reconnection, and live ASCII typing.

## Quick build & flash

```bash
idf.py create-project-from-example "tinyalg/blekbdhost:idf_quickstart"
cd idf_quickstart
idf.py set-target esp32   # or esp32s3, esp32c3, esp32c6, esp32h2
idf.py flash monitor
```

Console commands (`115200` bps): send **`p`** to start/cancel pairing, or **`u`** to unpair saved keyboards.

## Documentation

For full setup details (including native USB Serial/JTAG console input) and troubleshooting, visit **[Using with ESP-IDF](https://blekbdhost.tinyalg.com/getting-started/#using-with-esp-idf)** on the documentation site.