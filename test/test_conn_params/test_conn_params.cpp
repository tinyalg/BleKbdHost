// Unit tests for blekbd::internal::ConnParamGate (BleKbdConnParams.h).
// Run with: pio test -e native
//
// Scope & Guidelines:
// - Verifies BLE Core Spec parameter bounds/correlation inequality (`isValid`) and
//   the lock-free deferral state transitions across SMP and HID setup.
// - Keep tests focused on boundary conditions, state-transition invariants, and
//   parameter sequences observed in real keyboards (see `test/fixtures/*.log`).
// - Thread scheduling, NimBLE stack behavior, and controller-level parameter application
//   are outside the scope of native tests and must be verified on ESP32 hardware.

#include <unity.h>
#include "internal/BleKbdConnParams.h"

using blekbd::internal::ConnParamGate;
using Decision = ConnParamGate::Decision;

#define ASSERT_DECISION(expected, actual) \
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(expected), static_cast<uint8_t>(actual))

void setUp() {}
void tearDown() {}

void test_spec_bounds() {
    static_assert(ConnParamGate::isValid(6, 6, 0, 10), "Minimum valid BLE params");
    static_assert(!ConnParamGate::isValid(5, 6, 0, 10), "itvlMin < 6 must fail");

    // Interval bounds: 6..3200, itvlMin <= itvlMax
    TEST_ASSERT_TRUE(ConnParamGate::isValid(6, 3200, 0, 801));
    TEST_ASSERT_FALSE(ConnParamGate::isValid(5, 10, 0, 100));
    TEST_ASSERT_FALSE(ConnParamGate::isValid(6, 3201, 0, 1000));
    TEST_ASSERT_FALSE(ConnParamGate::isValid(20, 19, 0, 100));

    // Latency bounds: 0..499
    TEST_ASSERT_TRUE(ConnParamGate::isValid(6, 6, 499, 751));
    TEST_ASSERT_FALSE(ConnParamGate::isValid(6, 6, 500, 800));

    // Supervision timeout bounds: 10..3200
    TEST_ASSERT_TRUE(ConnParamGate::isValid(6, 6, 0, 10));
    TEST_ASSERT_FALSE(ConnParamGate::isValid(6, 6, 0, 9));
    TEST_ASSERT_FALSE(ConnParamGate::isValid(6, 6, 0, 3201));

    // Correlation formula exact boundary: timeout * 4 > (1 + latency) * itvlMax
    TEST_ASSERT_FALSE(ConnParamGate::isValid(16, 20, 19, 100)); // 400 == 400
    TEST_ASSERT_TRUE(ConnParamGate::isValid(16, 20, 19, 101));  // 404 > 400

    // Large product safety (no uint16 overflow)
    TEST_ASSERT_FALSE(ConnParamGate::isValid(6, 3200, 499, 3200));

    // Verified commercial keyboard parameter sets
    TEST_ASSERT_TRUE(ConnParamGate::isValid(10, 20, 44, 330)); // ELECOM Key Paletto
    TEST_ASSERT_TRUE(ConnParamGate::isValid(16, 20, 20, 210)); // Logi K250
    TEST_ASSERT_TRUE(ConnParamGate::isValid(12, 12, 23, 200)); // BUFFALO #1
    TEST_ASSERT_TRUE(ConnParamGate::isValid(12, 15, 23, 200)); // BUFFALO #2
    TEST_ASSERT_TRUE(ConnParamGate::isValid(8, 8, 0, 300));    // THREEPPY BT board
}

void test_default_and_connected_state() {
    ConnParamGate gate;
    ConnParamGate::Params out{};

    ASSERT_DECISION(Decision::Accepted, gate.evaluate(16, 20, 20, 210));
    TEST_ASSERT_FALSE(gate.finishSetupAndTake(out));
    ASSERT_DECISION(Decision::RejectedInvalid, gate.evaluate(20, 10, 0, 100));
}

void test_pre_smp_zero_latency_deferred() {
    ConnParamGate gate;
    gate.beginSetup();

    ASSERT_DECISION(Decision::DeferredSmpPending, gate.evaluate(8, 8, 0, 300));
    gate.markSmpCompleted();

    ConnParamGate::Params out{};
    TEST_ASSERT_TRUE(gate.finishSetupAndTake(out));
    TEST_ASSERT_EQUAL_UINT16(8, out.itvlMin);
    TEST_ASSERT_EQUAL_UINT16(8, out.itvlMax);
    TEST_ASSERT_EQUAL_UINT16(0, out.latency);
    TEST_ASSERT_EQUAL_UINT16(300, out.timeout);

    TEST_ASSERT_FALSE(gate.finishSetupAndTake(out));
    ASSERT_DECISION(Decision::Accepted, gate.evaluate(16, 20, 20, 210));
}

void test_multi_request_overwrite_across_smp() {
    ConnParamGate gate;
    gate.beginSetup();

    ASSERT_DECISION(Decision::DeferredSmpPending, gate.evaluate(12, 12, 23, 200));
    gate.markSmpCompleted();
    ASSERT_DECISION(Decision::DeferredKeepZeroLatency, gate.evaluate(12, 15, 23, 200));

    // Invalid request must not overwrite or clear the valid deferred record
    ASSERT_DECISION(Decision::RejectedInvalid, gate.evaluate(0, 0, 0, 0));

    ConnParamGate::Params out{};
    TEST_ASSERT_TRUE(gate.finishSetupAndTake(out));
    TEST_ASSERT_EQUAL_UINT16(12, out.itvlMin);
    TEST_ASSERT_EQUAL_UINT16(15, out.itvlMax);
    TEST_ASSERT_EQUAL_UINT16(23, out.latency);
    TEST_ASSERT_EQUAL_UINT16(200, out.timeout);
}

void test_post_smp_zero_latency_accepted_clears_stale_deferred() {
    ConnParamGate gate;
    gate.beginSetup();

    ASSERT_DECISION(Decision::DeferredSmpPending, gate.evaluate(16, 20, 20, 210));
    gate.markSmpCompleted();
    ASSERT_DECISION(Decision::Accepted, gate.evaluate(8, 8, 0, 300));

    ConnParamGate::Params out{};
    TEST_ASSERT_FALSE(gate.finishSetupAndTake(out));
}

void test_reset_on_disconnect_or_error() {
    ConnParamGate gate;
    gate.beginSetup();
    ASSERT_DECISION(Decision::DeferredSmpPending, gate.evaluate(10, 20, 44, 330));

    gate.reset();

    ConnParamGate::Params out{};
    TEST_ASSERT_FALSE(gate.finishSetupAndTake(out));
    ASSERT_DECISION(Decision::Accepted, gate.evaluate(10, 20, 44, 330));
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_spec_bounds);
    RUN_TEST(test_default_and_connected_state);
    RUN_TEST(test_pre_smp_zero_latency_deferred);
    RUN_TEST(test_multi_request_overwrite_across_smp);
    RUN_TEST(test_post_smp_zero_latency_accepted_clears_stale_deferred);
    RUN_TEST(test_reset_on_disconnect_or_error);
    return UNITY_END();
}
