#include "app_gatt_server.h"
#include <cstdio>
#include <vector>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

namespace {
    // Nordic UART-compatible UUIDs recognized by nRF Connect / LightBlue
    constexpr const char* SERVICE_UUID = "6E400001-B5A3-F393-E0A9-E50E24DCCA9E";
    constexpr const char* TEXT_UUID    = "6E400003-B5A3-F393-E0A9-E50E24DCCA9E";

    class ServerCallbacks : public NimBLEServerCallbacks {
    public:
        ServerCallbacks(uint32_t* passkeyPtr, std::atomic<bool>* authFlag)
            : passkeyPtr_(passkeyPtr), authFlag_(authFlag) {}

        void onConnect(NimBLEServer* server, NimBLEConnInfo& connInfo) override {
            (void)server;
            printf("\n[GATT] Phone/peer connected: [%s]\n"
                   "       Read characteristic %s to bond (PIN: %06lu)\n",
                   connInfo.getAddress().toString().c_str(),
                   TEXT_UUID,
                   (unsigned long)(*passkeyPtr_));
        }

        void onDisconnect(NimBLEServer* server, NimBLEConnInfo& connInfo, int reason) override {
            (void)server;
            printf("\n[GATT] Phone/peer disconnected: [%s] (reason=0x%03X), restarting advertising\n",
                   connInfo.getAddress().toString().c_str(),
                   (unsigned)(reason & 0xFFF));
            NimBLEDevice::startAdvertising();
        }

        void onAuthenticationComplete(NimBLEConnInfo& connInfo) override {
            printf("\n[GATT] Phone/peer auth complete: [%s] encrypted=%d bonded=%d\n",
                   connInfo.getIdAddress().toString().c_str(),
                   connInfo.isEncrypted() ? 1 : 0,
                   connInfo.isBonded() ? 1 : 0);
            authFlag_->store(true, std::memory_order_release);
        }

    private:
        uint32_t* passkeyPtr_;
        std::atomic<bool>* authFlag_;
    };

    uint32_t g_passkey = 123456;
} // namespace

void AppGattServer::begin(const char* deviceName, uint32_t passkey) {
    g_passkey = passkey;
    static ServerCallbacks callbacks(&g_passkey, &authCompleted_);

    server_ = NimBLEDevice::createServer();
    server_->setCallbacks(&callbacks);

    NimBLEService* pService = server_->createService(SERVICE_UUID);

    // READ_ENC prompts bonding when a phone reads this characteristic
    textChar_ = pService->createCharacteristic(
        TEXT_UUID,
        NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::READ_ENC | NIMBLE_PROPERTY::NOTIFY);
    textChar_->setValue(std::string("(ready)"));

    // 0x2901: Human-readable label shown in BLE scanner apps
    NimBLEDescriptor* pUserDesc = textChar_->createDescriptor(
        NimBLEUUID((uint16_t)0x2901),
        NIMBLE_PROPERTY::READ);
    if (pUserDesc) {
        pUserDesc->setValue(std::string("Keyboard Line (Enter to send)"));
    }

    // 0x2904: Presentation Format = UTF-8 string (0x19) so scanner apps render text automatically
    NimBLEDescriptor* pFmtDesc = textChar_->createDescriptor(
        NimBLEUUID((uint16_t)0x2904),
        NIMBLE_PROPERTY::READ);
    if (pFmtDesc) {
        const uint8_t utf8Fmt[7] = {0x19, 0x00, 0x00, 0x27, 0x01, 0x00, 0x00};
        pFmtDesc->setValue(utf8Fmt, sizeof(utf8Fmt));
    }

    server_->start();

    // Split 128-bit UUID (primary adv) and device name (scan response) to stay within 31-byte BLE PDU limit
    NimBLEAdvertisementData advData;
    advData.setFlags(BLE_HS_ADV_F_DISC_GEN | BLE_HS_ADV_F_BREDR_UNSUP);
    advData.addServiceUUID(SERVICE_UUID);

    NimBLEAdvertisementData scanRespData;
    scanRespData.setName(deviceName);

    NimBLEAdvertising* pAdv = NimBLEDevice::getAdvertising();
    pAdv->setAdvertisementData(advData);
    pAdv->setScanResponseData(scanRespData);
    pAdv->start();

    printf("[GATT] Advertising \"%s\" (GATT passkey: %06lu)\n",
           deviceName, (unsigned long)passkey);
}

bool AppGattServer::pollAuthComplete() {
    return authCompleted_.exchange(false, std::memory_order_acq_rel);
}

bool AppGattServer::sendLine(const std::string& line) {
    if (!textChar_) return false;
    textChar_->setValue(line);
    if (server_ && server_->getConnectedCount() > 0) {
        textChar_->notify();
        return true;
    }
    return false;
}

int AppGattServer::clearBondsExcept(KeepBondPredicate shouldKeep) {
    if (server_) {
        for (uint16_t connHandle : server_->getPeerDevices()) {
            server_->disconnect(connHandle);
        }
        for (int i = 0; i < 20 && server_->getConnectedCount() > 0; i++) {
            vTaskDelay(pdMS_TO_TICKS(10));
        }
    }

    std::vector<NimBLEAddress> targets;
    int total = NimBLEDevice::getNumBonds();
    for (int i = 0; i < total; i++) {
        NimBLEAddress addr = NimBLEDevice::getBondedAddress(i);
        if (!shouldKeep || !shouldKeep(addr)) {
            targets.push_back(addr);
        }
    }

    // Stop advertising restarted by onDisconnect before modifying controller IRK resolving list
    NimBLEDevice::stopAdvertising();

    int deleted = 0;
    for (const auto& addr : targets) {
        bool ok = NimBLEDevice::deleteBond(addr);
        if (!ok) {
            NimBLEAddress baseAddr(addr.toString(), addr.getType() & 0x01);
            ok = NimBLEDevice::deleteBond(baseAddr);
        }
        if (ok) deleted++;
    }

    NimBLEDevice::startAdvertising();
    return deleted;
}
