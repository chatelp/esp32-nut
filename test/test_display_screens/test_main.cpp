#include <unity.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "DisplayState.h"
#include "FrameBuffer.h"
#include "PowerHistory.h"
#include "ScreenSelector.h"
#include "BootConsole.h"
#include "DisplayGlyphs.h"
#include "LifeGrid.h"
#include "ScreenRenderer.h"
#include "Trend.h"
#include "QrCode.h"

// Screen choice, power history and layouts of the status display (docs/fork/oled-display.md).
// Positions are the spec coordinates; text is compared with the same string drawn alone.

static FrameBuffer fb;

void setUp(void) { fb.clear(); }
void tearDown(void) {}

static DisplayState sample() {
    DisplayState s = {};
    s.ups.connected = true;
    strcpy(s.ups.status, "OL");
    s.ups.charge = 100;
    s.ups.runtime_s = 1250;
    s.ups.realpower_w = 112;
    s.ups.load_pct = 17;
    s.ups.output_v = 230;
    s.ups.beeper = DisplayBeeper::ON;
    strcpy(s.ups.model, "Ellipse PRO 1600 IEC");
    strcpy(s.ups.mfr, "Eaton");
    s.ups.usb_vid = 0x0463;
    s.ups.usb_pid = 0xffff;
    s.ups.stale_since_s = 42;
    s.ups.retry = 3;
    s.net.sta_up = true;
    strcpy(s.net.ssid, "Maison");
    strcpy(s.net.ip, "192.168.1.39");
    strcpy(s.net.gateway, "192.168.1.1");
    strcpy(s.net.mac, "34:85:18:9C:4E:21");
    s.net.rssi_dbm = -58;
    s.net.channel = 6;
    s.net.sta_retry = 4;
    strcpy(s.net.ap_ssid, "NUTshell_Config");
    strcpy(s.net.ap_password, "12345678");
    strcpy(s.net.ap_ip, "192.168.4.1");
    strcpy(s.net.ap_reason, "Wi-Fi not configured");
    s.net.ap_stations = 1;
    strcpy(s.sys.version, "1.22.0");
    s.sys.clock_min = 14 * 60 + 27;
    s.sys.uptime_s = 12 * 86400 + 4 * 3600 + 17 * 60 + 5;
    s.sys.chip_temp_c = 47;
    s.sys.free_heap_kb = 182;
    s.sys.nut_clients = 2;
    s.sys.boot_usb = BootStep::DONE;
    s.sys.boot_wifi = BootStep::DONE;
    s.sys.boot_nut = BootStep::DONE;
    strcpy(s.sys.ota_new_version, "1.23.0");
    return s;
}

static ScreenContext context() {
    ScreenContext c = {};
    c.now_ms = 0;
    c.countdown_s = 1112;
    c.on_battery_s = 134;
    c.history = nullptr;
    return c;
}

// ---- helpers ----

static void assertRegion(const FrameBuffer& f, int16_t x, int16_t y, const char* const* rows, uint8_t count) {
    char msg[48];
    for (uint8_t j = 0; j < count; j++) {
        for (uint8_t i = 0; rows[j][i] != '\0'; i++) {
            snprintf(msg, sizeof(msg), "pixel %d,%d", x + i, y + j);
            TEST_ASSERT_EQUAL_MESSAGE(rows[j][i] == '#', f.pixel(x + i, y + j), msg);
        }
    }
}

// The cells of `s` at (x, y) hold exactly that text, lit (ink ON) or dark on a lit band (OFF)
static void assertTextAt(const FrameBuffer& f, int16_t x, int16_t y, const char* s, Ink ink = Ink::ON) {
    FrameBuffer ref;
    ref.text(x, y, s);
    char msg[80];
    const int16_t w = FrameBuffer::textWidth(s);
    for (int16_t j = y; j < y + 7; j++) {
        for (int16_t i = x; i < x + w; i++) {
            snprintf(msg, sizeof(msg), "'%s' pixel %d,%d", s, i, j);
            const bool expected = ink == Ink::ON ? ref.pixel(i, j) : !ref.pixel(i, j);
            TEST_ASSERT_EQUAL_MESSAGE(expected, f.pixel(i, j), msg);
        }
    }
}

static void assertTextRightAt(const FrameBuffer& f, int16_t xr, int16_t y, const char* s, Ink ink = Ink::ON) {
    assertTextAt(f, xr - FrameBuffer::textWidth(s) + 1, y, s, ink);
}

static void assertTextCentredAt(const FrameBuffer& f, int16_t y, const char* s, Ink ink = Ink::ON) {
    assertTextAt(f, (127 - FrameBuffer::textWidth(s)) / 2, y, s, ink);
}

static bool rowLit(const FrameBuffer& f, int16_t y, int16_t x0, int16_t x1) {
    for (int16_t x = x0; x <= x1; x++)
        if (!f.pixel(x, y)) return false;
    return true;
}

static bool regionDark(const FrameBuffer& f, int16_t x0, int16_t y0, int16_t x1, int16_t y1) {
    for (int16_t y = y0; y <= y1; y++)
        for (int16_t x = x0; x <= x1; x++)
            if (f.pixel(x, y)) return false;
    return true;
}

static void render(Screen screen, const DisplayState& s, const ScreenContext& c,
                   DisplayPage page = DisplayPage::MAIN) {
    ScreenRenderer::render(fb, screen, page, s, c);
}

// ---- screen selection ----

void test_selector_priority_order(void) {
    DisplayState s = sample();
    TEST_ASSERT_EQUAL(Screen::ONLINE, ScreenSelector::select(s));
    strcpy(s.ups.status, "OL CHRG");
    TEST_ASSERT_EQUAL(Screen::CHARGING, ScreenSelector::select(s));
    s.ups.stale = true;
    TEST_ASSERT_EQUAL(Screen::DATA_STALE, ScreenSelector::select(s));
    strcpy(s.ups.status, "OB DISCHRG");
    TEST_ASSERT_EQUAL(Screen::ON_BATTERY, ScreenSelector::select(s));
    strcpy(s.ups.status, "OB DISCHRG LB");
    TEST_ASSERT_EQUAL(Screen::LOW_BATTERY, ScreenSelector::select(s));
    s.net.ap_mode = true;
    TEST_ASSERT_EQUAL(Screen::SETUP_AP, ScreenSelector::select(s));
    s.sys.booting = true;
    TEST_ASSERT_EQUAL(Screen::BOOT, ScreenSelector::select(s));
    s.sys.ota_active = true;
    TEST_ASSERT_EQUAL(Screen::OTA, ScreenSelector::select(s));
}

void test_selector_disconnected_ups_is_data_stale(void) {
    DisplayState s = sample();
    s.ups.connected = false;
    s.ups.status[0] = '\0';
    TEST_ASSERT_EQUAL(Screen::DATA_STALE, ScreenSelector::select(s));
}

void test_selector_matches_whole_status_tokens(void) {
    DisplayState s = sample();
    strcpy(s.ups.status, "OL CHRG LB");  // low battery on mains: not the shutdown screen
    TEST_ASSERT_EQUAL(Screen::CHARGING, ScreenSelector::select(s));
    strcpy(s.ups.status, "OL BOOST");    // "OB" is not a token here
    TEST_ASSERT_EQUAL(Screen::ONLINE, ScreenSelector::select(s));
    TEST_ASSERT_TRUE(ScreenSelector::hasStatusToken("OB DISCHRG LB", "LB"));
    TEST_ASSERT_FALSE(ScreenSelector::hasStatusToken("OL CHRGX", "CHRG"));
}

void test_selector_wifi_lost_stays_on_main_screen(void) {
    DisplayState s = sample();
    s.net.sta_up = false;
    TEST_ASSERT_EQUAL(Screen::ONLINE, ScreenSelector::select(s));
}

void test_alert_screens_and_pages(void) {
    TEST_ASSERT_TRUE(ScreenSelector::isAlert(Screen::OTA));
    TEST_ASSERT_TRUE(ScreenSelector::isAlert(Screen::SETUP_AP));
    TEST_ASSERT_TRUE(ScreenSelector::isAlert(Screen::LOW_BATTERY));
    TEST_ASSERT_TRUE(ScreenSelector::isAlert(Screen::ON_BATTERY));
    TEST_ASSERT_TRUE(ScreenSelector::isAlert(Screen::DATA_STALE));
    TEST_ASSERT_FALSE(ScreenSelector::isAlert(Screen::BOOT));
    TEST_ASSERT_FALSE(ScreenSelector::isAlert(Screen::CHARGING));
    TEST_ASSERT_FALSE(ScreenSelector::isAlert(Screen::ONLINE));
    TEST_ASSERT_TRUE(ScreenSelector::hasPages(Screen::ONLINE));
    TEST_ASSERT_TRUE(ScreenSelector::hasPages(Screen::ON_BATTERY));
    TEST_ASSERT_TRUE(ScreenSelector::hasPages(Screen::DATA_STALE));
    TEST_ASSERT_FALSE(ScreenSelector::hasPages(Screen::BOOT));
    TEST_ASSERT_FALSE(ScreenSelector::hasPages(Screen::OTA));
    TEST_ASSERT_FALSE(ScreenSelector::hasPages(Screen::SETUP_AP));
}

// ---- trend ----

void test_trend_keeps_its_size_and_the_newest_sample(void) {
    Trend t(3);
    int16_t v = 0;
    TEST_ASSERT_FALSE(t.latest(v));
    for (int16_t i = 1; i <= 5; i++) t.add(i);
    TEST_ASSERT_EQUAL_UINT8(3, t.count());
    TEST_ASSERT_TRUE(t.latest(v));
    TEST_ASSERT_EQUAL_INT16(5, v);
    uint8_t row = 0;
    TEST_ASSERT_FALSE(t.rowAt(3, 0, 10, 1, row));
    TEST_ASSERT_TRUE(t.rowAt(0, 0, 10, 1, row));
    TEST_ASSERT_EQUAL_UINT8(10, row);  // 3, the oldest kept, is the minimum
}

void test_trend_plots_negative_values(void) {
    Trend t(87);
    t.add(-70);
    t.add(-60);
    t.add(-58);
    uint8_t row = 0;
    // RSSI plot of rows 39-45, span at least 10 dB: the samples span 12 dB
    TEST_ASSERT_TRUE(t.rowAt(84, 39, 45, 10, row));
    TEST_ASSERT_EQUAL_UINT8(45, row);
    TEST_ASSERT_TRUE(t.rowAt(85, 39, 45, 10, row));
    TEST_ASSERT_EQUAL_UINT8(40, row);  // 45 - round(6 * 10 / 12)
    TEST_ASSERT_TRUE(t.rowAt(86, 39, 45, 10, row));
    TEST_ASSERT_EQUAL_UINT8(39, row);
}

// ---- power history ----

void test_history_empty_has_no_samples(void) {
    PowerHistory h;
    uint8_t row = 0;
    TEST_ASSERT_EQUAL_UINT8(0, h.count());
    TEST_ASSERT_FALSE(h.rowAt(126, row));
}

void test_history_flat_window_draws_the_middle_row_from_the_right(void) {
    PowerHistory h;
    h.add(112, 17);
    h.add(112, 17);
    uint8_t row = 0;
    TEST_ASSERT_TRUE(h.rowAt(126, row));
    TEST_ASSERT_EQUAL_UINT8(45, row);  // 51 - round(11 * 3 / 6)
    TEST_ASSERT_TRUE(h.rowAt(125, row));
    TEST_ASSERT_EQUAL_UINT8(45, row);
    TEST_ASSERT_FALSE(h.rowAt(124, row));
}

void test_history_autoscales_min_and_max(void) {
    PowerHistory h;
    h.add(100, 0);
    h.add(150, 0);
    h.add(125, 0);
    h.add(110, 0);
    uint8_t row = 0;
    TEST_ASSERT_TRUE(h.rowAt(123, row));
    TEST_ASSERT_EQUAL_UINT8(51, row);  // min
    TEST_ASSERT_TRUE(h.rowAt(124, row));
    TEST_ASSERT_EQUAL_UINT8(40, row);  // max
    TEST_ASSERT_TRUE(h.rowAt(125, row));
    TEST_ASSERT_EQUAL_UINT8(45, row);  // 51 - round(5.5)
    TEST_ASSERT_TRUE(h.rowAt(126, row));
    TEST_ASSERT_EQUAL_UINT8(49, row);  // 51 - round(11 * 10 / 50)
}

// The Ellipse ECO computes ups.realpower from ups.load in steps of about 5.2 W (94 W at 18 %,
// 99 W at 19 %, read on the board): one step spans a quarter of the band, not all of it
void test_history_small_changes_use_a_span_of_20(void) {
    PowerHistory h;
    h.add(94, 0);
    h.add(99, 0);
    uint8_t row = 0;
    TEST_ASSERT_TRUE(h.rowAt(125, row));
    TEST_ASSERT_EQUAL_UINT8(47, row);  // window 86.5..106.5: 51 - round(11 * 7.5 / 20)
    TEST_ASSERT_TRUE(h.rowAt(126, row));
    TEST_ASSERT_EQUAL_UINT8(44, row);  // 51 - round(11 * 12.5 / 20)
}

void test_history_keeps_the_last_127_samples(void) {
    PowerHistory h;
    h.add(500, 0);  // dropped once the window is full
    for (int i = 0; i < 127; i++) h.add(static_cast<int16_t>(100 + (i % 2)), 0);
    TEST_ASSERT_EQUAL_UINT8(127, h.count());
    uint8_t row = 0;
    TEST_ASSERT_TRUE(h.rowAt(0, row));
    TEST_ASSERT_EQUAL_UINT8(46, row);  // 100 in the window 90.5..110.5, 500 is gone
    TEST_ASSERT_TRUE(h.rowAt(126, row));
    TEST_ASSERT_EQUAL_UINT8(46, row);  // i = 126 -> 100
    TEST_ASSERT_TRUE(h.rowAt(125, row));
    TEST_ASSERT_EQUAL_UINT8(45, row);  // 101
}

void test_history_falls_back_to_load_and_restarts_on_source_change(void) {
    PowerHistory h;
    h.add(DISPLAY_UNKNOWN, 20);
    h.add(DISPLAY_UNKNOWN, 30);
    TEST_ASSERT_EQUAL_UINT8(2, h.count());
    uint8_t row = 0;
    TEST_ASSERT_TRUE(h.rowAt(126, row));
    TEST_ASSERT_EQUAL_UINT8(40, row);
    PowerHistory small;
    small.add(DISPLAY_UNKNOWN, 18);
    small.add(DISPLAY_UNKNOWN, 19);
    TEST_ASSERT_TRUE(small.rowAt(126, row));
    TEST_ASSERT_EQUAL_UINT8(44, row);  // window of 4 %, 16.5..20.5: 51 - round(11 * 2.5 / 4)
    h.add(112, 30);  // watts and percent do not share a scale
    TEST_ASSERT_EQUAL_UINT8(1, h.count());
    h.add(DISPLAY_UNKNOWN, DISPLAY_UNKNOWN);  // nothing to sample
    TEST_ASSERT_EQUAL_UINT8(1, h.count());
}

// ---- header ----

void test_header_on_mains(void) {
    render(Screen::ONLINE, sample(), context());
    assertTextAt(fb, 1, 2, "OL");
    assertTextAt(fb, 49, 2, "14:27");
    TEST_ASSERT_FALSE(fb.pixel(127, 11));
    // Bell 7x8 at 91,1
    static const char* const BELL[] = {
        "...#...", "..###..", ".#####.", ".#####.", ".#####.", "#######", ".......", "...#...",
    };
    assertRegion(fb, 91, 1, BELL, 8);
    // Client monitor at 101,2 and count at 109,2
    static const char* const MONITOR[] = {
        "#######", "#.....#", "#.....#", "#.....#", "#######", "...#...", ".#####.",
    };
    assertRegion(fb, 101, 2, MONITOR, 7);
    assertTextAt(fb, 109, 2, "2");
    // Four bars, 2 px wide, heights 2/4/6/8, bottom at row 8
    static const char* const BARS[] = {
        "...........",
        ".........##",
        ".........##",
        "......##.##",
        "......##.##",
        "...##.##.##",
        "...##.##.##",
        "##.##.##.##",
        "##.##.##.##",
    };
    assertRegion(fb, 116, 0, BARS, 9);
}

void test_header_weak_signal_shows_dots_for_unlit_bars(void) {
    DisplayState s = sample();
    s.net.rssi_dbm = -75;  // 2 bars
    render(Screen::ONLINE, s, context());
    TEST_ASSERT_TRUE(fb.pixel(119, 5));
    TEST_ASSERT_TRUE(fb.pixel(122, 8));
    TEST_ASSERT_FALSE(fb.pixel(122, 7));
    TEST_ASSERT_FALSE(fb.pixel(123, 8));
    TEST_ASSERT_TRUE(fb.pixel(125, 8));
    TEST_ASSERT_FALSE(fb.pixel(125, 7));
}

// Dashes of 2 lit and 2 dark pixels that move one pixel to the left at each one-second read
static void assertSeparator(uint32_t reads) {
    char msg[32];
    for (int16_t x = 0; x < 127; x++) {
        snprintf(msg, sizeof(msg), "separator x %d", x);
        TEST_ASSERT_EQUAL_MESSAGE((x + reads) % 4 < 2, fb.pixel(x, 11), msg);
    }
    TEST_ASSERT_FALSE(fb.pixel(127, 11));
}

void test_header_separator_moves_at_each_read(void) {
    DisplayState s = sample();
    s.sys.uptime_s = 0;
    render(Screen::ONLINE, s, context());
    assertSeparator(0);
    TEST_ASSERT_TRUE(fb.pixel(0, 11));
    TEST_ASSERT_FALSE(fb.pixel(2, 11));
    fb.clear();
    s.sys.uptime_s = 1;
    render(Screen::ONLINE, s, context());
    assertSeparator(1);
    // One read later the dash 0-1 has moved to 3-0
    TEST_ASSERT_TRUE(fb.pixel(0, 11));
    TEST_ASSERT_FALSE(fb.pixel(1, 11));
    TEST_ASSERT_TRUE(fb.pixel(3, 11));
}

void test_header_clock_needs_the_time_and_room(void) {
    DisplayState s = sample();
    strcpy(s.ups.status, "OL CHRG");  // ends at x 42: room for the clock
    render(Screen::CHARGING, s, context());
    assertTextAt(fb, 49, 2, "14:27");
    fb.clear();
    s.sys.clock_min = DISPLAY_UNKNOWN;
    render(Screen::CHARGING, s, context());
    TEST_ASSERT_TRUE(regionDark(fb, 49, 2, 77, 8));
    fb.clear();
    s = sample();
    render(Screen::DATA_STALE, s, context());  // "DATA-STALE" ends at x 59
    TEST_ASSERT_TRUE(regionDark(fb, 61, 2, 89, 8));
}

// No reconnection counter is known yet: a zero count is left out rather than shown
void test_zero_retry_counts_are_left_out(void) {
    DisplayState s = sample();
    s.net.sta_up = false;
    s.net.sta_retry = 0;
    fb.clear();
    render(Screen::ONLINE, s, context(), DisplayPage::NETWORK);
    assertTextAt(fb, 0, 22, "Wi-Fi lost");
    TEST_ASSERT_TRUE(regionDark(fb, 60, 22, 126, 29));
    s = sample();
    s.ups.connected = false;
    s.ups.stale = true;
    s.ups.retry = 0;
    fb.clear();
    render(Screen::DATA_STALE, s, context());
    assertTextAt(fb, 52, 35, "since 00:42");
    TEST_ASSERT_TRUE(regionDark(fb, 52, 45, 126, 52));
}

void test_header_wifi_lost_draws_cross(void) {
    DisplayState s = sample();
    s.net.sta_up = false;
    s.sys.nut_clients = 0;
    render(Screen::ONLINE, s, context());
    static const char* const CROSS[] = {
        // x 116..126, rows 1..8: cross 5x5 at 118,1 and a dot every 3 px from 117 on row 8
        "..#...#....",
        "...#.#.....",
        "....#......",
        "...#.#.....",
        "..#...#....",
        "...........",
        "...........",
        ".#..#..#..#",
    };
    assertRegion(fb, 116, 1, CROSS, 8);
    assertTextAt(fb, 109, 2, "0");
    // The main screen has no network line: the Network page says it in place of the IP
    assertTextAt(fb, 0, 56, "LD 17%");
    fb.clear();
    render(Screen::ONLINE, s, context(), DisplayPage::NETWORK);
    assertTextAt(fb, 0, 22, "Wi-Fi lost, retry 4");
}

void test_header_beeper_disabled_is_struck_and_unknown_hidden(void) {
    DisplayState s = sample();
    s.ups.beeper = DisplayBeeper::OFF;
    render(Screen::ONLINE, s, context());
    for (int i = 0; i < 8; i++) {
        TEST_ASSERT_TRUE(fb.pixel(90 + i, 8 - i));
        TEST_ASSERT_FALSE(fb.pixel(91 + i, 8 - i));
    }
    s.ups.beeper = DisplayBeeper::UNKNOWN;
    fb.clear();
    render(Screen::ONLINE, s, context());
    TEST_ASSERT_TRUE(regionDark(fb, 89, 0, 98, 9));
}

// ---- main screen ----

void test_main_on_mains_layout(void) {
    render(Screen::ONLINE, sample(), context());
    // Battery frame, tip and full fill (20 px for 100 %)
    TEST_ASSERT_TRUE(rowLit(fb, 15, 0, 23));
    TEST_ASSERT_TRUE(rowLit(fb, 28, 0, 23));
    TEST_ASSERT_TRUE(fb.pixel(24, 19));
    TEST_ASSERT_TRUE(fb.pixel(25, 24));
    TEST_ASSERT_FALSE(fb.pixel(24, 25));
    TEST_ASSERT_TRUE(rowLit(fb, 17, 2, 21));
    TEST_ASSERT_TRUE(rowLit(fb, 26, 2, 21));
    TEST_ASSERT_FALSE(fb.pixel(22, 20));
    // "100" in small seven segments at 30,13: '1' lights only its right strokes (x 38..39)
    TEST_ASSERT_FALSE(fb.pixel(30, 17));
    TEST_ASSERT_TRUE(fb.pixel(38, 15));
    TEST_ASSERT_TRUE(fb.pixel(39, 28));
    TEST_ASSERT_TRUE(fb.pixel(46, 13));  // '0' top segment at x 44 + 2
    TEST_ASSERT_FALSE(fb.pixel(44, 13)); // empty corner
    assertTextAt(fb, 71, 24, "%");
    assertTextAt(fb, 82, 13, "RT");
    assertTextRightAt(fb, 126, 13, "20:50");
    assertTextRightAt(fb, 126, 22, "230 V");
    TEST_ASSERT_TRUE(regionDark(fb, 82, 30, 126, 39));  // no third value in the right column
    // No history: plain line on row 53 across the screen
    TEST_ASSERT_TRUE(regionDark(fb, 0, 39, 126, 52));
    TEST_ASSERT_TRUE(rowLit(fb, 53, 0, 126));
    TEST_ASSERT_TRUE(regionDark(fb, 0, 54, 126, 55));
    // Bottom line: load and live power, no network line
    assertTextAt(fb, 0, 56, "LD 17%");
    assertTextRightAt(fb, 126, 56, "PWR 112 W");
    // Column 127 and row 63 stay free for the pixel shift
    for (int16_t y = 0; y < 64; y++) TEST_ASSERT_FALSE(fb.pixel(127, y));
    for (int16_t x = 0; x < 128; x++) TEST_ASSERT_FALSE(fb.pixel(x, 63));
}

void test_main_runtime_over_one_hour_and_unknown_values(void) {
    DisplayState s = sample();
    s.ups.runtime_s = 3600 + 5 * 60;
    render(Screen::ONLINE, s, context());
    assertTextRightAt(fb, 126, 13, "1h05");
    fb.clear();
    s.ups.runtime_s = DISPLAY_UNKNOWN;
    s.ups.realpower_w = DISPLAY_UNKNOWN;
    s.ups.charge = DISPLAY_UNKNOWN;
    render(Screen::ONLINE, s, context());
    assertTextRightAt(fb, 126, 13, "--:--");
    assertTextRightAt(fb, 126, 56, "PWR -- W");
    TEST_ASSERT_TRUE(regionDark(fb, 2, 17, 21, 26));  // empty battery
    TEST_ASSERT_TRUE(rowLit(fb, 22, 46, 51));         // '-' middle bars of " --"
}

void test_main_charging_golden_battery_with_bolt(void) {
    DisplayState s = sample();
    strcpy(s.ups.status, "OL CHRG");
    s.ups.charge = 64;  // fill 13 px
    render(Screen::CHARGING, s, context());
    static const char* const BATTERY[] = {
        "########################..",
        "#......................#..",
        "#.#############........#..",
        "#.##########..#........#..",
        "#.#########..##........###",
        "#.########..###........###",
        "#.#######.....#........###",
        "#.#########..##........###",
        "#.########..###........###",
        "#.#######..####........###",
        "#.#############........#..",
        "#.#############........#..",
        "#......................#..",
        "########################..",
    };
    assertRegion(fb, 0, 15, BATTERY, 14);
    assertTextAt(fb, 1, 2, "OL CHRG");
}

void test_main_charging_fill_grows_one_step_per_second(void) {
    DisplayState s = sample();
    strcpy(s.ups.status, "OL CHRG");
    s.ups.charge = 64;
    ScreenContext c = context();
    c.now_ms = 3000;  // 13 + 3 = 16 px
    render(Screen::CHARGING, s, c);
    TEST_ASSERT_TRUE(fb.pixel(17, 17));
    TEST_ASSERT_FALSE(fb.pixel(18, 17));
    fb.clear();
    c.now_ms = 8000;  // 7 steps to full, then back to the charge: 8 % 8 = 0
    render(Screen::CHARGING, s, c);
    TEST_ASSERT_TRUE(fb.pixel(14, 17));
    TEST_ASSERT_FALSE(fb.pixel(15, 17));
}

// An hour at 100 W, then 200 W: the line on row 51 ends at x 122, where it climbs to the
// target of the newest point; the target drops to PWR with a line at x 124
void test_main_draws_power_history_band(void) {
    PowerHistory h;
    for (int i = 0; i < 126; i++) h.add(100, 0);
    h.add(200, 0);
    ScreenContext c = context();
    c.history = &h;
    render(Screen::ONLINE, sample(), c);
    TEST_ASSERT_TRUE(rowLit(fb, 51, 0, 121));
    TEST_ASSERT_TRUE(regionDark(fb, 0, 40, 121, 50));
    for (int16_t y = 40; y <= 51; y++) TEST_ASSERT_TRUE(fb.pixel(122, y));
    // Target 5x5 centred on row 40: lit outline, dark inside, lit centre
    static const char* const TARGET[] = {
        "#####",
        "#...#",
        "#.#.#",
        "#...#",
        "#####",
    };
    assertRegion(fb, 122, 38, TARGET, 5);
    for (int16_t y = 43; y <= 54; y++) TEST_ASSERT_TRUE(fb.pixel(124, y));
    TEST_ASSERT_FALSE(fb.pixel(124, 55));
    TEST_ASSERT_FALSE(fb.pixel(123, 47));
    TEST_ASSERT_FALSE(fb.pixel(125, 47));
    // Dotted baseline on row 53 up to x 122, a tick on row 52 every 20 columns from the newest
    TEST_ASSERT_TRUE(fb.pixel(0, 53));
    TEST_ASSERT_FALSE(fb.pixel(1, 53));
    TEST_ASSERT_TRUE(fb.pixel(122, 53));
    TEST_ASSERT_FALSE(fb.pixel(126, 53));
    const int16_t ticks[] = {106, 86, 66, 46, 26, 6};
    for (int16_t x : ticks) TEST_ASSERT_TRUE(fb.pixel(x, 52));
    TEST_ASSERT_FALSE(fb.pixel(105, 52));
    TEST_ASSERT_FALSE(fb.pixel(126, 52));
    assertTextRightAt(fb, 126, 56, "PWR 112 W");
}

// A short history starts from the right: the target alone at first
void test_main_history_target_alone(void) {
    PowerHistory h;
    h.add(112, 17);
    ScreenContext c = context();
    c.history = &h;
    render(Screen::ONLINE, sample(), c);
    TEST_ASSERT_TRUE(rowLit(fb, 43, 122, 126));  // flat window: target centred on row 45
    TEST_ASSERT_TRUE(rowLit(fb, 47, 122, 126));
    TEST_ASSERT_TRUE(fb.pixel(124, 45));
    TEST_ASSERT_TRUE(regionDark(fb, 0, 40, 121, 51));
    for (int16_t y = 48; y <= 54; y++) TEST_ASSERT_TRUE(fb.pixel(124, y));
}

void test_main_empty_history_draws_plain_line(void) {
    PowerHistory h;
    ScreenContext c = context();
    c.history = &h;
    render(Screen::ONLINE, sample(), c);
    TEST_ASSERT_TRUE(rowLit(fb, 53, 0, 126));
    TEST_ASSERT_TRUE(regionDark(fb, 0, 38, 126, 52));
    TEST_ASSERT_TRUE(regionDark(fb, 0, 54, 126, 55));
}

// ---- night clock ----

static FrameBuffer nightClockAt(int16_t x, int16_t y, const char* time, const char* line) {
    static const char* const MOON[] = {
        "..###..", ".##....", "##.....", "##.....", "##.....", ".##....", "..###..",
    };
    FrameBuffer f;
    f.segmentText(x, y, time, FrameBuffer::SEG_LARGE);
    for (int16_t j = 0; j < 7; j++)
        for (int16_t i = 0; i < 7; i++)
            if (MOON[j][i] == '#') f.setPixel(x + 2 + i, y + 32 + j);
    f.text(x + 12, y + 32, line);
    return f;
}

void test_night_clock_replaces_the_main_screen(void) {
    ScreenContext c = context();
    c.night_clock = true;
    render(Screen::ONLINE, sample(), c);
    // Minute 0: the block starts at 17,5; no header
    TEST_ASSERT_TRUE(fb == nightClockAt(17, 5, "14:27", "OL 100% 112W"));
}

void test_night_clock_jumps_every_minute(void) {
    ScreenContext c = context();
    c.night_clock = true;
    c.now_ms = 30UL * 60000 + 59999;  // minute 30: x = (17 + 23 * 30) % 43, y = (5 + 11 * 30) % 25
    render(Screen::ONLINE, sample(), c);
    TEST_ASSERT_TRUE(fb == nightClockAt(19, 10, "14:27", "OL 100% 112W"));
}

// A jump that the eye sees, and every place of x 0-42, y 0-24 in turn against burn-in
void test_night_clock_jumps_far_and_visits_every_place(void) {
    static bool seen[43][25];
    memset(seen, 0, sizeof(seen));
    int16_t px = 0, py = 0;
    for (uint32_t n = 0; n < 43 * 25; n++) {
        int16_t x = 0, y = 0;
        ScreenRenderer::nightClockPosition(n, x, y);
        TEST_ASSERT_TRUE(x >= 0 && x <= 42 && y >= 0 && y <= 24);
        if (n > 0) {
            TEST_ASSERT_TRUE(abs(x - px) >= 20);
            TEST_ASSERT_TRUE(abs(y - py) >= 11);
        }
        TEST_ASSERT_FALSE(seen[x][y]);
        seen[x][y] = true;
        px = x;
        py = y;
    }
}

void test_night_clock_without_time_or_values(void) {
    DisplayState s = sample();
    strcpy(s.ups.status, "OL CHRG");
    s.sys.clock_min = DISPLAY_UNKNOWN;
    s.ups.charge = DISPLAY_UNKNOWN;
    s.ups.realpower_w = DISPLAY_UNKNOWN;
    ScreenContext c = context();
    c.night_clock = true;
    render(Screen::CHARGING, s, c);
    TEST_ASSERT_TRUE(fb == nightClockAt(17, 5, "--:--", "OL CHRG --% --W"));
}

void test_night_clock_leaves_pages_and_alerts_alone(void) {
    ScreenContext c = context();
    c.night_clock = true;
    render(Screen::ONLINE, sample(), c, DisplayPage::NETWORK);
    assertTextAt(fb, 0, 14, "SSID Maison");
    fb.clear();
    DisplayState ob = sample();
    strcpy(ob.ups.status, "OB DISCHRG");
    render(Screen::ON_BATTERY, ob, c);
    TEST_ASSERT_TRUE(rowLit(fb, 0, 0, 126));  // inverted header of the alert
}

// ---- on battery ----

void test_on_battery_layout(void) {
    DisplayState s = sample();
    strcpy(s.ups.status, "OB DISCHRG");
    s.ups.charge = 87;
    s.ups.realpower_w = 124;
    s.ups.load_pct = 19;
    PowerHistory h;
    ScreenContext c = context();
    c.history = &h;
    render(Screen::ON_BATTERY, s, c);
    // Inverted header 127x10 with dark text, no separator
    TEST_ASSERT_TRUE(fb.pixel(0, 0));
    TEST_ASSERT_TRUE(fb.pixel(126, 9));
    TEST_ASSERT_FALSE(fb.pixel(127, 0));
    TEST_ASSERT_FALSE(fb.pixel(0, 10));
    assertTextAt(fb, 1, 2, "OB DISCHRG", Ink::OFF);
    TEST_ASSERT_FALSE(fb.pixel(60, 11));
    assertTextAt(fb, 1, 16, "RT");
    // "18:32" large, centred: x = floor((127 - 84) / 2) + 4 = 25, top at 15
    TEST_ASSERT_TRUE(fb.pixel(25 + 13, 15 + 3));   // '1' right stroke
    TEST_ASSERT_FALSE(fb.pixel(25, 15 + 3));
    TEST_ASSERT_TRUE(fb.pixel(25 + 20 + 3, 15));   // '8' top segment
    TEST_ASSERT_TRUE(fb.pixel(25 + 40 + 2, 15 + 7));  // colon
    assertTextAt(fb, 0, 45, "87%");
    assertTextCentredAt(fb, 45, "124 W");
    assertTextRightAt(fb, 126, 45, "LD 19%");
    // Dotted mains trace on row 53, one pixel every 3
    TEST_ASSERT_TRUE(fb.pixel(0, 53));
    TEST_ASSERT_FALSE(fb.pixel(1, 53));
    TEST_ASSERT_TRUE(fb.pixel(3, 53));
    TEST_ASSERT_TRUE(fb.pixel(126, 53));
    assertTextAt(fb, 0, 55, "OB since");
    assertTextRightAt(fb, 126, 55, "02:14");
    // The mains trace stays dotted with the power history turned off
    c.history = nullptr;
    render(Screen::ON_BATTERY, s, c);
    TEST_ASSERT_TRUE(fb.pixel(0, 53));
    TEST_ASSERT_FALSE(fb.pixel(1, 53));
    TEST_ASSERT_TRUE(fb.pixel(3, 53));
    TEST_ASSERT_TRUE(regionDark(fb, 2, 30, 10, 37));  // no warning sign
}

void test_on_battery_unknown_runtime_shows_dashes(void) {
    DisplayState s = sample();
    strcpy(s.ups.status, "OB DISCHRG");
    ScreenContext c = context();
    c.countdown_s = DISPLAY_UNKNOWN;
    render(Screen::ON_BATTERY, s, c);
    // "--:--": middle bars at y 15 + 12, first digit at x 25
    TEST_ASSERT_TRUE(fb.pixel(25 + 3, 27));
    TEST_ASSERT_FALSE(fb.pixel(25 + 3, 15));
}

void test_low_battery_band_blinks_at_1_hz(void) {
    DisplayState s = sample();
    strcpy(s.ups.status, "OB DISCHRG LB");
    s.ups.charge = 9;
    ScreenContext c = context();
    c.countdown_s = 161;
    render(Screen::LOW_BATTERY, s, c);
    assertTextAt(fb, 1, 2, "OB DISCHRG LB", Ink::OFF);
    static const char* const WARN[] = {
        "....#....", "...#.#...", "...#.#...", "..#.#.#..",
        "..#.#.#..", ".#.....#.", ".#..#..#.", "#########",
    };
    assertRegion(fb, 2, 30, WARN, 8);
    // Even second: inverted band 0,55 127x8 with dark text
    TEST_ASSERT_TRUE(fb.pixel(0, 55));
    TEST_ASSERT_TRUE(fb.pixel(126, 62));
    TEST_ASSERT_FALSE(fb.pixel(127, 55));
    assertTextCentredAt(fb, 56, "SHUTDOWN IMMINENT", Ink::OFF);
    TEST_ASSERT_FALSE(fb.pixel(3, 53));  // no mains trace
    fb.clear();
    c.now_ms = 1000;
    render(Screen::LOW_BATTERY, s, c);
    TEST_ASSERT_FALSE(fb.pixel(0, 55));
    assertTextCentredAt(fb, 56, "SHUTDOWN IMMINENT");
}

// ---- other screens ----

void test_data_stale_layout_and_moving_socket(void) {
    DisplayState s = sample();
    s.ups.stale = true;
    render(Screen::DATA_STALE, s, context());
    assertTextAt(fb, 1, 2, "DATA-STALE");
    TEST_ASSERT_TRUE(regionDark(fb, 89, 0, 98, 9));  // no bell
    assertTextAt(fb, 109, 2, "2");
    TEST_ASSERT_TRUE(fb.pixel(1, 30));    // cable
    TEST_ASSERT_TRUE(fb.pixel(12, 24));   // plug
    TEST_ASSERT_TRUE(fb.pixel(26, 27));   // pins
    TEST_ASSERT_TRUE(fb.pixel(28, 28));   // cross
    TEST_ASSERT_TRUE(fb.pixel(29, 29));
    TEST_ASSERT_TRUE(fb.pixel(36, 23));   // socket at x 36 on even seconds
    TEST_ASSERT_FALSE(fb.pixel(46, 23));
    assertTextAt(fb, 52, 15, "UPS USB");
    assertTextAt(fb, 52, 25, "link lost");
    assertTextAt(fb, 52, 35, "since 00:42");
    assertTextAt(fb, 52, 45, "retry #3");
    TEST_ASSERT_TRUE(rowLit(fb, 53, 0, 126));
    assertTextAt(fb, 0, 55, "192.168.1.39");
    fb.clear();
    ScreenContext c = context();
    c.now_ms = 1000;
    render(Screen::DATA_STALE, s, c);
    TEST_ASSERT_FALSE(fb.pixel(36, 23));
    TEST_ASSERT_TRUE(fb.pixel(37, 23));
    TEST_ASSERT_TRUE(fb.pixel(46, 23));
}

void test_setup_ap_layout(void) {
    DisplayState s = sample();
    s.net.ap_mode = true;
    s.net.sta_up = false;
    render(Screen::SETUP_AP, s, context());
    assertTextAt(fb, 1, 2, "SETUP AP", Ink::OFF);
    TEST_ASSERT_FALSE(fb.pixel(125, 1));  // four bars drawn dark on the band
    assertTextAt(fb, 0, 14, "SSID NUTshell_Config");
    assertTextAt(fb, 0, 24, "PASS 12345678");
    assertTextAt(fb, 0, 34, "WEB  192.168.4.1");
    TEST_ASSERT_TRUE(rowLit(fb, 45, 0, 126));
    assertTextAt(fb, 0, 48, "Wi-Fi not configured");
    assertTextAt(fb, 0, 56, "joined: 1");
    TEST_ASSERT_FALSE(fb.pixel(127, 14));
}

void test_ota_layout(void) {
    DisplayState s = sample();
    s.sys.ota_active = true;
    s.sys.ota_percent = 40;
    render(Screen::OTA, s, context());
    assertTextAt(fb, 1, 2, "OTA UPDATE");
    TEST_ASSERT_TRUE(regionDark(fb, 89, 0, 115, 9));  // Wi-Fi only
    assertSeparator(s.sys.uptime_s);
    assertTextCentredAt(fb, 16, "v1.22.0 > v1.23.0");
    TEST_ASSERT_TRUE(rowLit(fb, 28, 4, 122));
    TEST_ASSERT_TRUE(rowLit(fb, 30, 6, 51));  // 40 % of 115 = 46 px
    TEST_ASSERT_FALSE(fb.pixel(52, 30));
    assertTextCentredAt(fb, 43, "40%");
    assertTextCentredAt(fb, 55, "do not unplug");
}

// A web upload does not tell the new version: only the current one is shown
void test_ota_without_new_version(void) {
    DisplayState s = sample();
    s.sys.ota_active = true;
    s.sys.ota_new_version[0] = '\0';
    render(Screen::OTA, s, context());
    assertTextCentredAt(fb, 16, "from v1.22.0");
}

// ---- boot: retro console ----

static DisplayState bootStart() {
    DisplayState s = sample();
    s.sys.booting = true;
    s.sys.boot_usb = BootStep::IN_PROGRESS;
    s.sys.boot_wifi = BootStep::PENDING;
    s.sys.boot_nut = BootStep::PENDING;
    s.ups.connected = false;
    s.net.sta_up = false;
    s.sys.nut_port = 3493;
    strcpy(s.ups.mfr, "EATON");
    strcpy(s.ups.model, "Ellipse ECO 650");
    return s;
}

static void renderBoot(const DisplayState& s, const BootConsole& boot, uint32_t now_ms) {
    ScreenContext c = context();
    c.now_ms = now_ms;
    c.boot = &boot;
    fb.clear();
    render(Screen::BOOT, s, c);
}

static bool cursorAt(int16_t x, int16_t y) {
    for (int16_t j = 0; j < 7; j++)
        for (int16_t i = 0; i < 5; i++)
            if (!fb.pixel(x + i, y + j)) return false;
    return true;
}

// The console starts typing when the logo splash ends
static const uint32_t SPLASH = BootConsole::SPLASH_MS;

// ---- boot: logo splash ----

// The hex nut logo 32x32 at 48,4, then the name and the version centred under it
void test_boot_splash_shows_the_logo(void) {
    const DisplayState s = bootStart();
    BootConsole boot;
    boot.update(s, 1000);
    renderBoot(s, boot, 1000);
    TEST_ASSERT_TRUE(boot.splash(1000));
    TEST_ASSERT_FALSE(fb.pixel(0, 0));  // no title band
    for (int16_t j = 0; j < 32; j++)
        for (int16_t i = 0; i < 32; i++) {
            const bool on = (DisplayGlyphs::NUT_LOGO.rows[j] >> (31 - i)) & 1;
            TEST_ASSERT_EQUAL(on, fb.pixel(48 + i, 4 + j));
        }
    TEST_ASSERT_TRUE(fb.pixel(63, 4));    // top corner of the nut
    TEST_ASSERT_FALSE(fb.pixel(63, 20));  // centre of the hole
    TEST_ASSERT_TRUE(fb.pixel(63, 14));   // bar of the power symbol
    TEST_ASSERT_TRUE(regionDark(fb, 0, 36, 127, 41));
    assertTextCentredAt(fb, 42, "NUTshell");
    assertTextCentredAt(fb, 53, "v1.22.0");
    // The splash lasts 2 s from the first update, then the console starts
    TEST_ASSERT_TRUE(boot.splash(1000 + SPLASH - 1));
    TEST_ASSERT_FALSE(boot.splash(1000 + SPLASH));
    renderBoot(s, boot, 1000 + SPLASH);
    assertTextAt(fb, 1, 1, "NUTshell v1.22.0", Ink::OFF);
    assertTextAt(fb, 0, 10, "u");
}

void test_boot_console_types_the_first_line(void) {
    const DisplayState s = bootStart();
    BootConsole boot;
    boot.update(s, 0);
    renderBoot(s, boot, SPLASH);
    // Inverted title band, then the first line typed one character at once
    TEST_ASSERT_TRUE(rowLit(fb, 0, 0, 126));
    TEST_ASSERT_TRUE(rowLit(fb, 8, 0, 126));
    TEST_ASSERT_FALSE(fb.pixel(127, 0));
    assertTextAt(fb, 1, 1, "NUTshell v1.22.0", Ink::OFF);
    assertTextAt(fb, 0, 10, "u");
    TEST_ASSERT_TRUE(cursorAt(7, 10));
    // 4 characters every 125 ms: "usb host" is typed after 250 ms, then 0 to 3 dots, one more
    // every 125 ms; the cursor is on for 500 ms, off for 500 ms
    renderBoot(s, boot, SPLASH + 500);
    assertTextAt(fb, 0, 10, "usb host");
    TEST_ASSERT_TRUE(regionDark(fb, 48, 10, 126, 16));
    renderBoot(s, boot, SPLASH + 625);  // 5 frames: one dot; the cursor blinks off for 500 ms
    assertTextAt(fb, 0, 10, "usb host.");
    TEST_ASSERT_TRUE(regionDark(fb, 54, 10, 126, 16));
    renderBoot(s, boot, SPLASH + 1375);  // 11 frames: three dots, cursor on
    assertTextAt(fb, 0, 10, "usb host...");
    TEST_ASSERT_TRUE(cursorAt(67, 10));
}

void test_boot_console_full_sequence(void) {
    DisplayState s = bootStart();
    BootConsole boot;
    boot.update(s, 0);
    s.sys.boot_usb = BootStep::DONE;
    s.ups.connected = true;
    boot.update(s, 1000);
    s.sys.boot_wifi = BootStep::IN_PROGRESS;
    boot.update(s, 2000);
    s.net.sta_up = true;
    s.sys.boot_wifi = BootStep::DONE;
    boot.update(s, 3000);
    s.sys.boot_nut = BootStep::IN_PROGRESS;
    boot.update(s, 3500);
    // The ready line is still typing 125 ms after it appears
    s.sys.boot_nut = BootStep::DONE;
    boot.update(s, 4000);
    renderBoot(s, boot, 4125);
    assertTextAt(fb, 0, 50, "read");
    renderBoot(s, boot, 6000);
    assertTextAt(fb, 0, 10, "usb host...........ok");
    assertTextAt(fb, 0, 18, "ups EATON Ellipse ECO");  // cut at 21 characters
    assertTextAt(fb, 0, 26, "wifi Maison........ok");
    assertTextAt(fb, 0, 34, "ip 192.168.1.39");
    assertTextAt(fb, 0, 42, "nut :3493..........ok");
    assertTextAt(fb, 0, 50, "ready");
    TEST_ASSERT_TRUE(cursorAt(31, 50));
    TEST_ASSERT_TRUE(regionDark(fb, 0, 58, 126, 63));
}

// A line whose data never comes is left out; the next ones move up
void test_boot_console_skips_missing_lines(void) {
    DisplayState s = bootStart();
    s.sys.boot_usb = BootStep::DONE;
    s.sys.boot_wifi = BootStep::IN_PROGRESS;
    BootConsole boot;
    boot.update(s, 0);
    renderBoot(s, boot, SPLASH + 2000);
    assertTextAt(fb, 0, 10, "usb host...........ok");
    assertTextAt(fb, 0, 18, "wifi Maison");
    TEST_ASSERT_TRUE(regionDark(fb, 0, 26, 126, 62));
    // A line that has appeared stays, as on a console
    s.sys.boot_usb = BootStep::IN_PROGRESS;
    s.sys.boot_wifi = BootStep::PENDING;
    boot.update(s, SPLASH + 2100);
    renderBoot(s, boot, SPLASH + 2100);
    assertTextAt(fb, 0, 18, "wifi Maison");
}

// ---- geek screens ----

// Dial from 0 to 400 W without ups.realpower.nominal: needle, peak mark, labels, values
void test_vu_meter_layout(void) {
    DisplayState s = sample();
    s.ups.realpower_w = 100;
    ScreenContext c = context();
    c.peak_w = 300;
    render(Screen::ONLINE, s, c, DisplayPage::VU);
    TEST_ASSERT_TRUE(fb.pixel(63, 18));   // top of the arc, radius 56
    TEST_ASSERT_TRUE(fb.pixel(20, 38));   // 0 W tick, from radius 56 ...
    TEST_ASSERT_TRUE(fb.pixel(24, 41));   // ... to radius 51
    TEST_ASSERT_TRUE(fb.pixel(106, 38));  // end of the arc
    assertTextAt(fb, 12, 47, "0");
    assertTextCentredAt(fb, 26, "200");
    assertTextRightAt(fb, 121, 47, "400");
    // Needle at -25 degrees from radius 12 to 52, hub 13x5 at 57,59
    TEST_ASSERT_TRUE(fb.pixel(41, 27));
    TEST_ASSERT_TRUE(fb.pixel(49, 45));
    TEST_ASSERT_TRUE(rowLit(fb, 59, 57, 69));
    TEST_ASSERT_TRUE(rowLit(fb, 63, 57, 69));
    TEST_ASSERT_FALSE(fb.pixel(56, 61));
    // Peak mark at radius 58
    TEST_ASSERT_TRUE(fb.pixel(88, 21));
    TEST_ASSERT_TRUE(rowLit(fb, 20, 87, 89));
    assertTextAt(fb, 0, 56, "100W");
    assertTextRightAt(fb, 126, 56, "pk 300");
}

// The full scale follows ups.realpower.nominal; no needle without a reading
void test_vu_meter_nominal_scale_and_unknown_power(void) {
    DisplayState s = sample();
    s.ups.realpower_nominal_w = 600;
    s.ups.realpower_w = DISPLAY_UNKNOWN;
    ScreenContext c = context();
    c.peak_w = DISPLAY_UNKNOWN;
    render(Screen::ONLINE, s, c, DisplayPage::VU);
    assertTextCentredAt(fb, 26, "300");
    assertTextRightAt(fb, 121, 47, "600");
    TEST_ASSERT_TRUE(regionDark(fb, 30, 34, 56, 58));  // no needle
    assertTextAt(fb, 0, 56, "--W");
    assertTextRightAt(fb, 126, 56, "pk --");
}

// Socket, UPS and computer; packets 2x3 every 6 pixels (as the mockup) move towards the load
void test_energy_flow_on_mains(void) {
    const DisplayState s = sample();
    ScreenContext c = context();
    c.now_ms = 0;
    render(Screen::ONLINE, s, c, DisplayPage::FLOW);
    TEST_ASSERT_TRUE(rowLit(fb, 24, 3, 21));   // socket frame 19x19
    TEST_ASSERT_TRUE(rowLit(fb, 42, 3, 21));
    TEST_ASSERT_FALSE(fb.pixel(2, 24));
    TEST_ASSERT_TRUE(rowLit(fb, 22, 50, 76));  // UPS frame 27x23
    assertTextAt(fb, 55, 25, "UPS");
    TEST_ASSERT_TRUE(rowLit(fb, 37, 56, 68));  // battery gauge full: 13 pixels
    TEST_ASSERT_TRUE(rowLit(fb, 23, 103, 125));  // computer screen 23x16
    TEST_ASSERT_TRUE(rowLit(fb, 42, 108, 121));  // foot
    for (int16_t y = 32; y <= 34; y++) {
        TEST_ASSERT_TRUE(fb.pixel(24, y));
        TEST_ASSERT_TRUE(fb.pixel(30, y));
        TEST_ASSERT_TRUE(fb.pixel(79, y));
        TEST_ASSERT_TRUE(fb.pixel(85, y));
    }
    TEST_ASSERT_TRUE(fb.pixel(25, 33));
    TEST_ASSERT_TRUE(fb.pixel(80, 33));
    TEST_ASSERT_FALSE(fb.pixel(26, 33));
    TEST_ASSERT_FALSE(fb.pixel(81, 33));
    // Labels centred under the icons
    assertTextAt(fb, 1, 48, "230V");
    assertTextAt(fb, 52, 48, "100%");
    assertTextAt(fb, 103, 48, "112W");
    assertTextAt(fb, 0, 56, "mains");
    assertTextRightAt(fb, 126, 56, "RT 20:50");
    // One second later at 112 W the packets moved 22 pixels: 4 past the previous ones
    c.now_ms = 1000;
    render(Screen::ONLINE, s, c, DisplayPage::FLOW);
    TEST_ASSERT_TRUE(fb.pixel(28, 33));
    TEST_ASSERT_TRUE(fb.pixel(29, 33));
    TEST_ASSERT_FALSE(fb.pixel(24, 33));
    TEST_ASSERT_FALSE(fb.pixel(30, 33));
}

// On battery the socket is crossed and its cable dotted and still
void test_energy_flow_on_battery(void) {
    DisplayState s = sample();
    strcpy(s.ups.status, "OB DISCHRG");
    s.ups.charge = 87;
    s.ups.realpower_w = 124;
    ScreenContext c = context();
    c.now_ms = 0;
    c.countdown_s = 1112;
    render(Screen::ON_BATTERY, s, c, DisplayPage::FLOW);
    TEST_ASSERT_TRUE(fb.pixel(1, 22));
    TEST_ASSERT_TRUE(fb.pixel(23, 22));
    TEST_ASSERT_TRUE(fb.pixel(12, 33));
    TEST_ASSERT_TRUE(fb.pixel(24, 33));
    TEST_ASSERT_FALSE(fb.pixel(25, 33));
    TEST_ASSERT_FALSE(fb.pixel(24, 32));
    TEST_ASSERT_TRUE(fb.pixel(79, 32));
    TEST_ASSERT_TRUE(rowLit(fb, 37, 56, 66));  // 87% of 13 pixels: 11
    TEST_ASSERT_FALSE(fb.pixel(67, 37));
    assertTextAt(fb, 4, 48, "off");
    assertTextAt(fb, 55, 48, "87%");
    assertTextAt(fb, 103, 48, "124W");
    assertTextAt(fb, 0, 56, "from battery");
    assertTextRightAt(fb, 126, 56, "RT 18:32");
}

static void addExchange(DisplayState& s, uint8_t peer, const char* request, const char* reply) {
    for (uint8_t i = DISPLAY_NUT_LOG - 1; i > 0; i--) s.sys.nut_log[i] = s.sys.nut_log[i - 1];
    s.sys.nut_log[0].peer = peer;
    strcpy(s.sys.nut_log[0].request, request);
    strcpy(s.sys.nut_log[0].reply, reply);
    if (s.sys.nut_log_count < DISPLAY_NUT_LOG) s.sys.nut_log_count++;
}

// Request and reply lines, oldest first, the newest line typed over one second
void test_nut_terminal_lines(void) {
    DisplayState s = sample();
    addExchange(s, 20, "GET VAR ups.status", "OL");
    addExchange(s, 31, "GET VAR battery.charge.low", "20");
    addExchange(s, 45, "GET VAR ups.load", "17");
    ScreenContext c = context();
    c.terminal_at_ms = 1000;
    c.now_ms = 3000;
    render(Screen::ONLINE, s, c, DisplayPage::TERMINAL);
    assertTextAt(fb, 0, 14, "20>GET VAR ups.status");
    assertTextAt(fb, 0, 22, "  < OL");
    assertTextAt(fb, 0, 30, "31>GET VAR battery.ch");  // cut at 21 characters
    assertTextAt(fb, 0, 46, "45>GET VAR ups.load");
    assertTextAt(fb, 0, 54, "  < 17");
    for (int16_t y = 54; y < 61; y++) TEST_ASSERT_TRUE(rowLit(fb, y, 36, 40));  // cursor, as the mockup
    // The newest exchange is typed over one second, request then reply (25 characters).
    // Half a second after it came: 12 characters of the request, no reply yet; cursor off
    c.now_ms = 1500;
    render(Screen::ONLINE, s, c, DisplayPage::TERMINAL);
    assertTextAt(fb, 0, 46, "45>GET VAR u");
    TEST_ASSERT_TRUE(regionDark(fb, 72, 46, 126, 62));
    // A quarter of a second: 6 characters, the cursor right after them
    c.now_ms = 1250;
    render(Screen::ONLINE, s, c, DisplayPage::TERMINAL);
    assertTextAt(fb, 0, 46, "45>GET");
    for (int16_t y = 46; y < 53; y++) TEST_ASSERT_TRUE(rowLit(fb, y, 36, 40));
    TEST_ASSERT_TRUE(regionDark(fb, 41, 46, 126, 62));
    // 0.9 s: the whole request and 3 characters of the reply
    c.now_ms = 1900;
    render(Screen::ONLINE, s, c, DisplayPage::TERMINAL);
    assertTextAt(fb, 0, 46, "45>GET VAR ups.load");
    assertTextAt(fb, 0, 54, "  <");
}

void test_nut_terminal_without_traffic(void) {
    ScreenContext c = context();
    c.now_ms = 0;
    render(Screen::ONLINE, sample(), c, DisplayPage::TERMINAL);
    TEST_ASSERT_TRUE(regionDark(fb, 6, 13, 126, 62));
    for (int16_t y = 14; y < 21; y++) TEST_ASSERT_TRUE(rowLit(fb, y, 0, 4));  // cursor alone
}

// Cells of 2x2 pixels from row 13
void test_game_of_life_draws_cells(void) {
    LifeGrid g;
    g.set(0, 0);
    g.set(62, 24);
    ScreenContext c = context();
    c.life = &g;
    render(Screen::ONLINE, sample(), c, DisplayPage::LIFE);
    TEST_ASSERT_TRUE(rowLit(fb, 13, 0, 1));
    TEST_ASSERT_TRUE(rowLit(fb, 14, 0, 1));
    TEST_ASSERT_FALSE(fb.pixel(2, 13));
    TEST_ASSERT_TRUE(rowLit(fb, 61, 124, 125));
    TEST_ASSERT_TRUE(rowLit(fb, 62, 124, 125));
    TEST_ASSERT_TRUE(regionDark(fb, 3, 12, 123, 60));
}

// ---- Game of Life ----

void test_life_blinker_oscillates(void) {
    LifeGrid g;
    g.set(10, 10);
    g.set(11, 10);
    g.set(12, 10);
    g.step();
    TEST_ASSERT_EQUAL_UINT16(3, g.population());
    TEST_ASSERT_TRUE(g.alive(11, 9));
    TEST_ASSERT_TRUE(g.alive(11, 11));
    TEST_ASSERT_FALSE(g.alive(10, 10));
    TEST_ASSERT_EQUAL_UINT32(1, g.generation());
}

void test_life_wraps_at_the_edges(void) {
    LifeGrid g;
    g.set(62, 0);
    g.set(0, 0);
    g.set(1, 0);
    g.step();
    TEST_ASSERT_TRUE(g.alive(0, 24));
    TEST_ASSERT_TRUE(g.alive(0, 0));
    TEST_ASSERT_TRUE(g.alive(0, 1));
    TEST_ASSERT_EQUAL_UINT16(3, g.population());
}

void test_life_seed_fills_about_a_fifth(void) {
    LifeGrid a;
    LifeGrid b;
    a.seed(1250);
    b.seed(1250);
    const uint16_t cells = LifeGrid::WIDTH * LifeGrid::HEIGHT;
    TEST_ASSERT_TRUE(a.population() > cells / 7);
    TEST_ASSERT_TRUE(a.population() < cells * 3 / 10);
    TEST_ASSERT_TRUE(a == b);
    TEST_ASSERT_EQUAL_UINT32(0, a.generation());
}

// One generation, then the gliders of the load; a grid that dies out is seeded again
void test_life_advance_adds_gliders_and_reseeds(void) {
    LifeGrid g;
    g.seed(7);
    const uint16_t before = g.population();
    LifeGrid plain = g;
    plain.step();
    g.advance(0);
    TEST_ASSERT_TRUE(g == plain);
    LifeGrid empty;
    empty.advance(0);
    TEST_ASSERT_TRUE(empty.population() >= LifeGrid::MIN_POPULATION);
    TEST_ASSERT_TRUE(before > 0);
    LifeGrid one;
    one.addGliders(1);
    TEST_ASSERT_EQUAL_UINT16(5, one.population());
}

static ScreenContext pageContext(uint8_t number, uint8_t count) {
    ScreenContext c = context();
    c.page_number = number;
    c.page_count = count;
    return c;
}

// Plot column x from row a to row b, both included
static bool columnLit(int16_t x, int16_t a, int16_t b) {
    for (int16_t y = a; y <= b; y++)
        if (!fb.pixel(x, y)) return false;
    return true;
}

void test_network_page(void) {
    Trend rssi(87);
    rssi.add(-70);
    rssi.add(-60);
    rssi.add(-58);
    ScreenContext c = pageContext(2, 4);
    c.rssi = &rssi;
    render(Screen::ONLINE, sample(), c, DisplayPage::NETWORK);
    assertTextAt(fb, 1, 2, "OL");
    assertTextAt(fb, 49, 2, "14:27");
    assertTextAt(fb, 0, 14, "SSID Maison");
    assertTextRightAt(fb, 126, 14, "ch 6");
    assertTextAt(fb, 0, 22, "IP   192.168.1.39");
    assertTextAt(fb, 0, 30, "GW   192.168.1.1");
    // RSSI of the last 15 minutes in columns 0-86, rows 39-45, newest at 86
    assertTextRightAt(fb, 126, 38, "-58dBm");
    TEST_ASSERT_TRUE(fb.pixel(84, 45));
    TEST_ASSERT_TRUE(columnLit(85, 40, 45));
    TEST_ASSERT_TRUE(columnLit(86, 39, 40));
    TEST_ASSERT_TRUE(regionDark(fb, 0, 39, 83, 45));
    assertTextAt(fb, 0, 47, "MAC 34:85:18:9C:4E:21");
    assertTextAt(fb, 0, 55, "NUT 2 clients");
    assertTextRightAt(fb, 126, 55, "2/4");
}

// A long SSID stops one column before the channel
void test_network_page_cuts_a_long_ssid(void) {
    DisplayState s = sample();
    strcpy(s.net.ssid, "MaisonDuVoisinAuBout");
    s.net.channel = 11;
    render(Screen::ONLINE, s, pageContext(2, 4), DisplayPage::NETWORK);
    assertTextAt(fb, 0, 14, "SSID MaisonDuVoi");
    assertTextRightAt(fb, 126, 14, "ch 11");
    TEST_ASSERT_TRUE(regionDark(fb, 95, 14, 97, 21));
}

static void addSession(DisplayState& s, uint8_t i, const char* peer, uint32_t age_s) {
    strcpy(s.sys.nut_sessions[i].peer, peer);
    s.sys.nut_sessions[i].age_s = age_s;
}

static DisplayState nutSample() {
    DisplayState s = sample();
    s.sys.nut_clients = 3;
    addSession(s, 0, "192.168.1.20", 2 * 3600 + 14 * 60 + 5);
    addSession(s, 1, "192.168.1.31", 17 * 60 + 42);
    addSession(s, 2, "192.168.1.45", 8);
    s.sys.nut_requests = 48213;
    s.sys.nut_port = 3493;
    return s;
}

void test_nut_page(void) {
    Trend rate(87);
    rate.add(12);
    rate.add(24);
    ScreenContext c = pageContext(3, 4);
    c.nut_rate = &rate;
    render(Screen::ONLINE, nutSample(), c, DisplayPage::NUT);
    assertTextAt(fb, 1, 2, "OL");
    // One line per session: peer and session time, mm:ss under one hour
    assertTextAt(fb, 0, 14, "192.168.1.20");
    assertTextRightAt(fb, 126, 14, "2h14");
    assertTextAt(fb, 0, 22, "192.168.1.31");
    assertTextRightAt(fb, 126, 22, "17:42");
    assertTextAt(fb, 0, 30, "192.168.1.45");
    assertTextRightAt(fb, 126, 30, "00:08");
    // Requests per minute of the last 15 minutes
    assertTextRightAt(fb, 126, 38, "24/min");
    TEST_ASSERT_TRUE(fb.pixel(85, 45));
    TEST_ASSERT_TRUE(columnLit(86, 39, 45));
    TEST_ASSERT_TRUE(regionDark(fb, 0, 39, 84, 45));
    assertTextAt(fb, 0, 47, "req total 48213");
    assertTextAt(fb, 0, 55, "NUT :3493");
    assertTextRightAt(fb, 126, 55, "3/4");
}

void test_nut_page_folds_extra_sessions(void) {
    DisplayState s = nutSample();
    s.sys.nut_clients = 5;
    render(Screen::ONLINE, s, pageContext(3, 4), DisplayPage::NUT);
    assertTextAt(fb, 0, 14, "192.168.1.20");
    assertTextAt(fb, 0, 22, "192.168.1.31");
    assertTextAt(fb, 0, 30, "+3 more");
    TEST_ASSERT_TRUE(regionDark(fb, 90, 30, 126, 37));
}

void test_nut_page_without_clients_or_requests(void) {
    DisplayState s = nutSample();
    s.sys.nut_clients = 0;
    render(Screen::ONLINE, s, pageContext(3, 4), DisplayPage::NUT);
    assertTextAt(fb, 0, 14, "no clients");
    TEST_ASSERT_TRUE(regionDark(fb, 0, 22, 126, 37));
    assertTextRightAt(fb, 126, 38, "--/min");
    TEST_ASSERT_TRUE(regionDark(fb, 0, 39, 86, 45));
}

void test_system_page(void) {
    Trend temp(69);
    temp.add(45);
    temp.add(47);
    ScreenContext c = pageContext(4, 4);
    c.temp = &temp;
    render(Screen::ONLINE, sample(), c, DisplayPage::SYSTEM);
    // Uptime: days in small seven segments, then the time of the day
    FrameBuffer days;
    days.segmentText(0, 14, "12", FrameBuffer::SEG_SMALL);
    for (int16_t y = 14; y < 32; y++)
        for (int16_t x = 0; x < 24; x++) TEST_ASSERT_EQUAL(days.pixel(x, y), fb.pixel(x, y));
    assertTextAt(fb, 27, 25, "d");
    assertTextAt(fb, 0, 35, "04:17:05");
    // Chip temperature of the last 70 minutes in columns 58-126, rows 24-39, span 4 C or more
    assertTextRightAt(fb, 126, 14, "CPU 47C");
    TEST_ASSERT_TRUE(fb.pixel(125, 35));
    TEST_ASSERT_TRUE(columnLit(126, 28, 35));
    TEST_ASSERT_TRUE(regionDark(fb, 58, 24, 124, 39));
    assertTextAt(fb, 0, 45, "FW 1.22.0");
    assertTextRightAt(fb, 126, 45, "heap 182k");
    assertTextAt(fb, 0, 55, "Ellipse PRO 1600");  // model truncated to 16 characters
    assertTextRightAt(fb, 126, 55, "4/4");
}

void test_page_on_battery_keeps_inverted_header(void) {
    DisplayState s = sample();
    strcpy(s.ups.status, "OB DISCHRG");
    render(Screen::ON_BATTERY, s, context(), DisplayPage::NETWORK);
    assertTextAt(fb, 1, 2, "OB DISCHRG", Ink::OFF);
    assertTextAt(fb, 0, 14, "SSID Maison");
}

// ---- page number badge ----

// The full pages have no room for n/N: an inverted badge shows it for 2 s after a page change
void test_full_pages_show_the_page_badge(void) {
    const DisplayPage pages[] = {DisplayPage::VU, DisplayPage::FLOW, DisplayPage::TERMINAL, DisplayPage::LIFE};
    for (DisplayPage page : pages) {
        ScreenContext c = context();
        c.page_number = 5;
        c.page_count = 8;
        c.page_badge = true;
        render(Screen::ONLINE, sample(), c, page);
        // Box x 126-w-3..126, rows 54-62 (column 127 stays free for the pixel shift)
        const int16_t w = FrameBuffer::textWidth("5/8");
        for (int16_t x = 126 - w - 3; x <= 126; x++) {
            TEST_ASSERT_TRUE(fb.pixel(x, 54));
            TEST_ASSERT_TRUE(fb.pixel(x, 62));
        }
        for (int16_t y = 54; y <= 62; y++) TEST_ASSERT_FALSE(fb.pixel(127, y));
        assertTextAt(fb, 126 - w, 55, "5/8", Ink::OFF);
    }
}

void test_page_badge_only_when_asked_and_not_on_numbered_pages(void) {
    ScreenContext c = context();
    c.page_number = 5;
    c.page_count = 8;
    c.page_badge = false;
    render(Screen::ONLINE, sample(), c, DisplayPage::LIFE);
    const int16_t w = FrameBuffer::textWidth("5/8");
    bool box = true;
    for (int16_t x = 126 - w - 3; x <= 126; x++) box = box && fb.pixel(x, 54);
    TEST_ASSERT_FALSE(box);
    // The NUT page keeps its own number in the footer
    c.page_number = 3;
    c.page_badge = true;
    render(Screen::ONLINE, sample(), c, DisplayPage::NUT);
    assertTextAt(fb, 127 - FrameBuffer::textWidth("3/8"), 55, "3/8");
    TEST_ASSERT_FALSE(fb.pixel(126 - FrameBuffer::textWidth("3/8") - 3, 54));
}

// ---- admin access QR code ----

void test_admin_qr_draws_2x2_modules_and_the_right_column(void) {
    QrCode qr;
    TEST_ASSERT_TRUE(qr.encode("HTTP://192.168.1.39/Q/ABCDEFGHJKMN"));
    fb.clear();
    fb.fillRect(0, 0, 128, 64);  // the screen is cleared first
    ScreenRenderer::drawAdminQr(fb, qr, 42);
    char msg[48];
    for (uint8_t y = 0; y < QrCode::SIZE; y++) {
        for (uint8_t x = 0; x < QrCode::SIZE; x++) {
            for (uint8_t d = 0; d < 4; d++) {
                snprintf(msg, sizeof(msg), "module %u,%u", x, y);
                TEST_ASSERT_EQUAL_MESSAGE(qr.module(x, y), fb.pixel(4 + 2 * x + d % 2, 7 + 2 * y + d / 2), msg);
            }
        }
    }
    // Dark quiet zone around the code
    for (int16_t x = 0; x < 58; x++) {
        TEST_ASSERT_FALSE(fb.pixel(x, 6));
        TEST_ASSERT_FALSE(fb.pixel(x, 57));
    }
    for (int16_t y = 0; y < 64; y++) {
        TEST_ASSERT_FALSE(fb.pixel(3, y));
        TEST_ASSERT_FALSE(fb.pixel(54, y));
    }
    assertTextAt(fb, 62, 3, "ADMIN");
    assertTextAt(fb, 62, 12, "scan me");
    assertTextAt(fb, 62, 47, "one use");
    assertTextAt(fb, 62, 56, "2 min");
    FrameBuffer ref;
    ref.segmentText(62, 25, "0:42", FrameBuffer::SEG_SMALL);
    for (int16_t y = 25; y < 43; y++) {
        for (int16_t x = 62; x < 128; x++) TEST_ASSERT_EQUAL(ref.pixel(x, y), fb.pixel(x, y));
    }
}

void test_admin_opened_names_the_client(void) {
    fb.clear();
    fb.fillRect(0, 0, 128, 64);
    ScreenRenderer::drawAdminOpened(fb, "192.168.1.20");
    assertTextAt(fb, 1, 2, "ADMIN OPENED");
    for (int16_t x = 0; x < 128; x++) TEST_ASSERT_TRUE(fb.pixel(x, 11));
    assertTextAt(fb, 0, 20, "from 192.168.1.20");
    assertTextAt(fb, 0, 32, "session as admin");
    assertTextAt(fb, 0, 44, "link now used up");
    TEST_ASSERT_FALSE(fb.pixel(127, 63));
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_selector_priority_order);
    RUN_TEST(test_selector_disconnected_ups_is_data_stale);
    RUN_TEST(test_selector_matches_whole_status_tokens);
    RUN_TEST(test_selector_wifi_lost_stays_on_main_screen);
    RUN_TEST(test_alert_screens_and_pages);
    RUN_TEST(test_history_empty_has_no_samples);
    RUN_TEST(test_trend_keeps_its_size_and_the_newest_sample);
    RUN_TEST(test_trend_plots_negative_values);
    RUN_TEST(test_history_flat_window_draws_the_middle_row_from_the_right);
    RUN_TEST(test_history_autoscales_min_and_max);
    RUN_TEST(test_history_small_changes_use_a_span_of_20);
    RUN_TEST(test_history_keeps_the_last_127_samples);
    RUN_TEST(test_history_falls_back_to_load_and_restarts_on_source_change);
    RUN_TEST(test_header_on_mains);
    RUN_TEST(test_header_weak_signal_shows_dots_for_unlit_bars);
    RUN_TEST(test_header_separator_moves_at_each_read);
    RUN_TEST(test_header_clock_needs_the_time_and_room);
    RUN_TEST(test_header_wifi_lost_draws_cross);
    RUN_TEST(test_zero_retry_counts_are_left_out);
    RUN_TEST(test_header_beeper_disabled_is_struck_and_unknown_hidden);
    RUN_TEST(test_main_on_mains_layout);
    RUN_TEST(test_main_runtime_over_one_hour_and_unknown_values);
    RUN_TEST(test_main_charging_golden_battery_with_bolt);
    RUN_TEST(test_main_charging_fill_grows_one_step_per_second);
    RUN_TEST(test_main_draws_power_history_band);
    RUN_TEST(test_main_history_target_alone);
    RUN_TEST(test_main_empty_history_draws_plain_line);
    RUN_TEST(test_night_clock_replaces_the_main_screen);
    RUN_TEST(test_night_clock_jumps_every_minute);
    RUN_TEST(test_night_clock_jumps_far_and_visits_every_place);
    RUN_TEST(test_night_clock_without_time_or_values);
    RUN_TEST(test_night_clock_leaves_pages_and_alerts_alone);
    RUN_TEST(test_on_battery_layout);
    RUN_TEST(test_on_battery_unknown_runtime_shows_dashes);
    RUN_TEST(test_low_battery_band_blinks_at_1_hz);
    RUN_TEST(test_data_stale_layout_and_moving_socket);
    RUN_TEST(test_setup_ap_layout);
    RUN_TEST(test_ota_layout);
    RUN_TEST(test_ota_without_new_version);
    RUN_TEST(test_vu_meter_layout);
    RUN_TEST(test_vu_meter_nominal_scale_and_unknown_power);
    RUN_TEST(test_energy_flow_on_mains);
    RUN_TEST(test_energy_flow_on_battery);
    RUN_TEST(test_nut_terminal_lines);
    RUN_TEST(test_nut_terminal_without_traffic);
    RUN_TEST(test_game_of_life_draws_cells);
    RUN_TEST(test_life_blinker_oscillates);
    RUN_TEST(test_life_wraps_at_the_edges);
    RUN_TEST(test_life_seed_fills_about_a_fifth);
    RUN_TEST(test_life_advance_adds_gliders_and_reseeds);
    RUN_TEST(test_boot_splash_shows_the_logo);
    RUN_TEST(test_boot_console_types_the_first_line);
    RUN_TEST(test_boot_console_full_sequence);
    RUN_TEST(test_boot_console_skips_missing_lines);
    RUN_TEST(test_network_page);
    RUN_TEST(test_network_page_cuts_a_long_ssid);
    RUN_TEST(test_nut_page);
    RUN_TEST(test_nut_page_folds_extra_sessions);
    RUN_TEST(test_nut_page_without_clients_or_requests);
    RUN_TEST(test_system_page);
    RUN_TEST(test_page_on_battery_keeps_inverted_header);
    RUN_TEST(test_full_pages_show_the_page_badge);
    RUN_TEST(test_page_badge_only_when_asked_and_not_on_numbered_pages);
    RUN_TEST(test_admin_qr_draws_2x2_modules_and_the_right_column);
    RUN_TEST(test_admin_opened_names_the_client);
    return UNITY_END();
}
