#pragma once
#include <atomic>
#include <cstdint>

namespace blekbd {
namespace internal {

// Lock-free gate that validates BLE Core Spec connection parameter bounds and
// defers peripheral update requests while initial link setup, SMP, and GATT discovery run.
class ConnParamGate {
public:
    enum class Decision : uint8_t {
        Accepted,
        DeferredSmpPending,
        DeferredKeepZeroLatency,
        RejectedInvalid,
    };

    struct Params {
        uint16_t itvlMin;
        uint16_t itvlMax;
        uint16_t latency;
        uint16_t timeout;
    };

    // Validate BLE Core Spec connection parameter bounds (Vol 6, Part B, 4.5.1 / 4.5.2):
    // - Interval: 6..3200 (7.5 ms .. 4000 ms in 1.25 ms units), itvlMin <= itvlMax
    // - Peripheral latency: 0..499
    // - Supervision timeout: 10..3200 (100 ms .. 32000 ms in 10 ms units)
    // - Supervision_Timeout_ms > (1 + Latency) * Interval_Max_ms * 2
    //   => timeout * 10 > (1 + latency) * (itvlMax * 1.25) * 2
    //   => timeout * 4 > (1 + latency) * itvlMax
    static constexpr bool isValid(uint16_t itvlMin, uint16_t itvlMax,
                                  uint16_t latency, uint16_t timeout) {
        return (itvlMin >= 6) && (itvlMax <= 3200) && (itvlMin <= itvlMax) &&
               (latency <= 499) &&
               (timeout >= 10) && (timeout <= 3200) &&
               (static_cast<uint32_t>(timeout) * 4U >
                (1U + static_cast<uint32_t>(latency)) * static_cast<uint32_t>(itvlMax));
    }

    void beginSetup() {
        hasDeferred_.store(false, std::memory_order_release);
        smpCompleted_.store(false, std::memory_order_release);
        deferring_.store(true, std::memory_order_release);
    }

    void markSmpCompleted() {
        smpCompleted_.store(true, std::memory_order_release);
    }

    void reset() {
        deferring_.store(false, std::memory_order_release);
        hasDeferred_.store(false, std::memory_order_release);
        smpCompleted_.store(false, std::memory_order_release);
    }

    Decision evaluate(uint16_t itvlMin, uint16_t itvlMax,
                      uint16_t latency, uint16_t timeout) {
        if (!isValid(itvlMin, itvlMax, latency, timeout)) {
            return Decision::RejectedInvalid;
        }

        const bool deferring = deferring_.load(std::memory_order_acquire);
        const bool smpDone   = smpCompleted_.load(std::memory_order_acquire);
        if (deferring && (!smpDone || latency > 0)) {
            itvlMin_.store(itvlMin, std::memory_order_relaxed);
            itvlMax_.store(itvlMax, std::memory_order_relaxed);
            latency_.store(latency, std::memory_order_relaxed);
            timeout_.store(timeout, std::memory_order_relaxed);
            hasDeferred_.store(true, std::memory_order_release);
            return !smpDone ? Decision::DeferredSmpPending
                            : Decision::DeferredKeepZeroLatency;
        }

        hasDeferred_.store(false, std::memory_order_release);
        return Decision::Accepted;
    }

    bool finishSetupAndTake(Params& out) {
        deferring_.store(false, std::memory_order_release);
        if (!hasDeferred_.exchange(false, std::memory_order_acq_rel)) {
            return false;
        }
        out.itvlMin = itvlMin_.load(std::memory_order_relaxed);
        out.itvlMax = itvlMax_.load(std::memory_order_relaxed);
        out.latency = latency_.load(std::memory_order_relaxed);
        out.timeout = timeout_.load(std::memory_order_relaxed);
        return true;
    }

private:
    std::atomic<bool> deferring_{false};
    std::atomic<bool> hasDeferred_{false};
    std::atomic<bool> smpCompleted_{false};
    std::atomic<uint16_t> itvlMin_{0};
    std::atomic<uint16_t> itvlMax_{0};
    std::atomic<uint16_t> latency_{0};
    std::atomic<uint16_t> timeout_{0};
};

} // namespace internal
} // namespace blekbd
