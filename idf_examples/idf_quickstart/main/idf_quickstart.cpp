#include <cstdio>
#include <unistd.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs_flash.h"
#include "BleKbdHost.h"

static BleKbdHost keyboard;

static const char* errorToString(BleKbdHost::Error err) {
    switch (err) {
        case BleKbdHost::Error::PairingTimeout:  return "PairingTimeout";
        case BleKbdHost::Error::ConnectFailed:   return "ConnectFailed";
        case BleKbdHost::Error::AuthFailed:      return "AuthFailed";
        case BleKbdHost::Error::NoHidService:    return "NoHidService";
        case BleKbdHost::Error::SubscribeFailed: return "SubscribeFailed";
        default:                                 return nullptr;
    }
}

static void printPairedDevices() {
    int count = keyboard.getPairedCount();
    printf("Saved keyboards (%d):\n", count);
    if (count == 0) {
        printf("  (none)\n");
        return;
    }
    for (int i = 0; i < count; i++) {
        BleKbdHost::PairedDevice dev;
        if (keyboard.getPairedDevice(i, dev)) {
            const char* name = (dev.name[0] != '\0') ? dev.name : "(unknown)";
            printf("  %s %d: %s [%s]\n",
                   dev.connected ? "*" : "-",
                   i + 1,
                   name,
                   dev.address);
        }
    }
}

static void printState(BleKbdHost::State state) {
    switch (state) {
        case BleKbdHost::State::Idle:
            printf("[State] Idle (Send 'p' to pair)\n");
            break;
        case BleKbdHost::State::WaitingReconnect:
            printf("[State] WaitingReconnect (Send 'p' to pair new, 'u' to unpair)\n");
            break;
        case BleKbdHost::State::PairingScan:
            printf("[State] PairingScan (%lus)...\n",
                   (unsigned long)keyboard.getPairingRemainingSec());
            break;
        case BleKbdHost::State::Connecting:
            printf("[State] Connecting...\n");
            break;
        case BleKbdHost::State::Connected:
            printf("[State] Connected to: %s\n", keyboard.getDeviceName());
            break;
    }

    const char* errStr = errorToString(keyboard.getLastError());
    if (errStr != nullptr) {
        printf("  [LastError] %s\n", errStr);
    }
}

extern "C" void app_main(void) {
    // Disable stdio buffering for non-blocking command input and immediate character output
    setvbuf(stdin, nullptr, _IONBF, 0);
    setvbuf(stdout, nullptr, _IONBF, 0);

    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    vTaskDelay(pdMS_TO_TICKS(200));
    printf("\n=== BleKbdHost QuickStart ===\n");

    // Optional: Use Japanese (JIS) layout instead of default US layout
    // keyboard.setLayout(BleKbdHost::Layout::JIS);

    // Enable 6-digit passcode prompt on console (required by Logitech, etc.)
    // Remove or set to false on headless boards without console/display output.
    keyboard.setPasscodePairing(true);

    keyboard.begin("ESP32-BleHost");
    printPairedDevices();

    // If no keyboard has been paired yet, open a 30-second pairing window
    if (!keyboard.hasSavedBond()) {
        printf("Starting 30-second pairing scan...\n");
        keyboard.startPairing(30000);
    }

    while (true) {
        // Console commands: 'p' to start pairing, 'u' to unpair saved bonds
        char ch = 0;
        while (read(STDIN_FILENO, &ch, 1) == 1) {
            if (ch == 'p' || ch == 'P') {
                BleKbdHost::State cur = keyboard.getState();
                if (cur == BleKbdHost::State::PairingScan || cur == BleKbdHost::State::Connecting) {
                    printf("Pairing already in progress; wait for timeout.\n");
                } else {
                    printf("Starting 30-second pairing scan...\n");
                    keyboard.startPairing(30000);
                }
            } else if (ch == 'u' || ch == 'U') {
                BleKbdHost::State cur = keyboard.getState();
                if (cur == BleKbdHost::State::WaitingReconnect || cur == BleKbdHost::State::Connected) {
                    printf("Unpairing all saved keyboards...\n");
                    keyboard.requestUnpair();
                } else {
                    printf("Unpair is only available while Connected or WaitingReconnect.\n");
                }
            }
        }

        BleKbdHost::State state;
        if (keyboard.pollStateChange(state)) {
            printState(state);
            if (state == BleKbdHost::State::Connected || state == BleKbdHost::State::Idle) {
                printPairedDevices();
            }
        }

        // Prompt 6-digit passcode when requested during pairing
        uint32_t passcode = 0;
        if (keyboard.pollPasscode(passcode)) {
            printf("  [Passcode] Type %06lu on your keyboard and press Enter\n",
                   (unsigned long)passcode);
        }

        BleKbdHost::KeyEvent ev;
        while (keyboard.pollEvent(ev)) {
            if (ev.ascii != 0) {
                putchar(ev.ascii);
                fflush(stdout);
                fsync(fileno(stdout));
            }
        }

        vTaskDelay(pdMS_TO_TICKS(10));
    }
}
