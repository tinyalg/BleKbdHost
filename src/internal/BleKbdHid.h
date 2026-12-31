#pragma once

#include "../BleKbdHost.h"
#include <cstddef>
#include <stdint.h>

namespace blekbd {
namespace internal {

constexpr size_t kMaxConsumerArrayItems = 8;

struct ConsumerReportInfo {
    // 1-bit Bitmap Consumer Control layout
    int reportId = -1;
    size_t byteLen = 0;
    size_t usageCount = 0;
    uint16_t usages[32] = {0};

    // Array-encoded Consumer Control layout
    bool hasArrayConsumer = false;
    int arrayReportId = -1;
    size_t arrayByteLen = 0;
    uint8_t arrayBitOffset = 0;
    uint8_t arrayReportSize = 0;
    uint8_t arrayReportCount = 0;
};

// Parse HID Report Map (0x2A4B) to extract Consumer Control (0x000C) bitmap and array layouts
ConsumerReportInfo parseConsumerReportMap(const uint8_t* data, size_t len);

// Extract 16-bit Consumer Control usages from an Array-encoded input report payload
size_t extractConsumerArrayUsages(const ConsumerReportInfo& info,
                                  const uint8_t* data,
                                  size_t len,
                                  uint16_t outUsages[kMaxConsumerArrayItems]);

// Decode Consumer Control (Usage Page 0x0C) 16-bit Usage ID
BleKbdHost::KeyEvent decodeConsumer(uint16_t usage);
BleKbdHost::KeyEvent makeConsumerRelease(uint16_t usage);

// Decode Keyboard/Keypad (Usage Page 0x07) Usage ID according to active layout and NumLock
BleKbdHost::KeyEvent decodeKey(uint8_t modifier,
                               uint8_t keycode,
                               BleKbdHost::Layout curLayout,
                               bool isNumLock);
BleKbdHost::KeyEvent makeKeyRelease(uint8_t modifier,
                                    uint8_t keycode,
                                    BleKbdHost::Layout curLayout,
                                    bool isNumLock);

} // namespace internal
} // namespace blekbd
