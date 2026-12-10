#include "ScreenRenderer.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "DisplayGlyphs.h"

// Lines are formatted into 21-character buffers and cut at the panel width on purpose
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC diagnostic ignored "-Wformat-truncation"
#endif

namespace ScreenRenderer {

namespace {

const uint8_t LINE_CHARS = 21;      // 6x8 cells on 127 usable columns
const uint8_t LABEL_CHARS = 14;     // header text that stays left of the bell at x 90
const uint8_t MODEL_CHARS = 16;
const int16_t RIGHT = 126;          // last column of the layouts; 127 is kept for the pixel shift
const int16_t FULL = 127;
const int16_t CLOCK_X = 49;         // header clock, shown when the status text ends before x 46
const uint32_t BOOT_FRAME_MS = 125;      // boot console: 4 characters typed per frame
const uint32_t BOOT_CHARS_PER_FRAME = 4;
const size_t BOOT_OK_COLUMN = 19;       // "ok" of a finished step starts here; step texts are shorter
const uint8_t HISTORY_TICK = 20;    // columns between two ticks: 10 minutes of 30 s samples
const int16_t TARGET_X = 122;       // the history line stops at the 5x5 target of the newest sample
const int16_t TARGET_CENTRE = 124;
const uint16_t RSSI_SPAN = 10;      // minimum window of the page graphs: dB, requests/min, C
const uint16_t RATE_SPAN = 10;
const uint16_t TEMP_SPAN = 4;

typedef char Line[LINE_CHARS + 1];

struct Header {
    const char* label;
    bool inverted;
    bool clients;
    bool bell;
};

Ink inverse(Ink ink) { return ink == Ink::ON ? Ink::OFF : Ink::ON; }

uint32_t seconds(const ScreenContext& c) { return c.now_ms / 1000; }

// round(num / den) for non-negative values
int32_t roundDiv(int32_t num, int32_t den) { return (2 * num + den) / (2 * den); }

int32_t clampPercent(int32_t v) { return v < 0 ? 0 : (v > 100 ? 100 : v); }

// mm:ss, or NhMM from one hour; "--:--" when unknown
void formatDuration(Line out, int32_t s) {
    if (s < 0) {
        snprintf(out, sizeof(Line), "--:--");
    } else if (s >= 3600) {
        snprintf(out, sizeof(Line), "%ldh%02ld", static_cast<long>(s / 3600), static_cast<long>(s % 3600 / 60));
    } else {
        snprintf(out, sizeof(Line), "%02ld:%02ld", static_cast<long>(s / 60), static_cast<long>(s % 60));
    }
}

// "<prefix><value><unit>", with "--" for an unknown (negative) value
void formatValue(Line out, const char* prefix, int32_t v, const char* unit) {
    if (v < 0) snprintf(out, sizeof(Line), "%s--%s", prefix, unit);
    else snprintf(out, sizeof(Line), "%s%ld%s", prefix, static_cast<long>(v), unit);
}

// RSSI values are negative: formatValue() would read them as unknown
void formatRssi(Line out, int16_t rssi) {
    if (rssi == DISPLAY_UNKNOWN) snprintf(out, sizeof(Line), "--dBm");
    else snprintf(out, sizeof(Line), "%ddBm", rssi);
}

uint8_t rssiBars(int16_t rssi) {
    if (rssi == DISPLAY_UNKNOWN) return 0;
    if (rssi >= -60) return 4;
    if (rssi >= -70) return 3;
    if (rssi >= -80) return 2;
    return 1;
}

void drawWifi(FrameBuffer& fb, const DisplayState& s, Ink ink) {
    if (!s.net.ap_mode && !s.net.sta_up) {
        for (int16_t i = 0; i < 4; i++) fb.setPixel(117 + i * 3, 8, ink);
        fb.bitmap(118, 1, DisplayGlyphs::WIFI_CROSS, ink);
        return;
    }
    // The setup access point is our own radio: full bars
    const uint8_t bars = s.net.ap_mode ? 4 : rssiBars(s.net.rssi_dbm);
    for (int16_t i = 0; i < 4; i++) {
        const int16_t h = 2 + i * 2;
        if (i < bars) fb.fillRect(116 + i * 3, 9 - h, 2, h, ink);
        else fb.setPixel(116 + i * 3, 8, ink);
    }
}

// HH:MM of the local time, or "--:--" without it
void formatClock(Line out, int16_t clock_min) {
    if (clock_min < 0) snprintf(out, sizeof(Line), "--:--");
    else snprintf(out, sizeof(Line), "%02d:%02d", clock_min / 60 % 24, clock_min % 60);
}

// Dashes of 2 lit and 2 dark pixels, one pixel further left at each one-second read: a
// frozen separator means the firmware is stuck
void drawSeparator(FrameBuffer& fb, uint32_t reads) {
    for (int16_t x = 0; x < FULL; x++)
        if ((static_cast<uint32_t>(x) + reads) % 4 < 2) fb.setPixel(x, 11);
}

void drawHeader(FrameBuffer& fb, const DisplayState& s, const Header& h) {
    const Ink ink = h.inverted ? Ink::OFF : Ink::ON;
    if (h.inverted) fb.fillRect(0, 0, FULL, 10);
    char label[LABEL_CHARS + 1];
    snprintf(label, sizeof(label), "%s", h.label);
    fb.text(1, 2, label, ink);
    if (s.sys.clock_min >= 0 && 1 + FrameBuffer::textWidth(label) < CLOCK_X - 3) {
        Line clock;
        formatClock(clock, s.sys.clock_min);
        fb.text(CLOCK_X, 2, clock, ink);
    }
    drawWifi(fb, s, ink);
    if (h.clients) {
        fb.bitmap(101, 2, DisplayGlyphs::MONITOR, ink);
        char n[2] = {static_cast<char>(s.sys.nut_clients > 9 ? '+' : '0' + s.sys.nut_clients), '\0'};
        fb.text(109, 2, n, ink);
    }
    if (h.bell && s.ups.beeper != DisplayBeeper::UNKNOWN) {
        fb.bitmap(91, 1, DisplayGlyphs::BELL, ink);
        if (s.ups.beeper == DisplayBeeper::OFF) {
            for (int16_t i = 0; i < 8; i++) {
                fb.setPixel(90 + i, 8 - i, ink);
                fb.setPixel(91 + i, 8 - i, inverse(ink));
            }
        }
    }
    if (!h.inverted) drawSeparator(fb, s.sys.uptime_s);
}

Header headerFor(Screen screen, const DisplayState& s) {
    switch (screen) {
        case Screen::ON_BATTERY:
        case Screen::LOW_BATTERY:
            return {s.ups.status, true, true, true};
        case Screen::DATA_STALE:
            return {"DATA-STALE", false, true, false};
        case Screen::SETUP_AP:
            return {"SETUP AP", true, false, false};
        case Screen::OTA:
            return {"OTA UPDATE", false, false, false};
        default:
            return {s.ups.status, false, true, true};
    }
}

// Battery icon at 0,15; on charge the fill grows from the charge to full, one step a second
void drawBattery(FrameBuffer& fb, int16_t charge, bool charging, uint32_t sec) {
    fb.frameRect(0, 15, 24, 14);
    fb.fillRect(24, 19, 2, 6);
    int32_t fill = charge < 0 ? 0 : roundDiv(20 * clampPercent(charge), 100);
    if (charging) {
        const int32_t steps = 20 - fill;
        fill += steps ? static_cast<int32_t>(sec % static_cast<uint32_t>(steps + 1)) : 0;
    }
    fb.fillRect(2, 17, static_cast<int16_t>(fill), 10);
    if (charging) fb.bitmap(9, 18, DisplayGlyphs::BOLT, Ink::XOR);
}

// Plot of a trend from column x0, consecutive points joined by vertical lines
void drawTrend(FrameBuffer& fb, int16_t x0, uint8_t top, uint8_t bottom, const Trend& t, uint16_t min_span) {
    bool has_prev = false;
    uint8_t prev = 0;
    for (uint8_t i = 0; i < t.size(); i++) {
        uint8_t row = 0;
        if (!t.rowAt(i, top, bottom, min_span, row)) continue;
        const int16_t x = x0 + i;
        if (has_prev) {
            const uint8_t high = prev < row ? prev : row;
            const uint8_t low = prev < row ? row : prev;
            fb.vline(x, high, low - high + 1);
        } else {
            fb.setPixel(x, row);
        }
        prev = row;
        has_prev = true;
    }
}

// Power history across the screen, rows 40..51 (docs/fork/oled-display.md, "Power history"):
// the line of the older samples stops at x 122, where it joins the 5x5 target of the newest
// sample; a line at x 124 drops from the target to row 54, above PWR. Dotted baseline on row 53
// with a tick on row 52 every 10 minutes; a plain line without data
void drawHistory(FrameBuffer& fb, const PowerHistory* h) {
    if (h == nullptr || h->count() == 0) {
        fb.hline(0, 53, PowerHistory::SIZE);
        return;
    }
    const uint8_t newest = PowerHistory::SIZE - 1;
    uint8_t last = 0;
    h->rowAt(newest, last);
    bool has_prev = false;
    uint8_t prev = 0;
    for (uint8_t i = 0; i < TARGET_X; i++) {
        uint8_t row = 0;
        if (!h->rowAt(i, row)) continue;
        if (has_prev) fb.vline(i, prev < row ? prev : row, (prev < row ? row - prev : prev - row) + 1);
        else fb.setPixel(i, row);
        prev = row;
        has_prev = true;
    }
    if (has_prev) fb.vline(TARGET_X, prev < last ? prev : last, (prev < last ? last - prev : prev - last) + 1);
    fb.frameRect(TARGET_X, last - 2, 5, 5);
    fb.fillRect(TARGET_X + 1, last - 1, 3, 3, Ink::OFF);
    fb.setPixel(TARGET_CENTRE, last);
    fb.vline(TARGET_CENTRE, last + 3, 54 - (last + 3) + 1);
    for (uint8_t i = 0; i <= TARGET_X; i += 2) fb.setPixel(i, 53);
    for (int16_t i = newest; i >= 0; i -= HISTORY_TICK)
        if (i <= TARGET_X) fb.setPixel(i, 52);
}


// IP and RSSI at row 55, or the Wi-Fi reconnection state when the STA link is down
// "Wi-Fi lost", with the retry count once one is known
void formatWifiLost(Line out, uint16_t retry) {
    if (retry > 0) snprintf(out, sizeof(Line), "Wi-Fi lost, retry %u", static_cast<unsigned>(retry));
    else snprintf(out, sizeof(Line), "Wi-Fi lost");
}

void drawNetworkLine(FrameBuffer& fb, const DisplayState& s) {
    Line line;
    if (!s.net.sta_up) {
        formatWifiLost(line, s.net.sta_retry);
        fb.text(0, 55, line);
        return;
    }
    fb.text(0, 55, s.net.ip);
    formatRssi(line, s.net.rssi_dbm);
    fb.textRight(RIGHT, 55, line);
}

// Inverted n/N at the bottom right, rows 54-62, over whatever the page drew there
void drawPageBadge(FrameBuffer& fb, const ScreenContext& c) {
    if (c.page_count == 0) return;
    Line number;
    snprintf(number, sizeof(number), "%u/%u", static_cast<unsigned>(c.page_number), static_cast<unsigned>(c.page_count));
    const int16_t w = FrameBuffer::textWidth(number);
    fb.fillRect(RIGHT - w - 3, 54, w + 4, 9);
    fb.text(RIGHT - w, 55, number, Ink::OFF);
}

void drawPageFooter(FrameBuffer& fb, const char* text, const ScreenContext& c) {
    fb.text(0, 55, text);
    if (c.page_count == 0) return;
    Line number;
    snprintf(number, sizeof(number), "%u/%u", static_cast<unsigned>(c.page_number), static_cast<unsigned>(c.page_count));
    fb.textRight(RIGHT, 55, number);
}

// Session time: mm:ss under one hour, then NhMM
void formatSessionAge(Line out, uint32_t age_s) {
    if (age_s < 3600) {
        snprintf(out, sizeof(Line), "%02lu:%02lu", static_cast<unsigned long>(age_s / 60), static_cast<unsigned long>(age_s % 60));
    } else {
        snprintf(out, sizeof(Line), "%luh%02lu", static_cast<unsigned long>(age_s / 3600),
                 static_cast<unsigned long>(age_s % 3600 / 60));
    }
}

void drawBodyLine(FrameBuffer& fb, uint8_t index, const char* text) { fb.text(0, 14 + index * 8, text); }

// Console block cursor at column x of the line at y, blinking at 1 Hz
void drawCursor(FrameBuffer& fb, int16_t x, int16_t y, uint32_t now_ms) {
    if ((now_ms / 500) % 2 != 0) return;
    fb.fillRect(x < FULL - 6 ? x : FULL - 6, y, 5, 7);
}

// Text centred on column cx, kept on the screen
void textCentredOn(FrameBuffer& fb, int16_t cx, int16_t y, const char* text) {
    const int16_t w = FrameBuffer::textWidth(text);
    int16_t x = cx - (w - 1) / 2;
    if (x < 0) x = 0;
    if (x + w > FULL) x = FULL - w;
    fb.text(x, y, text);
}

// One line of the boot console as typed at now_ms: 4 characters every 125 ms from when it
// appeared. A step line, once typed, ends with 0 to 3 dots while the step runs and is padded
// with dots to 19 columns then "ok" when it is done
void formatBootLine(Line out, const char* text, const BootStep* step, uint32_t frames) {
    const uint32_t typed = frames == 0 ? 1 : frames * BOOT_CHARS_PER_FRAME;
    const size_t len = strlen(text);
    snprintf(out, sizeof(Line), "%.*s", static_cast<int>(typed < len ? typed : len), text);
    if (step == nullptr || typed < len) return;
    if (*step == BootStep::DONE) {
        for (size_t i = len; i < BOOT_OK_COLUMN; i++) out[i] = '.';
        snprintf(out + BOOT_OK_COLUMN, sizeof(Line) - BOOT_OK_COLUMN, "ok");
    } else {
        const size_t dots = frames % 4;
        for (size_t i = 0; i < dots; i++) out[len + i] = '.';
        out[len + dots] = '\0';
    }
}

}  // namespace

void render(FrameBuffer& fb, Screen screen, DisplayPage page, const DisplayState& s, const ScreenContext& c) {
    fb.clear();
    if (page != DisplayPage::MAIN && ScreenSelector::hasPages(screen)) {
        switch (page) {
            case DisplayPage::NETWORK: drawNetworkPage(fb, s, screen, c); return;
            case DisplayPage::NUT: drawNutPage(fb, s, screen, c); return;
            case DisplayPage::SYSTEM: drawSystemPage(fb, s, screen, c); return;
            case DisplayPage::VU: drawVuMeter(fb, s, screen, c); break;
            case DisplayPage::FLOW: drawEnergyFlow(fb, s, screen, c); break;
            case DisplayPage::TERMINAL: drawNutTerminal(fb, s, screen, c); break;
            case DisplayPage::LIFE: drawGameOfLife(fb, s, screen, c); break;
            default: return;
        }
        // The full pages have no room for a permanent n/N
        if (c.page_badge) drawPageBadge(fb, c);
        return;
    }
    const bool main_screen = screen == Screen::ONLINE || screen == Screen::CHARGING;
    if (c.night_clock && main_screen && page == DisplayPage::MAIN) {
        drawNightClock(fb, s, c);
        return;
    }
    switch (screen) {
        case Screen::OTA: drawOta(fb, s); break;
        case Screen::BOOT: drawBoot(fb, s, c); break;
        case Screen::SETUP_AP: drawSetupAp(fb, s); break;
        case Screen::LOW_BATTERY: drawOnBattery(fb, s, c, true); break;
        case Screen::ON_BATTERY: drawOnBattery(fb, s, c, false); break;
        case Screen::DATA_STALE: drawDataStale(fb, s, c); break;
        case Screen::CHARGING: drawMain(fb, s, c, true); break;
        case Screen::ONLINE: drawMain(fb, s, c, false); break;
    }
}

void drawMain(FrameBuffer& fb, const DisplayState& s, const ScreenContext& c, bool charging) {
    drawHeader(fb, s, headerFor(charging ? Screen::CHARGING : Screen::ONLINE, s));
    drawBattery(fb, s.ups.charge, charging, seconds(c));
    Line line;
    if (s.ups.charge < 0) snprintf(line, sizeof(line), " --");
    else snprintf(line, sizeof(line), "%3ld", static_cast<long>(clampPercent(s.ups.charge)));
    fb.segmentText(30, 13, line, FrameBuffer::SEG_SMALL);
    fb.text(71, 24, "%");
    fb.text(82, 13, "RT");
    formatDuration(line, s.ups.runtime_s);
    fb.textRight(RIGHT, 13, line);
    formatValue(line, "", s.ups.output_v, " V");
    fb.textRight(RIGHT, 22, line);
    drawHistory(fb, c.history);
    formatValue(line, "LD ", s.ups.load_pct, "%");
    fb.text(0, 56, line);
    formatValue(line, "PWR ", s.ups.realpower_w, " W");
    fb.textRight(RIGHT, 56, line);
}

void drawOnBattery(FrameBuffer& fb, const DisplayState& s, const ScreenContext& c, bool low_battery) {
    drawHeader(fb, s, headerFor(low_battery ? Screen::LOW_BATTERY : Screen::ON_BATTERY, s));
    fb.text(1, 16, "RT");
    if (low_battery) fb.bitmap(2, 30, DisplayGlyphs::WARNING);
    Line line;
    formatDuration(line, c.countdown_s);
    const int16_t countdown_x = (FULL - FrameBuffer::segmentWidth(line, FrameBuffer::SEG_LARGE)) / 2 + 4;
    fb.segmentText(countdown_x, 15, line, FrameBuffer::SEG_LARGE);
    formatValue(line, "", s.ups.charge, "%");
    fb.text(0, 45, line);
    formatValue(line, "", s.ups.realpower_w, " W");
    fb.textCentre(45, line);
    formatValue(line, "LD ", s.ups.load_pct, "%");
    fb.textRight(RIGHT, 45, line);
    if (low_battery) {
        // The only blinking element: inverted on even seconds
        const bool band = seconds(c) % 2 == 0;
        if (band) fb.fillRect(0, 55, FULL, 8);
        fb.textCentre(56, "SHUTDOWN IMMINENT", band ? Ink::OFF : Ink::ON);
        return;
    }
    // Mains trace: a dotted line while the mains are absent
    for (int16_t x = 0; x < FULL; x += 3) fb.setPixel(x, 53);
    fb.text(0, 55, "OB since");
    formatDuration(line, static_cast<int32_t>(c.on_battery_s));
    fb.textRight(RIGHT, 55, line);
}

void drawDataStale(FrameBuffer& fb, const DisplayState& s, const ScreenContext& c) {
    drawHeader(fb, s, headerFor(Screen::DATA_STALE, s));
    // Unplugged plug: cable, plug body, pins, cross, and a socket moving 1 px every second
    const int16_t g = static_cast<int16_t>(seconds(c) % 2);
    fb.fillRect(1, 30, 11, 2);
    fb.fillRect(12, 24, 10, 14);
    fb.fillRect(22, 27, 5, 2);
    fb.fillRect(22, 33, 5, 2);
    fb.frameRect(36 + g, 23, 10, 16);
    fb.fillRect(36 + g, 27, 3, 2);
    fb.fillRect(36 + g, 33, 3, 2);
    fb.bitmap(28, 28, DisplayGlyphs::UNPLUG_CROSS);
    Line line;
    fb.text(52, 15, "UPS USB");
    fb.text(52, 25, "link lost");
    Line since;
    formatDuration(since, static_cast<int32_t>(s.ups.stale_since_s));
    snprintf(line, sizeof(line), "since %s", since);
    fb.text(52, 35, line);
    if (s.ups.retry > 0) {
        snprintf(line, sizeof(line), "retry #%u", static_cast<unsigned>(s.ups.retry));
        fb.text(52, 45, line);
    }
    fb.hline(0, 53, FULL);
    drawNetworkLine(fb, s);
}

void drawSetupAp(FrameBuffer& fb, const DisplayState& s) {
    drawHeader(fb, s, headerFor(Screen::SETUP_AP, s));
    Line line;
    snprintf(line, sizeof(line), "SSID %s", s.net.ap_ssid);
    fb.text(0, 14, line);
    snprintf(line, sizeof(line), "PASS %s", s.net.ap_password);
    fb.text(0, 24, line);
    snprintf(line, sizeof(line), "WEB  %s", s.net.ap_ip);
    fb.text(0, 34, line);
    fb.hline(0, 45, FULL);
    snprintf(line, sizeof(line), "%s", s.net.ap_reason);
    fb.text(0, 48, line);
    snprintf(line, sizeof(line), "joined: %u", static_cast<unsigned>(s.net.ap_stations));
    fb.text(0, 56, line);
}

void drawOta(FrameBuffer& fb, const DisplayState& s) {
    drawHeader(fb, s, headerFor(Screen::OTA, s));
    Line line;
    if (s.sys.ota_new_version[0] != '\0') {
        snprintf(line, sizeof(line), "v%s > v%s", s.sys.version, s.sys.ota_new_version);
    } else {
        snprintf(line, sizeof(line), "from v%s", s.sys.version);
    }
    fb.textCentre(16, line);
    const int32_t pct = clampPercent(s.sys.ota_percent);
    fb.frameRect(4, 28, 119, 11);
    fb.fillRect(6, 30, static_cast<int16_t>(roundDiv(115 * pct, 100)), 7);
    snprintf(line, sizeof(line), "%ld%%", static_cast<long>(pct));
    fb.textCentre(43, line);
    fb.textCentre(55, "do not unplug");
}

// Retro console: inverted title band, then one line every 8 rows typed in as it appears, and a
// block cursor blinking at 1 Hz after the last character
// Logo 32x32 at 48,4, the name and the version centred under it
static void drawSplash(FrameBuffer& fb, const DisplayState& s) {
    fb.bitmap(48, 4, DisplayGlyphs::NUT_LOGO);
    fb.textCentre(42, "NUTshell");
    Line line;
    snprintf(line, sizeof(line), "v%s", s.sys.version);
    fb.textCentre(53, line);
}

void drawBoot(FrameBuffer& fb, const DisplayState& s, const ScreenContext& c) {
    if (c.boot != nullptr && c.boot->splash(c.now_ms)) {
        drawSplash(fb, s);
        return;
    }
    fb.fillRect(0, 0, FULL, 9);
    Line line;
    snprintf(line, sizeof(line), "NUTshell v%s", s.sys.version);
    fb.text(1, 1, line, Ink::OFF);
    if (c.boot == nullptr) return;
    Line texts[BootConsole::LINE_COUNT];
    snprintf(texts[BootConsole::USB], sizeof(Line), "usb host");
    if (s.ups.mfr[0] != '\0') snprintf(texts[BootConsole::UPS], sizeof(Line), "ups %s %s", s.ups.mfr, s.ups.model);
    else snprintf(texts[BootConsole::UPS], sizeof(Line), "ups %s", s.ups.model);
    texts[BootConsole::UPS][LINE_CHARS] = '\0';
    snprintf(texts[BootConsole::WIFI], sizeof(Line), "wifi %.*s", static_cast<int>(BOOT_OK_COLUMN - 5), s.net.ssid);
    snprintf(texts[BootConsole::IP], sizeof(Line), "ip %s", s.net.ip);
    snprintf(texts[BootConsole::NUT], sizeof(Line), "nut :%u", static_cast<unsigned>(s.sys.nut_port));
    snprintf(texts[BootConsole::READY], sizeof(Line), "ready");
    const BootStep* steps[BootConsole::LINE_COUNT] = {&s.sys.boot_usb, nullptr, &s.sys.boot_wifi, nullptr,
                                                      &s.sys.boot_nut, nullptr};
    int16_t y = 10;
    int16_t last_y = -1;
    size_t last_chars = 0;
    for (uint8_t i = 0; i < BootConsole::LINE_COUNT; i++) {
        if (!c.boot->shown(i)) continue;
        formatBootLine(line, texts[i], steps[i], (c.now_ms - c.boot->shownAt(i)) / BOOT_FRAME_MS);
        fb.text(0, y, line);
        last_chars = strlen(line);
        last_y = y;
        y += 8;
    }
    // One column right of the last character typed (spec "Boot")
    if (last_y >= 0) drawCursor(fb, static_cast<int16_t>(6 * last_chars + 1), last_y, c.now_ms);
}

// No header: a block of 84x39 (clock, moon, status line) that bounces one pixel a minute
// inside x 0-42 and y 0-24, so nothing stays lit on the same pixels
void nightClockPosition(uint32_t minute, int16_t& x, int16_t& y) {
    // Steps of 23 in 43 and 11 in 25 (prime to them): far apart, and 43 and 25 being prime to
    // each other, every pair of the two comes once per 1075 minutes
    x = static_cast<int16_t>((17 + 23ULL * minute) % 43);
    y = static_cast<int16_t>((5 + 11ULL * minute) % 25);
}

void drawNightClock(FrameBuffer& fb, const DisplayState& s, const ScreenContext& c) {
    int16_t x = 0;
    int16_t y = 0;
    nightClockPosition(c.now_ms / 60000, x, y);
    Line line;
    formatClock(line, s.sys.clock_min);
    fb.segmentText(x, y, line, FrameBuffer::SEG_LARGE);
    fb.bitmap(x + 2, y + 32, DisplayGlyphs::MOON);
    Line charge;
    Line power;
    formatValue(charge, "", s.ups.charge, "%");
    formatValue(power, "", s.ups.realpower_w, "W");
    snprintf(line, sizeof(line), "%s %s %s", s.ups.status, charge, power);
    fb.text(x + 12, y + 32, line);
}

void drawNetworkPage(FrameBuffer& fb, const DisplayState& s, Screen screen, const ScreenContext& c) {
    drawHeader(fb, s, headerFor(screen, s));
    Line line;
    Line channel;
    snprintf(channel, sizeof(channel), "ch %u", static_cast<unsigned>(s.net.channel));
    fb.textRight(RIGHT, 14, channel);
    // The SSID stops one dark column before the channel
    const int chars = (FULL - FrameBuffer::textWidth(channel)) / 6;
    snprintf(line, sizeof(line), "SSID %s", s.net.ssid);
    if (chars < LINE_CHARS) line[chars] = '\0';
    drawBodyLine(fb, 0, line);
    // Wi-Fi lost takes the place of the IP line
    if (s.net.sta_up) snprintf(line, sizeof(line), "IP   %s", s.net.ip);
    else formatWifiLost(line, s.net.sta_retry);
    drawBodyLine(fb, 1, line);
    snprintf(line, sizeof(line), "GW   %s", s.net.gateway);
    drawBodyLine(fb, 2, line);
    if (c.rssi != nullptr) drawTrend(fb, 0, 39, 45, *c.rssi, RSSI_SPAN);
    formatRssi(line, s.net.rssi_dbm);
    fb.textRight(RIGHT, 38, line);
    snprintf(line, sizeof(line), "MAC %s", s.net.mac);
    fb.text(0, 47, line);
    snprintf(line, sizeof(line), "NUT %u clients", static_cast<unsigned>(s.sys.nut_clients));
    drawPageFooter(fb, line, c);
}

void drawNutPage(FrameBuffer& fb, const DisplayState& s, Screen screen, const ScreenContext& c) {
    drawHeader(fb, s, headerFor(screen, s));
    Line line;
    const uint8_t clients = s.sys.nut_clients;
    if (clients == 0) drawBodyLine(fb, 0, "no clients");
    // A fourth session or more turns the third line into "+N more"
    const uint8_t listed = clients > DISPLAY_NUT_SESSIONS ? DISPLAY_NUT_SESSIONS - 1 : clients;
    for (uint8_t i = 0; i < listed; i++) {
        drawBodyLine(fb, i, s.sys.nut_sessions[i].peer);
        formatSessionAge(line, s.sys.nut_sessions[i].age_s);
        fb.textRight(RIGHT, 14 + i * 8, line);
    }
    if (clients > DISPLAY_NUT_SESSIONS) {
        snprintf(line, sizeof(line), "+%u more", static_cast<unsigned>(clients - listed));
        drawBodyLine(fb, listed, line);
    }
    int16_t rate = DISPLAY_UNKNOWN;
    if (c.nut_rate != nullptr) {
        drawTrend(fb, 0, 39, 45, *c.nut_rate, RATE_SPAN);
        c.nut_rate->latest(rate);
    }
    formatValue(line, "", rate, "/min");
    fb.textRight(RIGHT, 38, line);
    snprintf(line, sizeof(line), "req total %lu", static_cast<unsigned long>(s.sys.nut_requests));
    fb.text(0, 47, line);
    snprintf(line, sizeof(line), "NUT :%u", static_cast<unsigned>(s.sys.nut_port));
    drawPageFooter(fb, line, c);
}

void drawSystemPage(FrameBuffer& fb, const DisplayState& s, Screen screen, const ScreenContext& c) {
    drawHeader(fb, s, headerFor(screen, s));
    Line line;
    const uint32_t up = s.sys.uptime_s;
    snprintf(line, sizeof(line), "%lu", static_cast<unsigned long>(up / 86400));
    fb.segmentText(0, 14, line, FrameBuffer::SEG_SMALL);
    fb.text(FrameBuffer::segmentWidth(line, FrameBuffer::SEG_SMALL) + 3, 25, "d");
    snprintf(line, sizeof(line), "%02lu:%02lu:%02lu", static_cast<unsigned long>(up % 86400 / 3600),
             static_cast<unsigned long>(up % 3600 / 60), static_cast<unsigned long>(up % 60));
    fb.text(0, 35, line);
    formatValue(line, "CPU ", s.sys.chip_temp_c, "C");
    fb.textRight(RIGHT, 14, line);
    if (c.temp != nullptr) drawTrend(fb, 58, 24, 39, *c.temp, TEMP_SPAN);
    snprintf(line, sizeof(line), "FW %s", s.sys.version);
    fb.text(0, 45, line);
    snprintf(line, sizeof(line), "heap %luk", static_cast<unsigned long>(s.sys.free_heap_kb));
    fb.textRight(RIGHT, 45, line);
    snprintf(line, sizeof(line), "%.*s", MODEL_CHARS, s.ups.model);
    drawPageFooter(fb, line, c);
}

// ---- geek screens ----

namespace {

const int16_t VU_PIVOT_X = 63;      // below the screen
const int16_t VU_PIVOT_Y = 74;
const int16_t VU_DEFAULT_FULL_W = 400;
const float VU_HALF_ANGLE = 50.0f;  // degrees each side of the vertical

struct Point {
    int16_t x;
    int16_t y;
};

Point vuPoint(float radius, float degrees) {
    const float rad = degrees * 3.14159265f / 180.0f;
    return {static_cast<int16_t>(lroundf(VU_PIVOT_X + radius * sinf(rad))),
            static_cast<int16_t>(lroundf(VU_PIVOT_Y - radius * cosf(rad)))};
}

float vuAngle(int32_t watts, int32_t full) {
    const int32_t w = watts < 0 ? 0 : (watts > full ? full : watts);
    return -VU_HALF_ANGLE + 2 * VU_HALF_ANGLE * static_cast<float>(w) / static_cast<float>(full);
}

void vuLine(FrameBuffer& fb, float r0, float r1, float degrees) {
    const Point a = vuPoint(r0, degrees);
    const Point b = vuPoint(r1, degrees);
    fb.line(a.x, a.y, b.x, b.y);
}

// Packets 2x3 every 6 pixels on rows 32-34 moving right, or a still dotted cable
void drawCable(FrameBuffer& fb, int16_t x0, int16_t x1, bool flowing, uint32_t phase) {
    for (int16_t x = x0; x <= x1; x++) {
        if (!flowing) {
            if (x % 3 == 0) fb.setPixel(x, 33);
        } else if ((x - x0 + 6 - static_cast<int16_t>(phase)) % 6 < 2) {
            fb.vline(x, 32, 3);
        }
    }
}

}  // namespace

// Analog dial of ups.realpower, full scale ups.realpower.nominal or 400 W
void drawVuMeter(FrameBuffer& fb, const DisplayState& s, Screen screen, const ScreenContext& c) {
    drawHeader(fb, s, headerFor(screen, s));
    const int32_t full = s.ups.realpower_nominal_w > 0 ? s.ups.realpower_nominal_w : VU_DEFAULT_FULL_W;
    for (int16_t tenth = -500; tenth <= 500; tenth += 5) {
        const Point p = vuPoint(56, tenth / 10.0f);
        fb.setPixel(p.x, p.y);
    }
    for (int32_t w = 0; w <= full; w += 50) vuLine(fb, 56, w % 100 != 0 ? 53 : 51, vuAngle(w, full));
    Line line;
    fb.text(12, 47, "0");
    snprintf(line, sizeof(line), "%ld", static_cast<long>(full / 2));
    fb.textCentre(26, line);
    snprintf(line, sizeof(line), "%ld", static_cast<long>(full));
    fb.textRight(121, 47, line);
    if (c.peak_w >= 0) {
        const Point p = vuPoint(58, vuAngle(c.peak_w, full));
        fb.setPixel(p.x, p.y);
        fb.hline(p.x - 1, p.y - 1, 3);
    }
    if (s.ups.realpower_w >= 0) vuLine(fb, 12, 52, vuAngle(s.ups.realpower_w, full));
    fb.fillRect(57, 59, 13, 5);
    formatValue(line, "", s.ups.realpower_w, "W");
    fb.text(0, 56, line);
    formatValue(line, "pk ", c.peak_w, "");
    fb.textRight(RIGHT, 56, line);
}

// Socket, UPS and computer in pixel art; packets flow faster with ups.realpower
void drawEnergyFlow(FrameBuffer& fb, const DisplayState& s, Screen screen, const ScreenContext& c) {
    drawHeader(fb, s, headerFor(screen, s));
    const bool on_battery = ScreenSelector::hasStatusToken(s.ups.status, "OB");
    // Socket
    fb.frameRect(3, 24, 19, 19);
    fb.fillRect(8, 30, 2, 5);
    fb.fillRect(15, 30, 2, 5);
    fb.fillRect(11, 37, 3, 2);
    if (on_battery) {
        fb.line(1, 22, 23, 44);
        fb.line(23, 22, 1, 44);
    }
    // UPS with its battery gauge
    fb.frameRect(50, 22, 27, 23);
    fb.text(55, 25, "UPS");
    fb.frameRect(54, 35, 17, 7);
    fb.fillRect(71, 37, 2, 3);
    if (s.ups.charge >= 0) fb.fillRect(56, 37, static_cast<int16_t>(roundDiv(13 * clampPercent(s.ups.charge), 100)), 3);
    // Computer
    fb.frameRect(103, 23, 23, 16);
    fb.fillRect(113, 39, 4, 3);
    fb.hline(108, 42, 14);
    // 8 frames a second, W / 40 pixels a frame
    const int32_t watts = s.ups.realpower_w > 0 ? s.ups.realpower_w : 0;
    const uint32_t phase = static_cast<uint32_t>((static_cast<uint64_t>(c.now_ms / 125) * watts / 40) % 6);
    drawCable(fb, 24, 48, !on_battery, phase);
    drawCable(fb, 79, 101, true, phase);
    Line line;
    if (on_battery) snprintf(line, sizeof(line), "off");
    else formatValue(line, "", s.ups.output_v, "V");
    textCentredOn(fb, 12, 48, line);
    formatValue(line, "", s.ups.charge, "%");
    textCentredOn(fb, 63, 48, line);
    formatValue(line, "", s.ups.realpower_w, "W");
    textCentredOn(fb, 114, 48, line);
    fb.text(0, 56, on_battery ? "from battery" : "mains");
    Line runtime;
    formatDuration(runtime, on_battery ? c.countdown_s : s.ups.runtime_s);
    snprintf(line, sizeof(line), "RT %s", runtime);
    fb.textRight(RIGHT, 56, line);
}

// The last NUT exchanges as a console, the newest exchange (request, then reply) typed over
// one second
void drawNutTerminal(FrameBuffer& fb, const DisplayState& s, Screen screen, const ScreenContext& c) {
    drawHeader(fb, s, headerFor(screen, s));
    const uint8_t count = s.sys.nut_log_count < DISPLAY_NUT_LOG ? s.sys.nut_log_count : DISPLAY_NUT_LOG;
    int16_t y = 14;
    size_t last_chars = 0;
    int16_t last_y = y;
    const uint32_t elapsed = c.now_ms - c.terminal_at_ms;
    for (int8_t i = static_cast<int8_t>(count) - 1; i >= 0; i--) {
        const DisplayNutExchange& e = s.sys.nut_log[i];
        Line lines[2];
        snprintf(lines[0], sizeof(Line), "%u>%s", static_cast<unsigned>(e.peer), e.request);
        snprintf(lines[1], sizeof(Line), "  < %s", e.reply);
        lines[0][LINE_CHARS] = '\0';
        lines[1][LINE_CHARS] = '\0';
        const size_t total = strlen(lines[0]) + strlen(lines[1]);
        // Characters of the exchange shown so far: all but the newest, which types in
        size_t left = i == 0 && elapsed < 1000 ? total * elapsed / 1000 : total;
        for (uint8_t k = 0; k < 2; k++) {
            const size_t len = strlen(lines[k]);
            if (k == 1 && left == 0) break;  // the reply comes once its request is typed
            const size_t chars = left < len ? left : len;
            left -= chars;
            lines[k][chars] = '\0';
            fb.text(0, y, lines[k]);
            last_chars = chars;
            last_y = y;
            y += 8;
        }
    }
    drawCursor(fb, static_cast<int16_t>(6 * last_chars), last_y, c.now_ms);
}

// Cells of 2x2 pixels in rows 13-62
void drawGameOfLife(FrameBuffer& fb, const DisplayState& s, Screen screen, const ScreenContext& c) {
    drawHeader(fb, s, headerFor(screen, s));
    if (c.life == nullptr) return;
    for (uint8_t y = 0; y < LifeGrid::HEIGHT; y++)
        for (uint8_t x = 0; x < LifeGrid::WIDTH; x++)
            if (c.life->alive(x, y)) fb.fillRect(x * 2, 13 + y * 2, 2, 2);
}

void drawAdminQr(FrameBuffer& fb, const QrCode& qr, uint8_t seconds_left) {
    fb.clear();
    // 2x2 pixels per module at x 4-53, y 7-56; the dark screen is the quiet zone
    for (uint8_t y = 0; y < QrCode::SIZE; y++) {
        for (uint8_t x = 0; x < QrCode::SIZE; x++) {
            if (qr.module(x, y)) fb.fillRect(4 + 2 * x, 7 + 2 * y, 2, 2);
        }
    }
    char left[8];
    snprintf(left, sizeof(left), "0:%02u", seconds_left % 100);
    fb.text(62, 3, "ADMIN");
    fb.text(62, 12, "scan me");
    fb.segmentText(62, 25, left, FrameBuffer::SEG_SMALL);
    fb.text(62, 47, "one use");
    fb.text(62, 56, "2 min");
}

void drawAdminOpened(FrameBuffer& fb, const char* client) {
    fb.clear();
    char from[32];
    snprintf(from, sizeof(from), "from %s", client);
    fb.text(1, 2, "ADMIN OPENED");
    fb.hline(0, 11, FrameBuffer::WIDTH);
    fb.text(0, 20, from);
    fb.text(0, 32, "session as admin");
    fb.text(0, 44, "link now used up");
}

}  // namespace ScreenRenderer
