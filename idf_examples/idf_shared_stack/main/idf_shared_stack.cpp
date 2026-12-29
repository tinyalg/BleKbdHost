#include <cstdio>
#include <strings.h>
#include <string>
#include <unistd.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs_flash.h"
#include <NimBLEDevice.h>
#include "BleKbdHost.h"
#include "app_gatt_server.h"

static constexpr const char* HOST_NAME = "ESP32-SharedHost";
static constexpr uint32_t APP_GATT_PASSKEY = 123456;

static BleKbdHost keyboard;
static AppGattServer appGatt;

static bool findManagedKeyboard(const NimBLEAddress& addr, BleKbdHost::PairedDevice& outDev) {
    std::string target = addr.toString();
    int count = keyboard.getPairedCount();
    for (int i = 0; i < count; i++) {
        BleKbdHost::PairedDevice dev{};
        if (keyboard.getPairedDevice(i, dev) &&
            strcasecmp(target.c_str(), dev.address) == 0) {
            outDev = dev;
            return true;
        }
    }
    return false;
}

static bool isManagedKeyboardBond(const NimBLEAddress& addr) {
    BleKbdHost::PairedDevice unused{};
    return findManagedKeyboard(addr, unused);
}

static void printBondSummary() {
    int managed = keyboard.getPairedCount();
    int total   = NimBLEDevice::getNumBonds();
    int appOnly = 0;

    printf("Bond summary (Keyboards=%d, Total NimBLE=%d):\n", managed, total);
    if (total == 0) {
        printf("  (none)\n");
        return;
    }

    for (int i = 0; i < total; i++) {
        NimBLEAddress addr = NimBLEDevice::getBondedAddress(i);
        BleKbdHost::PairedDevice kb{};
        if (findManagedKeyboard(addr, kb)) {
            const char* name = (kb.name[0] != '\0') ? kb.name : "(unknown)";
            printf("  %d: [Keyboard%s] %s [%s]\n",
                   i + 1, kb.connected ? " *" : "  ", name, kb.address);
        } else {
            appOnly++;
            printf("  %d: [App/Other ] [%s] (type=%u)\n",
                   i + 1, addr.toString().c_str(), (unsigned)addr.getType());
        }
    }

    if (appOnly > 0 && managed == 0) {
        printf("  -> App bond(s) preserved; BleKbdHost remains Idle until 'p' is pressed.\n");
    }
}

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

static void printState(BleKbdHost::State state) {
    switch (state) {
        case BleKbdHost::State::Idle:
            printf("[State] Idle (Send 'p' to pair keyboard, 's' for bond summary)\n");
            break;
        case BleKbdHost::State::WaitingReconnect:
            printf("[State] WaitingReconnect (Send 'p' to pair new, 'u' to unpair keyboards, 's' for summary)\n");
            break;
        case BleKbdHost::State::PairingScan:
            printf("[State] PairingScan (%lus)...\n",
                   (unsigned long)keyboard.getPairingRemainingSec());
            break;
        case BleKbdHost::State::Connecting:
            printf("[State] Connecting...\n");
            break;
        case BleKbdHost::State::Connected:
            printf("[State] Connected to: %s (Type text and press Enter to notify phone)\n",
                   keyboard.getDeviceName());
            break;
    }

    const char* errStr = errorToString(keyboard.getLastError());
    if (errStr != nullptr) {
        printf("  [LastError] %s\n", errStr);
    }
}

extern "C" void app_main(void) {
    setvbuf(stdin, nullptr, _IONBF, 0);
    setvbuf(stdout, nullptr, _IONBF, 0);

    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    vTaskDelay(pdMS_TO_TICKS(200));
    printf("\n=== BleKbdHost Shared NimBLE Stack Example ===\n");
    printf("1. Phone   : Connect to \"%s\" in nRF Connect / LightBlue, enable Notify, and Read once to bond (PIN: %06lu).\n",
           HOST_NAME, (unsigned long)APP_GATT_PASSKEY);
    printf("2. Keyboard: Send 'p' to pair a BLE keyboard, type a line, and press Enter to push via GATT Notify.\n");
    printf("Commands   : [p] Pair keyboard  [u] Unpair keyboards only  [a] Clear app/phone bonds  [s] Bond summary\n\n");

    // 1. Initialize NimBLE and security settings once at the application level
    bool usePasscode = true;
    keyboard.setPasscodePairing(usePasscode);

    NimBLEDevice::init(HOST_NAME);
    NimBLEDevice::setSecurityPasskey(APP_GATT_PASSKEY);
    NimBLEDevice::setSecurityAuth(true, usePasscode, true);
    NimBLEDevice::setSecurityIOCap(
        usePasscode ? BLE_HS_IO_DISPLAY_ONLY : BLE_HS_IO_NO_INPUT_OUTPUT);
    NimBLEDevice::setSecurityInitKey(BLE_SM_PAIR_KEY_DIST_ENC | BLE_SM_PAIR_KEY_DIST_ID);
    NimBLEDevice::setSecurityRespKey(BLE_SM_PAIR_KEY_DIST_ENC | BLE_SM_PAIR_KEY_DIST_ID);

    // 2. Start your application's own BLE service(s)
    appGatt.begin(HOST_NAME, APP_GATT_PASSKEY);

    // 3. Attach BleKbdHost to the already-initialized NimBLE stack (initBleStack = false)
    keyboard.begin(HOST_NAME, false);

    std::string lineBuf;

    while (true) {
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
                    printf("Unpairing BleKbdHost-managed keyboards only...\n");
                    keyboard.requestUnpair();
                } else {
                    printf("Unpair is only available while Connected or WaitingReconnect.\n");
                }
            } else if (ch == 'a' || ch == 'A') {
                int removed = appGatt.clearBondsExcept(isManagedKeyboardBond);
                printf("[GATT] Cleared %d app/phone bond(s) (keyboard bonds untouched)\n", removed);
                printBondSummary();
            } else if (ch == 's' || ch == 'S') {
                printBondSummary();
            }
        }

        if (appGatt.pollAuthComplete()) {
            printBondSummary();
        }

        BleKbdHost::State state;
        if (keyboard.pollStateChange(state)) {
            printState(state);
            if (state == BleKbdHost::State::Connected || state == BleKbdHost::State::Idle) {
                printBondSummary();
            }
        }

        uint32_t passcode = 0;
        if (keyboard.pollPasscode(passcode)) {
            printf("  [Keyboard Passcode] Type %06lu on your keyboard and press Enter\n",
                   (unsigned long)passcode);
        }

        BleKbdHost::KeyEvent ev;
        while (keyboard.pollEvent(ev)) {
            if (ev.ascii != 0) {
                if (ev.ascii == '\n') {
                    putchar('\n');
                    if (!lineBuf.empty()) {
                        if (appGatt.sendLine(lineBuf)) {
                            printf("  -> [GATT] Notified phone (%u bytes): \"%s\"\n",
                                   (unsigned)lineBuf.size(), lineBuf.c_str());
                        } else {
                            printf("  -> [GATT] Updated value: \"%s\" (no phone connected)\n",
                                   lineBuf.c_str());
                        }
                        lineBuf.clear();
                    }
                } else if (ev.ascii == '\b') {
                    if (!lineBuf.empty()) {
                        lineBuf.pop_back();
                        fputs("\b \b", stdout);
                    }
                } else if (lineBuf.size() < 120) {
                    lineBuf.push_back(ev.ascii);
                    putchar(ev.ascii);
                }
                fflush(stdout);
                fsync(fileno(stdout));
            }
        }

        vTaskDelay(pdMS_TO_TICKS(10));
    }
}
