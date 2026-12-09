#include <unity.h>
#include <string.h>
#include <map>
#include <string>
#include "display/display_sampler.h"
#include "RetryCount.h"

// NUT variables to the values of the status display (docs/fork/oled-display.md)

static std::map<std::string, std::string> vars;

static const char* lookup(void*, const char* key) {
    auto it = vars.find(key);
    return it == vars.end() ? nullptr : it->second.c_str();
}

void setUp(void) {
    vars.clear();
}
void tearDown(void) {}

static DisplayUps sample() {
    DisplayUps u = {};
    fillDisplayUps(u, lookup, nullptr);
    return u;
}

void test_eaton_ellipse_values(void) {
    vars = { { "battery.charge", "100" }, { "battery.runtime", "1312" }, { "ups.realpower", "99" },
             { "ups.load", "19" }, { "output.voltage", "230.0" }, { "ups.beeper.status", "enabled" },
             { "ups.model", "Ellipse ECO" }, { "ups.mfr", "EATON" }, { "ups.realpower.nominal", "390" } };
    const DisplayUps u = sample();
    TEST_ASSERT_EQUAL_INT16(390, u.realpower_nominal_w);
    TEST_ASSERT_EQUAL_INT16(100, u.charge);
    TEST_ASSERT_EQUAL_INT32(1312, u.runtime_s);
    TEST_ASSERT_EQUAL_INT16(99, u.realpower_w);
    TEST_ASSERT_EQUAL_INT16(19, u.load_pct);
    TEST_ASSERT_EQUAL_INT16(230, u.output_v);
    TEST_ASSERT_TRUE(u.beeper == DisplayBeeper::ON);
    TEST_ASSERT_EQUAL_STRING("Ellipse ECO", u.model);
    TEST_ASSERT_EQUAL_STRING("EATON", u.mfr);
}

void test_missing_values_are_unknown(void) {
    const DisplayUps u = sample();
    TEST_ASSERT_EQUAL_INT16(DISPLAY_UNKNOWN, u.charge);
    TEST_ASSERT_EQUAL_INT32(DISPLAY_UNKNOWN, u.runtime_s);
    TEST_ASSERT_EQUAL_INT16(DISPLAY_UNKNOWN, u.realpower_w);
    TEST_ASSERT_EQUAL_INT16(DISPLAY_UNKNOWN, u.realpower_nominal_w);
    TEST_ASSERT_EQUAL_INT16(DISPLAY_UNKNOWN, u.load_pct);
    TEST_ASSERT_EQUAL_INT16(DISPLAY_UNKNOWN, u.output_v);
    TEST_ASSERT_TRUE(u.beeper == DisplayBeeper::UNKNOWN);
    TEST_ASSERT_EQUAL_STRING("", u.model);
}

void test_non_numeric_value_is_unknown(void) {
    vars = { { "battery.charge", "n/a" }, { "ups.load", "" } };
    const DisplayUps u = sample();
    TEST_ASSERT_EQUAL_INT16(DISPLAY_UNKNOWN, u.charge);
    TEST_ASSERT_EQUAL_INT16(DISPLAY_UNKNOWN, u.load_pct);
}

void test_decimals_are_rounded(void) {
    vars = { { "output.voltage", "229.6" }, { "battery.charge", "87.4" }, { "battery.runtime", "905.5" } };
    const DisplayUps u = sample();
    TEST_ASSERT_EQUAL_INT16(230, u.output_v);
    TEST_ASSERT_EQUAL_INT16(87, u.charge);
    TEST_ASSERT_EQUAL_INT32(906, u.runtime_s);
}

void test_muted_and_disabled_beeper(void) {
    vars = { { "ups.beeper.status", "muted" } };
    TEST_ASSERT_TRUE(sample().beeper == DisplayBeeper::OFF);
    vars = { { "ups.beeper.status", "disabled" } };
    TEST_ASSERT_TRUE(sample().beeper == DisplayBeeper::OFF);
    vars = { { "ups.beeper.status", "something" } };
    TEST_ASSERT_TRUE(sample().beeper == DisplayBeeper::UNKNOWN);
}

void test_long_text_is_truncated(void) {
    vars = { { "ups.model", "A very long UPS model name that does not fit anywhere" } };
    const DisplayUps u = sample();
    TEST_ASSERT_EQUAL_UINT(DISPLAY_TEXT_MAX - 1, strlen(u.model));
}

void test_copy_text_bounds(void) {
    char out[6];
    copyDisplayText(out, sizeof(out), "abcdefgh");
    TEST_ASSERT_EQUAL_STRING("abcde", out);
    copyDisplayText(out, sizeof(out), nullptr);
    TEST_ASSERT_EQUAL_STRING("", out);
}

// retry #N of the UPS-lost screen: recovery actions since the link was lost
void test_retry_count_zero_while_the_link_is_up(void) {
    RetryCount r;
    TEST_ASSERT_EQUAL_UINT16(0, r.update(true, 0));
    TEST_ASSERT_EQUAL_UINT16(0, r.update(true, 7));
}

void test_retry_count_counts_from_the_loss(void) {
    RetryCount r;
    r.update(true, 5);
    TEST_ASSERT_EQUAL_UINT16(0, r.update(false, 5));
    TEST_ASSERT_EQUAL_UINT16(1, r.update(false, 6));
    TEST_ASSERT_EQUAL_UINT16(3, r.update(false, 8));
    TEST_ASSERT_EQUAL_UINT16(0, r.update(true, 8));
    TEST_ASSERT_EQUAL_UINT16(0, r.update(false, 8));
    TEST_ASSERT_EQUAL_UINT16(1, r.update(false, 9));
}

void test_retry_count_counts_from_boot_when_never_up(void) {
    RetryCount r;
    TEST_ASSERT_EQUAL_UINT16(2, r.update(false, 2));
}

void test_retry_count_saturates(void) {
    RetryCount r;
    TEST_ASSERT_EQUAL_UINT16(65535, r.update(false, 100000));
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_eaton_ellipse_values);
    RUN_TEST(test_missing_values_are_unknown);
    RUN_TEST(test_non_numeric_value_is_unknown);
    RUN_TEST(test_decimals_are_rounded);
    RUN_TEST(test_muted_and_disabled_beeper);
    RUN_TEST(test_long_text_is_truncated);
    RUN_TEST(test_copy_text_bounds);
    RUN_TEST(test_retry_count_zero_while_the_link_is_up);
    RUN_TEST(test_retry_count_counts_from_the_loss);
    RUN_TEST(test_retry_count_counts_from_boot_when_never_up);
    RUN_TEST(test_retry_count_saturates);
    return UNITY_END();
}
