#include <unity.h>
#include <string.h>
#include "board/board.h"
#include "board/display_settings.h"

// Settings of the optional SSD1306 display (docs/fork/oled-display.md, "Web UI settings")

void setUp(void) {}
void tearDown(void) {}

static DisplaySettings valid() {
    DisplaySettings s = displayDefaultsFor(board());
    s.enabled = true;
    return s;
}

static void assertRefused(const DisplaySettings& s, const char* message) {
    DisplayCheck c = {};
    TEST_ASSERT_FALSE(checkDisplaySettings(board(), s, c));
    TEST_ASSERT_FALSE(c.ok);
    TEST_ASSERT_EQUAL_STRING(message, c.message);
}

void test_profile_offers_display_with_reference_wiring(void) {
    TEST_ASSERT_TRUE(hasDisplayOption(board()));
    TEST_ASSERT_EQUAL_INT8(8, board().display.sda);
    TEST_ASSERT_EQUAL_INT8(9, board().display.scl);
    TEST_ASSERT_EQUAL_INT8(0, board().display.button);
}

void test_defaults_are_off_and_follow_the_spec(void) {
    const DisplaySettings d = displayDefaultsFor(board());
    TEST_ASSERT_FALSE(d.enabled);
    TEST_ASSERT_EQUAL_INT8(8, d.sda);
    TEST_ASSERT_EQUAL_INT8(9, d.scl);
    TEST_ASSERT_EQUAL_HEX8(0x3C, d.address);
    TEST_ASSERT_EQUAL_UINT8(2, d.brightness);
    TEST_ASSERT_FALSE(d.rotate_180);
    TEST_ASSERT_TRUE(d.pixel_shift);
    TEST_ASSERT_EQUAL_UINT8(0, d.auto_off_min);
    TEST_ASSERT_TRUE(d.history);
    TEST_ASSERT_TRUE(d.button);
}

void test_reference_wiring_is_accepted(void) {
    DisplayCheck c = {};
    TEST_ASSERT_TRUE(checkDisplaySettings(board(), valid(), c));
    TEST_ASSERT_TRUE(c.ok);
}

void test_usb_pins_are_refused(void) {
    DisplaySettings s = valid();
    s.sda = 19;
    assertRefused(s, "GPIO 19 cannot be used for SDA: USB port of the UPS");
}

void test_psram_pins_are_refused(void) {
    DisplaySettings s = valid();
    s.scl = 35;
    assertRefused(s, "GPIO 35 cannot be used for SCL: octal PSRAM");
}

void test_led_and_button_pins_are_refused(void) {
    DisplaySettings s = valid();
    s.sda = 48;
    assertRefused(s, "GPIO 48 cannot be used for SDA: status LED");
    s = valid();
    s.scl = 0;
    assertRefused(s, "GPIO 0 cannot be used for SCL: BOOT button");
}

void test_same_pin_twice_is_refused(void) {
    DisplaySettings s = valid();
    s.scl = 8;
    assertRefused(s, "GPIO 8 is used for both SDA and SCL");
}

void test_missing_pin_is_refused(void) {
    DisplaySettings s = valid();
    s.sda = -1;
    assertRefused(s, "GPIO -1 does not exist on this board");
}

void test_pins_are_checked_even_when_off(void) {
    DisplaySettings s = valid();
    s.enabled = false;
    s.sda = 20;
    assertRefused(s, "GPIO 20 cannot be used for SDA: USB port of the UPS");
}

void test_address_brightness_and_auto_off_ranges(void) {
    DisplaySettings s = valid();
    s.address = 0x3D;
    DisplayCheck c = {};
    TEST_ASSERT_TRUE(checkDisplaySettings(board(), s, c));
    s.address = 0x27;
    assertRefused(s, "I2C address must be 0x3C or 0x3D");
    s = valid();
    s.brightness = 6;
    assertRefused(s, "Brightness must be between 1 and 5");
    s = valid();
    s.auto_off_min = 30;
    assertRefused(s, "Auto-off must be 0, 10 or 60 minutes");
}

void test_board_without_display_refuses_and_sanitizes_to_off(void) {
    BoardConfig none = board();
    none.display = { false, -1, -1, -1 };
    DisplayCheck c = {};
    TEST_ASSERT_FALSE(checkDisplaySettings(none, valid(), c));
    TEST_ASSERT_EQUAL_STRING("No display support on this board", c.message);
    const DisplaySettings s = sanitizeDisplay(none, valid());
    TEST_ASSERT_FALSE(s.enabled);
    TEST_ASSERT_FALSE(s.button);
}

void test_sanitize_turns_off_a_display_on_forbidden_pins(void) {
    DisplaySettings s = valid();
    s.sda = 19;
    s.brightness = 9;
    s.auto_off_min = 7;
    const DisplaySettings out = sanitizeDisplay(board(), s);
    TEST_ASSERT_FALSE(out.enabled);
    TEST_ASSERT_EQUAL_INT8(8, out.sda);
    TEST_ASSERT_EQUAL_INT8(9, out.scl);
    TEST_ASSERT_EQUAL_UINT8(2, out.brightness);
    TEST_ASSERT_EQUAL_UINT8(0, out.auto_off_min);
}

void test_sanitize_keeps_valid_settings(void) {
    DisplaySettings s = valid();
    s.sda = 4;
    s.scl = 5;
    s.brightness = 5;
    s.rotate_180 = true;
    s.auto_off_min = 60;
    TEST_ASSERT_TRUE(sanitizeDisplay(board(), s) == s);
}

void test_contrast_levels(void) {
    TEST_ASSERT_EQUAL_UINT8(1, displayContrast(1));
    TEST_ASSERT_EQUAL_UINT8(16, displayContrast(2));
    TEST_ASSERT_EQUAL_UINT8(255, displayContrast(5));
    TEST_ASSERT_EQUAL_UINT8(16, displayContrast(0));
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_profile_offers_display_with_reference_wiring);
    RUN_TEST(test_defaults_are_off_and_follow_the_spec);
    RUN_TEST(test_reference_wiring_is_accepted);
    RUN_TEST(test_usb_pins_are_refused);
    RUN_TEST(test_psram_pins_are_refused);
    RUN_TEST(test_led_and_button_pins_are_refused);
    RUN_TEST(test_same_pin_twice_is_refused);
    RUN_TEST(test_missing_pin_is_refused);
    RUN_TEST(test_pins_are_checked_even_when_off);
    RUN_TEST(test_address_brightness_and_auto_off_ranges);
    RUN_TEST(test_board_without_display_refuses_and_sanitizes_to_off);
    RUN_TEST(test_sanitize_turns_off_a_display_on_forbidden_pins);
    RUN_TEST(test_sanitize_keeps_valid_settings);
    RUN_TEST(test_contrast_levels);
    return UNITY_END();
}
