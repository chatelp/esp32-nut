// Renders the secondary screens of the status display with the firmware layouts, for the
// thumbnails of the Display tab (scripts/display_thumbnails.py). Prints each frame as its
// name, then 64 rows of 16 bytes in hex, leftmost pixel in the high bit.
#include <stdio.h>
#include <string.h>

#include "LifeGrid.h"
#include "ScreenRenderer.h"

namespace {

DisplayState sampleState() {
    DisplayState s = {};
    s.ups.connected = true;
    strcpy(s.ups.status, "OL");
    s.ups.charge = 100;
    s.ups.runtime_s = 1250;
    s.ups.realpower_w = 112;
    s.ups.realpower_nominal_w = DISPLAY_UNKNOWN;
    s.ups.load_pct = 17;
    s.ups.output_v = 230;
    s.ups.beeper = DisplayBeeper::ON;
    strcpy(s.ups.mfr, "EATON");
    strcpy(s.ups.model, "Ellipse ECO 650");
    s.net.sta_up = true;
    strcpy(s.net.ssid, "HomeNetwork");
    strcpy(s.net.ip, "192.168.1.39");
    strcpy(s.net.gateway, "192.168.1.1");
    strcpy(s.net.mac, "34:85:18:9C:4E:21");
    s.net.rssi_dbm = -58;
    s.net.channel = 6;
    strcpy(s.sys.version, "1.22.0");
    s.sys.clock_min = 14 * 60 + 27;
    s.sys.uptime_s = 12 * 86400 + 4 * 3600 + 17 * 60 + 5;
    s.sys.chip_temp_c = 47;
    s.sys.free_heap_kb = 182;
    s.sys.nut_clients = 2;
    s.sys.nut_port = 3493;
    s.sys.nut_requests = 48213;
    strcpy(s.sys.nut_sessions[0].peer, "192.168.1.20");
    s.sys.nut_sessions[0].age_s = 3 * 3600 + 12 * 60;
    strcpy(s.sys.nut_sessions[1].peer, "192.168.1.45");
    s.sys.nut_sessions[1].age_s = 754;
    const char* const requests[][2] = {{"LIST VAR", "110 items"}, {"GET VAR ups.load", "17"}, {"GET VAR ups.status", "OL"}};
    const uint8_t peers[] = {45, 20, 31};
    for (uint8_t i = 0; i < DISPLAY_NUT_LOG; i++) {
        s.sys.nut_log[i].peer = peers[i];
        strcpy(s.sys.nut_log[i].request, requests[i][0]);
        strcpy(s.sys.nut_log[i].reply, requests[i][1]);
    }
    s.sys.nut_log_count = DISPLAY_NUT_LOG;
    return s;
}

// A trend with a gentle wave, enough to show the plot
void fill(Trend& t, int16_t base, int16_t amplitude) {
    for (uint8_t i = 0; i < t.size(); i++) t.add(static_cast<int16_t>(base + (i % 23 < 12 ? i % 23 : 23 - i % 23) * amplitude / 11));
}

void print(const char* name, const FrameBuffer& fb) {
    printf("%s\n", name);
    for (int16_t y = 0; y < 64; y++) {
        for (int16_t byte = 0; byte < 16; byte++) {
            unsigned v = 0;
            for (int16_t bit = 0; bit < 8; bit++) v = (v << 1) | (fb.pixel(byte * 8 + bit, y) ? 1u : 0u);
            printf("%02x", v);
        }
        printf("\n");
    }
}

}  // namespace

int main() {
    const DisplayState s = sampleState();
    Trend rssi(87), rate(87), temp(69);
    fill(rssi, -62, 8);
    fill(rate, 30, 14);
    fill(temp, 45, 3);
    LifeGrid life;
    life.seed(1250);
    for (uint8_t i = 0; i < 12; i++) life.advance(3);
    ScreenContext c = {};
    c.now_ms = 1000;  // the cursor shows, packets away from the start
    c.countdown_s = DISPLAY_UNKNOWN;
    c.rssi = &rssi;
    c.nut_rate = &rate;
    c.temp = &temp;
    c.page_count = 8;
    c.peak_w = 152;
    c.terminal_at_ms = 0;
    c.life = &life;
    const struct {
        const char* name;
        DisplayPage page;
    } screens[] = {{"network", DisplayPage::NETWORK}, {"nut", DisplayPage::NUT},
                   {"system", DisplayPage::SYSTEM},   {"vu", DisplayPage::VU},
                   {"flow", DisplayPage::FLOW},       {"terminal", DisplayPage::TERMINAL},
                   {"life", DisplayPage::LIFE}};
    FrameBuffer fb;
    for (uint8_t i = 0; i < sizeof(screens) / sizeof(screens[0]); i++) {
        c.page_number = static_cast<uint8_t>(i + 2);
        ScreenRenderer::render(fb, Screen::ONLINE, screens[i].page, s, c);
        print(screens[i].name, fb);
    }
    return 0;
}
