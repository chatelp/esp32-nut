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
    TEST_ASSERT_FALSE(d.night_dim);
    TEST_ASSERT_FALSE(d.night_schedule);
    TEST_ASSERT_EQUAL_UINT16(22 * 60, d.night_start_min);
    TEST_ASSERT_EQUAL_UINT16(7 * 60, d.night_end_min);
    TEST_ASSERT_EQUAL_UINT8(DISPLAY_PAGE_RETURN_30_S, d.page_return);
    TEST_ASSERT_TRUE(d.page_network);
    TEST_ASSERT_TRUE(d.page_nut);
    TEST_ASSERT_TRUE(d.page_system);
    TEST_ASSERT_TRUE(d.page_vu);
    TEST_ASSERT_TRUE(d.page_flow);
    TEST_ASSERT_TRUE(d.page_terminal);
    TEST_ASSERT_TRUE(d.page_life);
    TEST_ASSERT_TRUE(d.admin_qr);
}

void test_page_return_is_checked_and_sanitized(void) {
    DisplaySettings s = valid();
    s.page_return = DISPLAY_PAGE_RETURN_CAROUSEL;
    DisplayCheck c = {};
    TEST_ASSERT_TRUE(checkDisplaySettings(board(), s, c));
    s.page_return = 4;
    assertRefused(s, "After a page change must be 0 to 3");
    TEST_ASSERT_EQUAL_UINT8(DISPLAY_PAGE_RETURN_30_S, sanitizeDisplay(board(), s).page_return);
}

void test_night_times_are_checked(void) {
    DisplaySettings s = valid();
    s.night_start_min = 1440;
    assertRefused(s, "Night times must be between 00:00 and 23:59");
    s = valid();
    s.night_end_min = 2000;
    assertRefused(s, "Night times must be between 00:00 and 23:59");
    s = valid();
    s.night_schedule = true;
    s.night_start_min = 600;
    s.night_end_min = 600;
    assertRefused(s, "Night start and end must differ");
    // Equal times are harmless while the schedule is off
    s.night_schedule = false;
    DisplayCheck c = {};
    TEST_ASSERT_TRUE(checkDisplaySettings(board(), s, c));
}

void test_sanitize_resets_wrong_night_times(void) {
    DisplaySettings s = valid();
    s.night_schedule = true;
    s.night_start_min = 3000;
    s.night_end_min = 7 * 60;
    DisplaySettings out = sanitizeDisplay(board(), s);
    TEST_ASSERT_EQUAL_UINT16(22 * 60, out.night_start_min);
    TEST_ASSERT_TRUE(out.night_schedule);
    s.night_start_min = 7 * 60;
    out = sanitizeDisplay(board(), s);
    TEST_ASSERT_FALSE(out.night_schedule);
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

void test_lowest_level_also_cuts_precharge_and_vcomh(void) {
    // Contrast 1 alone is still very bright on a 2.42" SSD1309: the dim levels need a
    // short pre-charge and the lowest VCOMH as well
    const DisplayBrightness b = displayBrightness(1);
    TEST_ASSERT_EQUAL_UINT8(1, b.contrast);
    TEST_ASSERT_EQUAL_HEX8(0x22, b.precharge);
    TEST_ASSERT_EQUAL_HEX8(0x00, b.vcomh);
}

void test_precharge_phases_never_go_below_two_clocks(void) {
    // With one-clock phases (0x11) some rows of the SSD1309 stay dark instead of dimming
    for (uint8_t level = 1; level <= DISPLAY_LEVELS; level++) {
        const DisplayBrightness b = displayBrightness(level);
        TEST_ASSERT_TRUE((b.precharge & 0x0F) >= 2 || b.precharge == 0xF1);
        TEST_ASSERT_TRUE((b.precharge >> 4) >= 2);
    }
}

void test_highest_level_is_brighter_than_contrast_one_at_full_drive(void) {
    const DisplayBrightness b = displayBrightness(5);
    TEST_ASSERT_EQUAL_UINT8(64, b.contrast);
    TEST_ASSERT_EQUAL_HEX8(0xF1, b.precharge);
    TEST_ASSERT_EQUAL_HEX8(0x40, b.vcomh);
}

void test_brightness_never_decreases_with_the_level(void) {
    for (uint8_t level = 2; level <= DISPLAY_LEVELS; level++) {
        const DisplayBrightness lo = displayBrightness(level - 1);
        const DisplayBrightness hi = displayBrightness(level);
        TEST_ASSERT_TRUE(hi.contrast >= lo.contrast);
        TEST_ASSERT_TRUE((hi.precharge >> 4) >= (lo.precharge >> 4));
        TEST_ASSERT_TRUE(hi.vcomh >= lo.vcomh);
        TEST_ASSERT_TRUE(hi.contrast != lo.contrast || hi.precharge != lo.precharge || hi.vcomh != lo.vcomh);
    }
}

void test_wrong_level_gives_the_default_brightness(void) {
    const DisplayBrightness d = displayBrightness(DISPLAY_DEFAULT_LEVEL);
    const DisplayBrightness w = displayBrightness(0);
    TEST_ASSERT_EQUAL_UINT8(d.contrast, w.contrast);
    TEST_ASSERT_EQUAL_HEX8(d.precharge, w.precharge);
    TEST_ASSERT_EQUAL_HEX8(d.vcomh, w.vcomh);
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
    RUN_TEST(test_night_times_are_checked);
    RUN_TEST(test_page_return_is_checked_and_sanitized);
    RUN_TEST(test_sanitize_resets_wrong_night_times);
    RUN_TEST(test_board_without_display_refuses_and_sanitizes_to_off);
    RUN_TEST(test_sanitize_turns_off_a_display_on_forbidden_pins);
    RUN_TEST(test_sanitize_keeps_valid_settings);
    RUN_TEST(test_lowest_level_also_cuts_precharge_and_vcomh);
    RUN_TEST(test_precharge_phases_never_go_below_two_clocks);
    RUN_TEST(test_highest_level_is_brighter_than_contrast_one_at_full_drive);
    RUN_TEST(test_brightness_never_decreases_with_the_level);
    RUN_TEST(test_wrong_level_gives_the_default_brightness);
    return UNITY_END();
}
