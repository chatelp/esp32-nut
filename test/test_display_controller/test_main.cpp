#include <unity.h>
#include <stdio.h>
#include <string.h>
#include "ButtonLogic.h"
#include "BootConsole.h"
#include "DisplayController.h"
#include "ScreenRenderer.h"
#include "QrCode.h"
#include "AdminLinkPort.h"

// BOOT button, pages, night mode, auto-off, pixel shift, countdown and history of the status
// display (docs/fork/oled-display.md, "Screen selection and refresh", "BOOT button",
// "Burn-in protection", "Power history")

static const uint32_t TICK = 50;  // the adapter calls update() about every 50 ms

static DisplayController ctl;
static uint32_t now;

static DisplayOptions options(bool pixel_shift = false, uint8_t auto_off_min = 0) {
    DisplayOptions o;
    o.pixel_shift = pixel_shift;
    o.auto_off_min = auto_off_min;
    o.history = true;
    o.button = true;
    return o;
}

void setUp(void) {
    ctl = DisplayController();
    ctl.configure(options());
    now = 1000;
}
void tearDown(void) {}

static DisplayState online() {
    DisplayState s = {};
    s.ups.connected = true;
    strcpy(s.ups.status, "OL");
    s.ups.charge = 100;
    s.ups.runtime_s = 1250;
    s.ups.realpower_w = 112;
    s.ups.load_pct = 17;
    s.ups.output_v = 230;
    s.ups.beeper = DisplayBeeper::ON;
    s.net.sta_up = true;
    strcpy(s.net.ip, "192.168.1.39");
    s.net.rssi_dbm = -58;
    s.sys.nut_clients = 2;
    s.sys.boot_usb = BootStep::DONE;
    s.sys.boot_wifi = BootStep::DONE;
    s.sys.boot_nut = BootStep::DONE;
    strcpy(s.sys.version, "1.22.0");
    return s;
}

static DisplayState onBattery() {
    DisplayState s = online();
    strcpy(s.ups.status, "OB DISCHRG");
    s.ups.runtime_s = 1112;
    return s;
}

static void runFor(const DisplayState& s, uint32_t ms, bool pressed = false) {
    for (uint32_t t = 0; t < ms; t += TICK) {
        now += TICK;
        ctl.update(s, pressed, now);
    }
}

static void shortPress(const DisplayState& s) {
    runFor(s, 200, true);
    runFor(s, 100, false);
}

static void longPress(const DisplayState& s) {
    runFor(s, 2100, true);
    runFor(s, 100, false);
}

static FrameBuffer expected(Screen screen, const DisplayState& s, const ScreenContext& c,
                            DisplayPage page = DisplayPage::MAIN) {
    FrameBuffer f;
    ScreenRenderer::render(f, screen, page, s, c);
    return f;
}

// ---- button ----

void test_button_short_press_fires_on_release(void) {
    ButtonLogic b;
    TEST_ASSERT_EQUAL(ButtonEvent::NONE, b.update(true, 0));
    TEST_ASSERT_EQUAL(ButtonEvent::NONE, b.update(true, 50));
    TEST_ASSERT_EQUAL(ButtonEvent::NONE, b.update(true, 300));
    TEST_ASSERT_EQUAL(ButtonEvent::NONE, b.update(false, 350));
    TEST_ASSERT_EQUAL(ButtonEvent::SHORT, b.update(false, 400));
    TEST_ASSERT_EQUAL(ButtonEvent::NONE, b.update(false, 450));
}

void test_button_ignores_bounces_shorter_than_debounce(void) {
    ButtonLogic b;
    TEST_ASSERT_EQUAL(ButtonEvent::NONE, b.update(true, 0));
    TEST_ASSERT_EQUAL(ButtonEvent::NONE, b.update(false, 10));
    TEST_ASSERT_EQUAL(ButtonEvent::NONE, b.update(true, 20));
    TEST_ASSERT_EQUAL(ButtonEvent::NONE, b.update(false, 25));
    TEST_ASSERT_EQUAL(ButtonEvent::NONE, b.update(false, 100));
    TEST_ASSERT_EQUAL(ButtonEvent::NONE, b.update(false, 200));
}

void test_button_long_press_fires_once_while_held(void) {
    ButtonLogic b;
    ButtonEvent seen = ButtonEvent::NONE;
    uint32_t t = 0;
    for (; t < 1950; t += 50) TEST_ASSERT_EQUAL(ButtonEvent::NONE, b.update(true, t));
    for (; t <= 2100 && seen == ButtonEvent::NONE; t += 50) seen = b.update(true, t);
    TEST_ASSERT_EQUAL(ButtonEvent::LONG, seen);
    for (; t < 4000; t += 50) TEST_ASSERT_EQUAL(ButtonEvent::NONE, b.update(true, t));
    TEST_ASSERT_EQUAL(ButtonEvent::NONE, b.update(false, t));
    TEST_ASSERT_EQUAL(ButtonEvent::NONE, b.update(false, t + 50));
}

void test_button_survives_millis_wrap(void) {
    ButtonLogic b;
    const uint32_t start = 0xFFFFFFFFu - 60;
    TEST_ASSERT_EQUAL(ButtonEvent::NONE, b.update(true, start));
    TEST_ASSERT_EQUAL(ButtonEvent::NONE, b.update(true, start + 50));
    TEST_ASSERT_EQUAL(ButtonEvent::NONE, b.update(false, start + 200));
    TEST_ASSERT_EQUAL(ButtonEvent::SHORT, b.update(false, start + 250));
}

// The double press of the admin QR code: a single press waits for the window of the second one
void test_button_double_press_delays_the_short_press(void) {
    ButtonLogic b;
    b.setDoublePress(true);
    TEST_ASSERT_EQUAL(ButtonEvent::NONE, b.update(true, 0));
    TEST_ASSERT_EQUAL(ButtonEvent::NONE, b.update(true, 100));
    TEST_ASSERT_EQUAL(ButtonEvent::NONE, b.update(false, 150));
    TEST_ASSERT_EQUAL(ButtonEvent::NONE, b.update(false, 200));   // released at 150
    TEST_ASSERT_EQUAL(ButtonEvent::NONE, b.update(false, 500));
    TEST_ASSERT_EQUAL(ButtonEvent::SHORT, b.update(false, 550));  // 400 ms after the release
    TEST_ASSERT_EQUAL(ButtonEvent::NONE, b.update(false, 600));
}

void test_button_second_press_in_the_window_is_a_double(void) {
    ButtonLogic b;
    b.setDoublePress(true);
    ButtonEvent seen = ButtonEvent::NONE;
    const bool level[] = {true, true, false, false, false, true, true, true, false, false, false};
    for (uint32_t i = 0; i < sizeof(level); i++) {
        const ButtonEvent e = b.update(level[i], i * 50);
        if (e != ButtonEvent::NONE) {
            TEST_ASSERT_EQUAL(ButtonEvent::NONE, seen);  // one event only
            seen = e;
        }
    }
    TEST_ASSERT_EQUAL(ButtonEvent::DOUBLE, seen);
    for (uint32_t t = 600; t < 1500; t += 50) TEST_ASSERT_EQUAL(ButtonEvent::NONE, b.update(false, t));
}

// The frame write blocks the loop for tens of ms, so the adapter samples the button in a task
// and passes each level change with its time: a gap between two quick presses that no regular
// update() saw still counts
void test_button_edges_between_updates_give_a_double_press(void) {
    ButtonLogic b;
    b.setDoublePress(true);
    b.edge(true, 0);
    b.edge(false, 90);
    b.edge(true, 180);
    b.edge(false, 270);
    ButtonEvent seen = ButtonEvent::NONE;
    for (uint32_t t = 300; t < 1500; t += 250) {
        const ButtonEvent e = b.update(false, t);
        if (e != ButtonEvent::NONE) {
            TEST_ASSERT_EQUAL(ButtonEvent::NONE, seen);  // one event only
            seen = e;
        }
    }
    TEST_ASSERT_EQUAL(ButtonEvent::DOUBLE, seen);
}

void test_button_edges_keep_the_debounce(void) {
    ButtonLogic b;
    b.edge(true, 0);
    b.edge(false, 5);   // bounce
    b.edge(true, 10);
    b.edge(false, 120);
    TEST_ASSERT_EQUAL(ButtonEvent::SHORT, b.update(false, 400));
    b.edge(true, 500);
    b.edge(false, 510);  // shorter than the debounce: no press
    TEST_ASSERT_EQUAL(ButtonEvent::NONE, b.update(false, 800));
}

void test_button_long_second_press_is_a_long_press(void) {
    ButtonLogic b;
    b.setDoublePress(true);
    b.update(true, 0);
    b.update(true, 100);
    b.update(false, 150);
    b.update(false, 200);
    ButtonEvent seen = ButtonEvent::NONE;
    for (uint32_t t = 300; t < 2500 && seen == ButtonEvent::NONE; t += 50) seen = b.update(true, t);
    TEST_ASSERT_EQUAL(ButtonEvent::LONG, seen);
    for (uint32_t t = 2500; t < 3500; t += 50) TEST_ASSERT_EQUAL(ButtonEvent::NONE, b.update(false, t));
}

// ---- pages ----

void test_short_press_cycles_pages(void) {
    const DisplayState s = online();
    runFor(s, 100);
    TEST_ASSERT_EQUAL(DisplayPage::MAIN, ctl.page());
    shortPress(s);
    TEST_ASSERT_EQUAL(DisplayPage::NETWORK, ctl.page());
    shortPress(s);
    TEST_ASSERT_EQUAL(DisplayPage::NUT, ctl.page());
    shortPress(s);
    TEST_ASSERT_EQUAL(DisplayPage::SYSTEM, ctl.page());
    shortPress(s);
    TEST_ASSERT_EQUAL(DisplayPage::VU, ctl.page());
    shortPress(s);
    TEST_ASSERT_EQUAL(DisplayPage::FLOW, ctl.page());
    shortPress(s);
    TEST_ASSERT_EQUAL(DisplayPage::TERMINAL, ctl.page());
    shortPress(s);
    TEST_ASSERT_EQUAL(DisplayPage::LIFE, ctl.page());
    shortPress(s);
    TEST_ASSERT_EQUAL(DisplayPage::MAIN, ctl.page());
}

// The four geek screens off, as before they existed
static DisplayOptions firstPages() {
    DisplayOptions o = options();
    o.page_vu = false;
    o.page_flow = false;
    o.page_terminal = false;
    o.page_life = false;
    return o;
}

// The page number n/N counts the main screen and the enabled pages only
static bool footerShows(const char* number) {
    FrameBuffer f;
    f.textRight(126, 55, number);
    for (int16_t y = 55; y < 63; y++)
        for (int16_t x = 96; x < 127; x++)
            if (f.pixel(x, y) != ctl.frame().pixel(x, y)) return false;
    return true;
}

void test_disabled_pages_are_skipped(void) {
    DisplayOptions o = firstPages();
    o.page_nut = false;
    ctl.configure(o);
    const DisplayState s = online();
    runFor(s, 100);
    shortPress(s);
    TEST_ASSERT_EQUAL(DisplayPage::NETWORK, ctl.page());
    TEST_ASSERT_TRUE(footerShows("2/3"));
    shortPress(s);
    TEST_ASSERT_EQUAL(DisplayPage::SYSTEM, ctl.page());
    TEST_ASSERT_TRUE(footerShows("3/3"));
    shortPress(s);
    TEST_ASSERT_EQUAL(DisplayPage::MAIN, ctl.page());
}

void test_no_enabled_page_keeps_the_main_screen(void) {
    DisplayOptions o = firstPages();
    o.page_network = false;
    o.page_nut = false;
    o.page_system = false;
    ctl.configure(o);
    const DisplayState s = online();
    runFor(s, 100);
    shortPress(s);
    TEST_ASSERT_EQUAL(DisplayPage::MAIN, ctl.page());
}

void test_page_returns_to_main_after_5_min(void) {
    DisplayOptions o = options();
    o.page_return = PageReturn::AFTER_5_MIN;
    ctl.configure(o);
    const DisplayState s = online();
    runFor(s, 100);
    shortPress(s);
    runFor(s, 299000);
    TEST_ASSERT_EQUAL(DisplayPage::NETWORK, ctl.page());
    runFor(s, 1000);
    TEST_ASSERT_EQUAL(DisplayPage::MAIN, ctl.page());
}

void test_page_stays_until_the_next_press(void) {
    DisplayOptions o = options();
    o.page_return = PageReturn::STAY;
    ctl.configure(o);
    const DisplayState s = online();
    runFor(s, 100);
    shortPress(s);
    runFor(s, 3600000);
    TEST_ASSERT_EQUAL(DisplayPage::NETWORK, ctl.page());
    shortPress(s);
    TEST_ASSERT_EQUAL(DisplayPage::NUT, ctl.page());
}

// After a press the carousel shows each enabled screen, main included, for 10 s in turn
void test_carousel_cycles_every_10_s(void) {
    DisplayOptions o = firstPages();
    o.page_return = PageReturn::CAROUSEL;
    o.page_system = false;
    ctl.configure(o);
    DisplayState s = online();
    runFor(s, 100);
    runFor(s, 30000);
    TEST_ASSERT_EQUAL(DisplayPage::MAIN, ctl.page());  // no carousel before a press
    shortPress(s);
    TEST_ASSERT_EQUAL(DisplayPage::NETWORK, ctl.page());
    runFor(s, 9900);
    TEST_ASSERT_EQUAL(DisplayPage::NETWORK, ctl.page());
    runFor(s, 100);
    TEST_ASSERT_EQUAL(DisplayPage::NUT, ctl.page());
    runFor(s, 10000);
    TEST_ASSERT_EQUAL(DisplayPage::MAIN, ctl.page());
    runFor(s, 10000);
    TEST_ASSERT_EQUAL(DisplayPage::NETWORK, ctl.page());
    // A new ups.status returns to main and stops the carousel
    strcpy(s.ups.status, "OL CHRG");
    runFor(s, 50);
    runFor(s, 30000);
    TEST_ASSERT_EQUAL(DisplayPage::MAIN, ctl.page());
}

// Text drawn at x, y in the frame, compared over its cells
static bool textShows(int16_t x, int16_t y, const char* text) {
    FrameBuffer f;
    f.text(x, y, text);
    const int16_t w = FrameBuffer::textWidth(text);
    for (int16_t j = y; j < y + 8 && j < 64; j++)
        for (int16_t i = x; i < x + w + 1 && i < 128; i++)
            if (f.pixel(i, j) != ctl.frame().pixel(i, j)) return false;
    return true;
}

static void pressTo(const DisplayState& s, DisplayPage page) {
    for (uint8_t i = 0; i < 8 && ctl.page() != page; i++) shortPress(s);
    TEST_ASSERT_EQUAL(page, ctl.page());
}

// ---- geek screens ----

// The VU meter shows the highest power of the last minute, read every second
void test_vu_peak_of_the_last_minute(void) {
    DisplayOptions o = options();
    o.page_return = PageReturn::STAY;
    ctl.configure(o);
    DisplayState s = online();
    s.ups.realpower_w = 100;
    runFor(s, 30000);
    s.ups.realpower_w = 300;
    runFor(s, 1000);
    s.ups.realpower_w = 120;
    runFor(s, 1000);
    pressTo(s, DisplayPage::VU);
    runFor(s, 2000);  // the page number badge covers the peak for 2 s
    TEST_ASSERT_TRUE(textShows(0, 56, "120W"));
    TEST_ASSERT_TRUE(textShows(92, 56, "pk 300"));
    runFor(s, 59000);
    TEST_ASSERT_TRUE(textShows(92, 56, "pk 120"));
}

// The newest NUT exchange is typed from the moment it is seen
void test_terminal_types_a_new_exchange(void) {
    DisplayOptions o = options();
    o.page_return = PageReturn::STAY;
    ctl.configure(o);
    DisplayState s = online();
    runFor(s, 100);
    pressTo(s, DisplayPage::TERMINAL);
    s.sys.nut_log[0].peer = 20;
    strcpy(s.sys.nut_log[0].request, "GET VAR ups.load");
    strcpy(s.sys.nut_log[0].reply, "17");
    s.sys.nut_log_count = 1;
    s.sys.nut_log_seq = 1;
    runFor(s, 2000);
    TEST_ASSERT_TRUE(textShows(0, 22, "  < 17"));
    s.sys.nut_log[0].peer = 31;
    strcpy(s.sys.nut_log[0].reply, "OL");
    s.sys.nut_log_seq = 2;
    runFor(s, 50);
    TEST_ASSERT_TRUE(textShows(0, 22, "      "));  // one blank typed
    TEST_ASSERT_FALSE(textShows(0, 22, "  < OL"));
    runFor(s, 1000);
    TEST_ASSERT_TRUE(textShows(0, 22, "  < OL"));
}

// One generation every half second while the Game of Life shows; a new ups.status seeds anew
void test_life_runs_while_shown(void) {
    DisplayOptions o = options();
    o.page_return = PageReturn::STAY;
    ctl.configure(o);
    DisplayState s = online();
    runFor(s, 100);
    runFor(s, 5000);
    TEST_ASSERT_EQUAL_UINT32(0, ctl.life().generation());  // still while hidden
    pressTo(s, DisplayPage::LIFE);
    TEST_ASSERT_TRUE(ctl.life().population() > 0);
    const uint32_t first = ctl.life().generation();
    runFor(s, 2000);
    TEST_ASSERT_EQUAL_UINT32(first + 4, ctl.life().generation());
    strcpy(s.ups.status, "OL CHRG");
    runFor(s, 50);
    TEST_ASSERT_EQUAL_UINT32(0, ctl.life().generation());
}

// ---- trends of the pages ----

static DisplayOptions staying() {
    DisplayOptions o = options();
    o.page_return = PageReturn::STAY;
    return o;
}

static ScreenContext pageContext(uint8_t number) {
    ScreenContext c = {};
    c.now_ms = now;
    c.countdown_s = 1250;
    c.page_number = number;
    c.page_count = 8;  // every screen on: main, three pages, four geek screens
    return c;
}

void test_rssi_sampled_every_10_s(void) {
    ctl.configure(staying());
    DisplayState s = online();
    runFor(s, 50);  // first sample at once
    shortPress(s);
    s.net.rssi_dbm = -70;
    runFor(s, 9600);  // 9.9 s after the first sample
    Trend rssi(87);
    rssi.add(-58);
    ScreenContext c = pageContext(2);
    c.rssi = &rssi;
    TEST_ASSERT_TRUE(ctl.frame() == expected(Screen::ONLINE, s, c, DisplayPage::NETWORK));
    runFor(s, 100);
    rssi.add(-70);
    c.now_ms = now;
    TEST_ASSERT_TRUE(ctl.frame() == expected(Screen::ONLINE, s, c, DisplayPage::NETWORK));
}

// Requests of the last minute, sampled every 10 s; the first minute is scaled up
void test_nut_rate_counts_requests_per_minute(void) {
    ctl.configure(staying());
    DisplayState s = online();
    s.sys.nut_requests = 100;
    runFor(s, 50);  // reference total
    shortPress(s);
    shortPress(s);
    s.sys.nut_requests = 110;
    runFor(s, 9400);  // 10 s
    Trend rate(87);
    rate.add(60);
    ScreenContext c = pageContext(3);
    c.nut_rate = &rate;
    TEST_ASSERT_TRUE(ctl.frame() == expected(Screen::ONLINE, s, c, DisplayPage::NUT));
    s.sys.nut_requests = 130;
    runFor(s, 10000);  // 20 s
    rate.add(90);
    c.now_ms = now;
    TEST_ASSERT_TRUE(ctl.frame() == expected(Screen::ONLINE, s, c, DisplayPage::NUT));
    for (int i = 0; i < 5; i++) {
        s.sys.nut_requests += 10;
        runFor(s, 10000);
    }
    // From 60 s the window holds the last minute only: at 70 s, from 110 to 180
    c.now_ms = now;
    const int16_t later[] = {80, 75, 72, 70, 70};
    for (int16_t v : later) rate.add(v);
    TEST_ASSERT_TRUE(ctl.frame() == expected(Screen::ONLINE, s, c, DisplayPage::NUT));
}

void test_chip_temperature_sampled_every_minute(void) {
    ctl.configure(staying());
    DisplayState s = online();
    s.sys.chip_temp_c = 45;
    runFor(s, 50);
    shortPress(s);
    shortPress(s);
    shortPress(s);
    s.sys.chip_temp_c = 47;
    runFor(s, 59000);
    Trend temp(69);
    temp.add(45);
    ScreenContext c = pageContext(4);
    c.temp = &temp;
    TEST_ASSERT_TRUE(ctl.frame() == expected(Screen::ONLINE, s, c, DisplayPage::SYSTEM));
    runFor(s, 100);
    temp.add(47);
    c.now_ms = now;
    TEST_ASSERT_TRUE(ctl.frame() == expected(Screen::ONLINE, s, c, DisplayPage::SYSTEM));
}

void test_page_returns_to_main_after_30_s(void) {
    const DisplayState s = online();
    runFor(s, 100);
    shortPress(s);
    runFor(s, 29000);
    TEST_ASSERT_EQUAL(DisplayPage::NETWORK, ctl.page());
    runFor(s, 1000);
    TEST_ASSERT_EQUAL(DisplayPage::MAIN, ctl.page());
}

void test_status_change_returns_to_main(void) {
    DisplayState s = online();
    runFor(s, 100);
    shortPress(s);
    TEST_ASSERT_EQUAL(DisplayPage::NETWORK, ctl.page());
    strcpy(s.ups.status, "OL CHRG");
    runFor(s, 50);
    TEST_ASSERT_EQUAL(Screen::CHARGING, ctl.screen());
    TEST_ASSERT_EQUAL(DisplayPage::MAIN, ctl.page());
}

// The boot screen types its lines from the time each one appears
void test_boot_console_lines_start_when_they_appear(void) {
    DisplayState s = online();
    s.sys.booting = true;
    s.sys.boot_usb = BootStep::IN_PROGRESS;
    s.sys.boot_wifi = BootStep::PENDING;
    s.sys.boot_nut = BootStep::PENDING;
    runFor(s, 50);
    BootConsole boot;
    boot.update(s, now);
    s.sys.boot_wifi = BootStep::IN_PROGRESS;
    boot.update(s, now + TICK);  // the next update sees the Wi-Fi step
    runFor(s, 1000);
    ScreenContext c = {};
    c.now_ms = now;
    c.boot = &boot;
    TEST_ASSERT_EQUAL(Screen::BOOT, ctl.screen());
    TEST_ASSERT_TRUE(ctl.frame() == expected(Screen::BOOT, s, c));
    runFor(s, 300);
    c.now_ms = now;
    TEST_ASSERT_TRUE(ctl.frame() == expected(Screen::BOOT, s, c));
}

void test_no_pages_on_setup_ap(void) {
    DisplayState s = online();
    s.net.ap_mode = true;
    runFor(s, 100);
    shortPress(s);
    TEST_ASSERT_EQUAL(Screen::SETUP_AP, ctl.screen());
    TEST_ASSERT_EQUAL(DisplayPage::MAIN, ctl.page());
}

void test_button_setting_off_ignores_presses(void) {
    DisplayOptions o = options();
    o.button = false;
    ctl.configure(o);
    const DisplayState s = online();
    runFor(s, 100);
    shortPress(s);
    longPress(s);
    TEST_ASSERT_EQUAL(DisplayPage::MAIN, ctl.page());
    TEST_ASSERT_TRUE(ctl.panelOn());
}

// ---- night mode and auto-off ----

void test_long_press_toggles_night_mode(void) {
    const DisplayState s = online();
    runFor(s, 100);
    TEST_ASSERT_TRUE(ctl.panelOn());
    longPress(s);
    TEST_ASSERT_FALSE(ctl.panelOn());
    longPress(s);
    TEST_ASSERT_TRUE(ctl.panelOn());
}

void test_short_press_wakes_without_changing_page(void) {
    const DisplayState s = online();
    runFor(s, 100);
    longPress(s);
    TEST_ASSERT_FALSE(ctl.panelOn());
    shortPress(s);
    TEST_ASSERT_TRUE(ctl.panelOn());
    TEST_ASSERT_EQUAL(DisplayPage::MAIN, ctl.page());
}

void test_alert_wakes_night_mode_until_it_clears(void) {
    DisplayState s = online();
    runFor(s, 100);
    longPress(s);
    TEST_ASSERT_FALSE(ctl.panelOn());
    const DisplayState ob = onBattery();
    DisplayState lb = onBattery();
    strcpy(lb.ups.status, "OB DISCHRG LB");
    DisplayState stale = online();
    stale.ups.stale = true;
    DisplayState ap = online();
    ap.net.ap_mode = true;
    DisplayState ota = online();
    ota.sys.ota_active = true;
    const DisplayState* cases[] = {&ob, &lb, &stale, &ap, &ota};
    for (const DisplayState* a : cases) {
        runFor(*a, 50);
        TEST_ASSERT_TRUE(ctl.panelOn());
        runFor(s, 50);
        TEST_ASSERT_FALSE(ctl.panelOn());
    }
}

void test_night_window_across_and_within_a_day(void) {
    // 22:00-07:00 crosses midnight; the end minute is already day
    TEST_ASSERT_TRUE(isNightTime(22 * 60, 7 * 60, 22 * 60));
    TEST_ASSERT_TRUE(isNightTime(22 * 60, 7 * 60, 0));
    TEST_ASSERT_TRUE(isNightTime(22 * 60, 7 * 60, 7 * 60 - 1));
    TEST_ASSERT_FALSE(isNightTime(22 * 60, 7 * 60, 7 * 60));
    TEST_ASSERT_FALSE(isNightTime(22 * 60, 7 * 60, 12 * 60));
    // 01:00-06:00 within one day
    TEST_ASSERT_TRUE(isNightTime(60, 360, 60));
    TEST_ASSERT_FALSE(isNightTime(60, 360, 0));
    TEST_ASSERT_FALSE(isNightTime(60, 360, 360));
    TEST_ASSERT_FALSE(isNightTime(60, 60, 60));
}

static DisplayOptions nightOptions(bool dim, bool schedule) {
    DisplayOptions o = options();
    o.night_dim = dim;
    o.night_schedule = schedule;
    o.night_start_min = 22 * 60;
    o.night_end_min = 7 * 60;
    return o;
}

static DisplayState at(int16_t clock_min) {
    DisplayState s = online();
    s.sys.clock_min = clock_min;
    return s;
}

void test_dim_night_keeps_the_panel_on_and_dims_it(void) {
    ctl.configure(nightOptions(true, false));
    const DisplayState s = online();
    runFor(s, 100);
    TEST_ASSERT_FALSE(ctl.dimmed());
    longPress(s);
    TEST_ASSERT_TRUE(ctl.panelOn());
    TEST_ASSERT_TRUE(ctl.dimmed());
    longPress(s);
    TEST_ASSERT_TRUE(ctl.panelOn());
    TEST_ASSERT_FALSE(ctl.dimmed());
}

void test_dim_night_shows_the_night_clock(void) {
    ctl.configure(nightOptions(true, false));
    const DisplayState s = online();
    runFor(s, 100);
    longPress(s);
    ScreenContext c = {};
    c.now_ms = now;
    c.night_clock = true;
    FrameBuffer f;
    ScreenRenderer::render(f, Screen::ONLINE, DisplayPage::MAIN, s, c);
    TEST_ASSERT_TRUE(ctl.frame() == f);
    // Back to day: the main screen again
    longPress(s);
    PowerHistory h;
    h.add(112, 17);
    TEST_ASSERT_TRUE(ctl.frame() == expected(Screen::ONLINE, s, ScreenContext{now, 1250, 0, &h}));
}

void test_alert_shows_at_full_brightness_during_a_dim_night(void) {
    ctl.configure(nightOptions(true, false));
    runFor(online(), 100);
    longPress(online());
    TEST_ASSERT_TRUE(ctl.dimmed());
    runFor(onBattery(), 50);
    TEST_ASSERT_TRUE(ctl.panelOn());
    TEST_ASSERT_FALSE(ctl.dimmed());
    runFor(online(), 50);
    TEST_ASSERT_TRUE(ctl.dimmed());
}

void test_auto_off_still_turns_off_a_dim_night(void) {
    DisplayOptions o = nightOptions(true, false);
    o.auto_off_min = 10;
    ctl.configure(o);
    runFor(online(), 100);
    longPress(online());
    TEST_ASSERT_TRUE(ctl.panelOn());
    runFor(online(), 10UL * 60 * 1000 + 1000);
    TEST_ASSERT_FALSE(ctl.panelOn());
}

void test_schedule_starts_and_ends_the_night(void) {
    ctl.configure(nightOptions(false, true));
    runFor(at(21 * 60 + 59), 100);
    TEST_ASSERT_TRUE(ctl.panelOn());
    runFor(at(22 * 60), 100);
    TEST_ASSERT_FALSE(ctl.panelOn());
    runFor(at(3 * 60), 100);
    TEST_ASSERT_FALSE(ctl.panelOn());
    runFor(at(7 * 60), 100);
    TEST_ASSERT_TRUE(ctl.panelOn());
}

void test_schedule_dims_when_the_night_mode_is_dim(void) {
    ctl.configure(nightOptions(true, true));
    runFor(at(23 * 60), 100);
    TEST_ASSERT_TRUE(ctl.panelOn());
    TEST_ASSERT_TRUE(ctl.dimmed());
    runFor(at(8 * 60), 100);
    TEST_ASSERT_FALSE(ctl.dimmed());
}

void test_long_press_overrides_the_schedule_until_the_next_change(void) {
    ctl.configure(nightOptions(false, true));
    runFor(at(23 * 60), 100);
    TEST_ASSERT_FALSE(ctl.panelOn());
    longPress(at(23 * 60));
    TEST_ASSERT_TRUE(ctl.panelOn());
    runFor(at(23 * 60 + 30), 100);
    TEST_ASSERT_TRUE(ctl.panelOn());
    runFor(at(7 * 60), 100);
    TEST_ASSERT_TRUE(ctl.panelOn());
    // Manual night during the day lasts until the next night starts and ends
    longPress(at(12 * 60));
    TEST_ASSERT_FALSE(ctl.panelOn());
    runFor(at(22 * 60), 100);
    TEST_ASSERT_FALSE(ctl.panelOn());
    runFor(at(7 * 60), 100);
    TEST_ASSERT_TRUE(ctl.panelOn());
}

void test_unknown_time_never_starts_the_scheduled_night(void) {
    ctl.configure(nightOptions(false, true));
    runFor(at(DISPLAY_UNKNOWN), 100);
    TEST_ASSERT_TRUE(ctl.panelOn());
}

void test_schedule_works_without_the_button(void) {
    DisplayOptions o = nightOptions(false, true);
    o.button = false;
    ctl.configure(o);
    runFor(at(23 * 60), 100);
    TEST_ASSERT_FALSE(ctl.panelOn());
    runFor(at(7 * 60), 100);
    TEST_ASSERT_TRUE(ctl.panelOn());
}

void test_auto_off_after_idle_time_and_wake(void) {
    ctl.configure(options(false, 10));
    const DisplayState s = online();
    runFor(s, 10UL * 60 * 1000 - 1000);
    TEST_ASSERT_TRUE(ctl.panelOn());
    runFor(s, 2000);
    TEST_ASSERT_FALSE(ctl.panelOn());
    runFor(onBattery(), 50);
    TEST_ASSERT_TRUE(ctl.panelOn());
    runFor(s, 50);
    TEST_ASSERT_FALSE(ctl.panelOn());
    shortPress(s);
    TEST_ASSERT_TRUE(ctl.panelOn());
    TEST_ASSERT_EQUAL(DisplayPage::MAIN, ctl.page());
    runFor(s, 9UL * 60 * 1000);
    TEST_ASSERT_TRUE(ctl.panelOn());
}

void test_auto_off_never_keeps_panel_on(void) {
    const DisplayState s = online();
    runFor(s, 2UL * 3600 * 1000);
    TEST_ASSERT_TRUE(ctl.panelOn());
}

// ---- frame, dirty flag and pixel shift ----

void test_frame_dirty_only_when_it_changes(void) {
    DisplayState s = online();
    runFor(s, 50);
    TEST_ASSERT_TRUE(ctl.frameDirty());
    ctl.clearDirty();
    runFor(s, 500);
    TEST_ASSERT_FALSE(ctl.frameDirty());
    s.ups.load_pct = 18;
    runFor(s, 50);
    TEST_ASSERT_TRUE(ctl.frameDirty());
}

void test_frame_dirty_when_panel_turns_on(void) {
    const DisplayState s = online();
    runFor(s, 100);
    longPress(s);
    ctl.clearDirty();
    longPress(s);
    TEST_ASSERT_TRUE(ctl.panelOn());
    TEST_ASSERT_TRUE(ctl.frameDirty());
}

void test_pixel_shift_cycles_every_60_s(void) {
    ctl.configure(options(true));
    const DisplayState s = online();
    runFor(s, 50);
    // The battery frame starts at 0,15; the target of the history ends at x 126 (row 45 lit)
    TEST_ASSERT_TRUE(ctl.frame().pixel(0, 15));
    TEST_ASSERT_TRUE(ctl.frame().pixel(126, 45));
    TEST_ASSERT_FALSE(ctl.frame().pixel(127, 45));
    runFor(s, 60000);  // (1,0)
    TEST_ASSERT_FALSE(ctl.frame().pixel(0, 15));
    TEST_ASSERT_TRUE(ctl.frame().pixel(1, 15));
    TEST_ASSERT_TRUE(ctl.frame().pixel(127, 45));
    runFor(s, 60000);  // (1,1)
    TEST_ASSERT_FALSE(ctl.frame().pixel(1, 15));
    TEST_ASSERT_TRUE(ctl.frame().pixel(1, 16));
    TEST_ASSERT_TRUE(ctl.frame().pixel(127, 46));
    runFor(s, 60000);  // (0,1)
    TEST_ASSERT_FALSE(ctl.frame().pixel(0, 15));
    TEST_ASSERT_TRUE(ctl.frame().pixel(0, 16));
    TEST_ASSERT_FALSE(ctl.frame().pixel(127, 46));
    runFor(s, 60000);  // (0,0)
    TEST_ASSERT_TRUE(ctl.frame().pixel(0, 15));
}

void test_pixel_shift_off_keeps_frame_in_place(void) {
    const DisplayState s = online();
    runFor(s, 61000);
    TEST_ASSERT_TRUE(ctl.frame().pixel(0, 15));
    TEST_ASSERT_TRUE(ctl.frame().pixel(126, 45));
    TEST_ASSERT_FALSE(ctl.frame().pixel(127, 45));
}

// ---- countdown, outage timer and history ----

void test_countdown_decreases_locally_and_resets_on_new_runtime(void) {
    PowerHistory h;  // any history: the band is drawn as the dotted mains trace on battery
    DisplayState s = onBattery();
    runFor(s, 50);
    runFor(s, 5000);
    TEST_ASSERT_EQUAL(Screen::ON_BATTERY, ctl.screen());
    TEST_ASSERT_TRUE(ctl.frame() == expected(Screen::ON_BATTERY, s, ScreenContext{now, 1107, 5, &h}));
    s.ups.runtime_s = 1090;
    runFor(s, 2000);
    TEST_ASSERT_TRUE(ctl.frame() == expected(Screen::ON_BATTERY, s, ScreenContext{now, 1089, 7, &h}));
}

void test_countdown_stops_at_zero(void) {
    PowerHistory h;
    DisplayState s = onBattery();
    s.ups.runtime_s = 2;
    runFor(s, 5050);
    TEST_ASSERT_TRUE(ctl.frame() == expected(Screen::ON_BATTERY, s, ScreenContext{now, 0, 5, &h}));
}

void test_on_battery_timer_restarts_at_each_outage(void) {
    PowerHistory h;
    const DisplayState ob = onBattery();
    runFor(ob, 50);
    runFor(ob, 3000);
    runFor(online(), 10000);
    runFor(ob, 50);
    runFor(ob, 2000);
    TEST_ASSERT_TRUE(ctl.frame() == expected(Screen::ON_BATTERY, ob, ScreenContext{now, 1110, 2, &h}));
}

void test_history_samples_every_30_s(void) {
    DisplayState s = online();
    PowerHistory h;
    runFor(s, 50);      // first sample at once
    h.add(112, 17);
    s.ups.realpower_w = 150;
    runFor(s, 29900);   // 29.9 s after the first sample: none yet
    TEST_ASSERT_TRUE(ctl.frame() == expected(Screen::ONLINE, s, ScreenContext{now, 1250, 0, &h}));
    runFor(s, 100);     // 30 s
    h.add(150, 17);
    TEST_ASSERT_TRUE(ctl.frame() == expected(Screen::ONLINE, s, ScreenContext{now, 1250, 0, &h}));
}

void test_history_setting_off_draws_plain_line(void) {
    DisplayOptions o = options();
    o.history = false;
    ctl.configure(o);
    const DisplayState s = online();
    runFor(s, 50);
    TEST_ASSERT_TRUE(ctl.frame() == expected(Screen::ONLINE, s, ScreenContext{now, 1250, 0, nullptr}));
}

void test_history_skips_stale_data(void) {
    DisplayState s = online();
    s.ups.stale = true;
    runFor(s, 31000);
    s.ups.stale = false;
    runFor(s, 50);
    PowerHistory h;
    h.add(112, 17);
    TEST_ASSERT_TRUE(ctl.frame() == expected(Screen::ONLINE, s, ScreenContext{now, 1250, 0, &h}));
}

// ---- admin access QR code ----

class FakeLink : public AdminLinkPort {
public:
    int opened = 0;
    int cancelled = 0;
    bool pending = false;
    char token[16] = "ABCDEFGHJKMN";
    bool open(char* out, size_t size, uint32_t) override {
        opened++;
        snprintf(out, size, "%s", token);
        return true;
    }
    bool takeRedeemed(char* client, size_t size) override {
        if (!pending) return false;
        pending = false;
        snprintf(client, size, "192.168.1.20");
        return true;
    }
    void cancel() override { cancelled++; }
};

static FakeLink link;

static void enableQr(bool on = true) {
    link = FakeLink();
    DisplayOptions o = options();
    o.admin_qr = on;
    ctl.configure(o);
    ctl.setAdminLink(&link);
}

// Quick double press seen only through edges, with the loop ticking every 250 ms
void test_double_press_seen_through_edges_shows_the_qr(void) {
    enableQr();
    const DisplayState s = online();
    runFor(s, 100);
    const uint32_t t0 = now;
    ctl.buttonEdge(true, t0 + 10);
    ctl.buttonEdge(false, t0 + 90);
    ctl.buttonEdge(true, t0 + 170);
    ctl.buttonEdge(false, t0 + 250);
    for (int i = 0; i < 4; i++) {
        now += 250;
        ctl.update(s, false, now);
    }
    TEST_ASSERT_EQUAL(1, link.opened);
    TEST_ASSERT_EQUAL(AdminView::QR, ctl.adminView());
    TEST_ASSERT_EQUAL(DisplayPage::MAIN, ctl.page());
}

// The badge of the full pages lasts 2 s after the page change
void test_page_badge_lasts_2_s_after_a_page_change(void) {
    const DisplayState s = online();
    runFor(s, 100);
    for (int i = 0; i < 4; i++) shortPress(s);  // Network, NUT, System, VU meter
    TEST_ASSERT_EQUAL(DisplayPage::VU, ctl.page());
    bool box = true;
    for (int16_t x = 126 - FrameBuffer::textWidth("5/8") - 3; x <= 126; x++) box = box && ctl.frame().pixel(x, 54);
    TEST_ASSERT_TRUE(box);
    runFor(s, 2000);
    box = true;
    for (int16_t x = 126 - FrameBuffer::textWidth("5/8") - 3; x <= 126; x++) box = box && ctl.frame().pixel(x, 54);
    TEST_ASSERT_FALSE(box);
}

static void doublePress(const DisplayState& s) {
    runFor(s, 100, true);
    runFor(s, 100, false);
    runFor(s, 100, true);
    runFor(s, 100, false);
}

static FrameBuffer qrFrame(uint8_t seconds_left) {
    QrCode qr;
    qr.encode("HTTP://192.168.1.39/Q/ABCDEFGHJKMN");
    FrameBuffer f;
    ScreenRenderer::drawAdminQr(f, qr, seconds_left);
    return f;
}

static void assertFrame(const FrameBuffer& want) {
    TEST_ASSERT_EQUAL_MEMORY(want.data(), ctl.frame().data(), FrameBuffer::BYTES);
}

void test_double_press_shows_the_admin_qr_for_60_s(void) {
    enableQr();
    const DisplayState s = online();
    runFor(s, 100);
    doublePress(s);
    TEST_ASSERT_EQUAL(1, link.opened);
    TEST_ASSERT_EQUAL(AdminView::QR, ctl.adminView());
    TEST_ASSERT_EQUAL(DisplayPage::MAIN, ctl.page());  // the double press changes no page
    assertFrame(qrFrame(59));
    runFor(s, 30000);
    assertFrame(qrFrame(29));
    runFor(s, 30000);
    TEST_ASSERT_EQUAL(AdminView::NONE, ctl.adminView());
}

void test_single_press_still_changes_the_page_after_the_window(void) {
    enableQr();
    const DisplayState s = online();
    runFor(s, 100);
    runFor(s, 100, true);
    runFor(s, 100, false);
    TEST_ASSERT_EQUAL(DisplayPage::MAIN, ctl.page());
    runFor(s, 400);
    TEST_ASSERT_EQUAL(DisplayPage::NETWORK, ctl.page());
    TEST_ASSERT_EQUAL(0, link.opened);
}

void test_scan_shows_admin_opened_for_5_s(void) {
    enableQr();
    const DisplayState s = online();
    runFor(s, 100);
    doublePress(s);
    runFor(s, 1000);
    link.pending = true;
    runFor(s, 100);
    FrameBuffer opened;
    ScreenRenderer::drawAdminOpened(opened, "192.168.1.20");
    assertFrame(opened);
    runFor(s, 4800);
    assertFrame(opened);
    runFor(s, 200);
    TEST_ASSERT_EQUAL(AdminView::NONE, ctl.adminView());
}

void test_alert_replaces_the_qr_and_cancels_the_token(void) {
    enableQr();
    runFor(online(), 100);
    doublePress(online());
    const DisplayState ob = onBattery();
    runFor(ob, 100);
    TEST_ASSERT_EQUAL(1, link.cancelled);
    TEST_ASSERT_EQUAL(Screen::ON_BATTERY, ctl.screen());
    TEST_ASSERT_EQUAL(AdminView::NONE, ctl.adminView());
}

void test_qr_lights_the_panel_during_the_night_mode(void) {
    enableQr();
    const DisplayState s = online();
    runFor(s, 100);
    longPress(s);
    TEST_ASSERT_FALSE(ctl.panelOn());
    doublePress(s);
    TEST_ASSERT_TRUE(ctl.panelOn());
    TEST_ASSERT_FALSE(ctl.dimmed());
    assertFrame(qrFrame(59));
    runFor(s, 60000);
    TEST_ASSERT_FALSE(ctl.panelOn());  // back to the night
}

void test_no_qr_when_the_setting_is_off_or_without_an_address(void) {
    enableQr(false);
    const DisplayState s = online();
    runFor(s, 100);
    doublePress(s);
    TEST_ASSERT_EQUAL(0, link.opened);
    TEST_ASSERT_EQUAL(DisplayPage::NUT, ctl.page());  // two single presses

    enableQr();
    DisplayState no_ip = online();
    no_ip.net.sta_up = false;
    no_ip.net.ip[0] = '\0';
    runFor(no_ip, 600);
    doublePress(no_ip);
    TEST_ASSERT_EQUAL(0, link.opened);
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_button_short_press_fires_on_release);
    RUN_TEST(test_button_ignores_bounces_shorter_than_debounce);
    RUN_TEST(test_button_long_press_fires_once_while_held);
    RUN_TEST(test_button_survives_millis_wrap);
    RUN_TEST(test_short_press_cycles_pages);
    RUN_TEST(test_vu_peak_of_the_last_minute);
    RUN_TEST(test_terminal_types_a_new_exchange);
    RUN_TEST(test_life_runs_while_shown);
    RUN_TEST(test_boot_console_lines_start_when_they_appear);
    RUN_TEST(test_disabled_pages_are_skipped);
    RUN_TEST(test_no_enabled_page_keeps_the_main_screen);
    RUN_TEST(test_page_returns_to_main_after_5_min);
    RUN_TEST(test_page_stays_until_the_next_press);
    RUN_TEST(test_carousel_cycles_every_10_s);
    RUN_TEST(test_rssi_sampled_every_10_s);
    RUN_TEST(test_nut_rate_counts_requests_per_minute);
    RUN_TEST(test_chip_temperature_sampled_every_minute);
    RUN_TEST(test_page_returns_to_main_after_30_s);
    RUN_TEST(test_status_change_returns_to_main);
    RUN_TEST(test_no_pages_on_setup_ap);
    RUN_TEST(test_button_setting_off_ignores_presses);
    RUN_TEST(test_long_press_toggles_night_mode);
    RUN_TEST(test_short_press_wakes_without_changing_page);
    RUN_TEST(test_alert_wakes_night_mode_until_it_clears);
    RUN_TEST(test_night_window_across_and_within_a_day);
    RUN_TEST(test_dim_night_keeps_the_panel_on_and_dims_it);
    RUN_TEST(test_dim_night_shows_the_night_clock);
    RUN_TEST(test_alert_shows_at_full_brightness_during_a_dim_night);
    RUN_TEST(test_auto_off_still_turns_off_a_dim_night);
    RUN_TEST(test_schedule_starts_and_ends_the_night);
    RUN_TEST(test_schedule_dims_when_the_night_mode_is_dim);
    RUN_TEST(test_long_press_overrides_the_schedule_until_the_next_change);
    RUN_TEST(test_unknown_time_never_starts_the_scheduled_night);
    RUN_TEST(test_schedule_works_without_the_button);
    RUN_TEST(test_auto_off_after_idle_time_and_wake);
    RUN_TEST(test_auto_off_never_keeps_panel_on);
    RUN_TEST(test_frame_dirty_only_when_it_changes);
    RUN_TEST(test_frame_dirty_when_panel_turns_on);
    RUN_TEST(test_pixel_shift_cycles_every_60_s);
    RUN_TEST(test_pixel_shift_off_keeps_frame_in_place);
    RUN_TEST(test_countdown_decreases_locally_and_resets_on_new_runtime);
    RUN_TEST(test_countdown_stops_at_zero);
    RUN_TEST(test_on_battery_timer_restarts_at_each_outage);
    RUN_TEST(test_history_samples_every_30_s);
    RUN_TEST(test_history_setting_off_draws_plain_line);
    RUN_TEST(test_history_skips_stale_data);
    RUN_TEST(test_button_double_press_delays_the_short_press);
    RUN_TEST(test_button_second_press_in_the_window_is_a_double);
    RUN_TEST(test_button_edges_between_updates_give_a_double_press);
    RUN_TEST(test_button_edges_keep_the_debounce);
    RUN_TEST(test_button_long_second_press_is_a_long_press);
    RUN_TEST(test_double_press_seen_through_edges_shows_the_qr);
    RUN_TEST(test_page_badge_lasts_2_s_after_a_page_change);
    RUN_TEST(test_double_press_shows_the_admin_qr_for_60_s);
    RUN_TEST(test_single_press_still_changes_the_page_after_the_window);
    RUN_TEST(test_scan_shows_admin_opened_for_5_s);
    RUN_TEST(test_alert_replaces_the_qr_and_cancels_the_token);
    RUN_TEST(test_qr_lights_the_panel_during_the_night_mode);
    RUN_TEST(test_no_qr_when_the_setting_is_off_or_without_an_address);
    return UNITY_END();
}
