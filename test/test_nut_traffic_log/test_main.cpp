#include <unity.h>
#include <string.h>
#include "NutTrafficLog.h"

void setUp(void) {}
void tearDown(void) {}

static NutTrafficLog::Exchange newest(const NutTrafficLog& log) {
    NutTrafficLog::Exchange e = {};
    TEST_ASSERT_TRUE(log.exchange(0, e));
    return e;
}

void test_empty_log(void) {
    NutTrafficLog log;
    NutTrafficLog::Exchange e;
    TEST_ASSERT_EQUAL_UINT32(0, log.sequence());
    TEST_ASSERT_FALSE(log.exchange(0, e));
}

// The request leaves out the UPS name; a VAR reply keeps the value only
void test_get_var_keeps_the_value(void) {
    NutTrafficLog log;
    log.record("192.168.1.20", "GET VAR ups ups.status", "ups", "VAR ups ups.status \"OL CHRG\"", 1);
    const NutTrafficLog::Exchange e = newest(log);
    TEST_ASSERT_EQUAL_UINT8(20, e.peer);
    TEST_ASSERT_EQUAL_STRING("GET VAR ups.status", e.request);
    TEST_ASSERT_EQUAL_STRING("OL CHRG", e.reply);
    TEST_ASSERT_EQUAL_UINT32(1, log.sequence());
}

// A list reply is summarised by its number of items, BEGIN and END left out
void test_list_counts_items(void) {
    NutTrafficLog log;
    log.record("10.0.0.45", "LIST VAR ups", "ups", "BEGIN LIST VAR ups", 112);
    const NutTrafficLog::Exchange e = newest(log);
    TEST_ASSERT_EQUAL_STRING("LIST VAR", e.request);
    TEST_ASSERT_EQUAL_STRING("110 items", e.reply);
}

// The password never reaches the screen; other replies are shown as they are
void test_password_is_masked(void) {
    NutTrafficLog log;
    log.record("10.0.0.31", "PASSWORD hunter2", "ups", "OK", 1);
    NutTrafficLog::Exchange e = newest(log);
    TEST_ASSERT_EQUAL_STRING("PASSWORD ***", e.request);
    TEST_ASSERT_EQUAL_STRING("OK", e.reply);
    log.record("10.0.0.31", "  password   \"a b\"", "ups", "OK", 1);
    e = newest(log);
    TEST_ASSERT_EQUAL_STRING("PASSWORD ***", e.request);
}

void test_keeps_the_last_three_exchanges_newest_first(void) {
    NutTrafficLog log;
    log.record("10.0.0.1", "VER", "ups", "Network UPS Tools esp32-nut 1.22.0", 1);
    log.record("10.0.0.2", "NETVER", "ups", "1.3", 1);
    log.record("10.0.0.3", "HELP", "ups", "Commands: HELP VER", 1);
    log.record("10.0.0.4", "LOGOUT", "ups", "OK Goodbye", 1);
    NutTrafficLog::Exchange e = {};
    TEST_ASSERT_TRUE(log.exchange(0, e));
    TEST_ASSERT_EQUAL_UINT8(4, e.peer);
    TEST_ASSERT_TRUE(log.exchange(2, e));
    TEST_ASSERT_EQUAL_UINT8(2, e.peer);
    TEST_ASSERT_EQUAL_STRING("1.3", e.reply);
    TEST_ASSERT_FALSE(log.exchange(3, e));
    TEST_ASSERT_EQUAL_UINT32(4, log.sequence());
}

// Long texts are cut to the buffers, a peer without dots is 0
void test_long_texts_are_cut(void) {
    NutTrafficLog log;
    log.record("::1", "GET VAR ups battery.charge.restart.very.long.name.here", "ups",
               "ERR VAR-NOT-SUPPORTED AND SOME MORE WORDS", 1);
    const NutTrafficLog::Exchange e = newest(log);
    TEST_ASSERT_EQUAL_UINT8(0, e.peer);
    TEST_ASSERT_EQUAL_UINT32(NutTrafficLog::TEXT_MAX - 1, strlen(e.request));
    TEST_ASSERT_EQUAL_UINT32(NutTrafficLog::TEXT_MAX - 1, strlen(e.reply));
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_empty_log);
    RUN_TEST(test_get_var_keeps_the_value);
    RUN_TEST(test_list_counts_items);
    RUN_TEST(test_password_is_masked);
    RUN_TEST(test_keeps_the_last_three_exchanges_newest_first);
    RUN_TEST(test_long_texts_are_cut);
    return UNITY_END();
}
