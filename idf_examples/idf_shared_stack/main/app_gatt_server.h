#pragma once

#include <atomic>
#include <cstdint>
#include <string>
#include <NimBLEDevice.h>

// Represents an application's own BLE peripheral feature sharing the NimBLE stack.
// Intentionally independent of BleKbdHost.h.
class AppGattServer {
public:
    using KeepBondPredicate = bool (*)(const NimBLEAddress& addr);

    void begin(const char* deviceName, uint32_t passkey);
    bool pollAuthComplete();
    bool sendLine(const std::string& line);
    int clearBondsExcept(KeepBondPredicate shouldKeep);

private:
    NimBLEServer* server_ = nullptr;
    NimBLECharacteristic* textChar_ = nullptr;
    std::atomic<bool> authCompleted_{false};
};
