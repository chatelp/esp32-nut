#ifndef SCREEN_RENDERER_H
#define SCREEN_RENDERER_H

#include <stdint.h>
#include "BootConsole.h"
#include "DisplayState.h"
#include "FrameBuffer.h"
#include "LifeGrid.h"
#include "PowerHistory.h"
#include "QrCode.h"
#include "ScreenSelector.h"
#include "Trend.h"

// Pages of the BOOT button, in this order; each secondary one can be turned off
enum class DisplayPage : uint8_t { MAIN, NETWORK, NUT, SYSTEM, VU, FLOW, TERMINAL, LIFE };

// What the layouts need beyond the sampled state; computed by the DisplayController
struct ScreenContext {
    uint32_t now_ms;              // clock of the animations (charge fill, LB band, socket, dots)
    int32_t countdown_s;          // local runtime countdown on battery; DISPLAY_UNKNOWN if unknown
    uint32_t on_battery_s;        // time since the switch to battery
    const PowerHistory* history;  // nullptr when the power history setting is off
    bool night_clock;             // the night mode at level 1 shows the night clock, not the main screen
    const Trend* rssi;            // RSSI every 10 s (Network page)
    const Trend* nut_rate;        // NUT requests per minute every 10 s (NUT page)
    const Trend* temp;            // chip temperature every minute (System page)
    uint8_t page_number;          // n/N of the secondary pages; N = 0 draws no number
    uint8_t page_count;
    bool page_badge;              // n/N in a badge on the full pages, just after a page change
    const BootConsole* boot;      // lines of the boot screen; nullptr draws the title only
    int16_t peak_w;               // highest ups.realpower of the last minute (VU meter)
    uint32_t terminal_at_ms;      // when the newest NUT exchange was seen (NUT terminal)
    const LifeGrid* life;         // Game of Life; nullptr draws no cell
};

/**
 * @brief Layouts of docs/fork/oled-display.md, one function per screen, drawing at the spec
 * coordinates (the mockup decides a pixel when the two disagree). Stateless: the same state
 * and context always give the same frame. Text is formatted on the stack, never allocated.
 */
namespace ScreenRenderer {

// Clears the frame, then draws the page (Network, System) or the screen
void render(FrameBuffer& fb, Screen screen, DisplayPage page, const DisplayState& s, const ScreenContext& c);

void drawMain(FrameBuffer& fb, const DisplayState& s, const ScreenContext& c, bool charging);
void drawOnBattery(FrameBuffer& fb, const DisplayState& s, const ScreenContext& c, bool low_battery);
void drawDataStale(FrameBuffer& fb, const DisplayState& s, const ScreenContext& c);
void drawSetupAp(FrameBuffer& fb, const DisplayState& s);
void drawOta(FrameBuffer& fb, const DisplayState& s);
void drawBoot(FrameBuffer& fb, const DisplayState& s, const ScreenContext& c);
void drawNightClock(FrameBuffer& fb, const DisplayState& s, const ScreenContext& c);
// Top-left of the night clock block at minute n: a far jump every minute, every place of
// x 0-42, y 0-24 once in 43 x 25 minutes
void nightClockPosition(uint32_t minute, int16_t& x, int16_t& y);
// The pages keep the header of the current screen, so the UPS status stays visible
void drawNetworkPage(FrameBuffer& fb, const DisplayState& s, Screen screen, const ScreenContext& c);
void drawNutPage(FrameBuffer& fb, const DisplayState& s, Screen screen, const ScreenContext& c);
void drawSystemPage(FrameBuffer& fb, const DisplayState& s, Screen screen, const ScreenContext& c);
void drawVuMeter(FrameBuffer& fb, const DisplayState& s, Screen screen, const ScreenContext& c);
void drawEnergyFlow(FrameBuffer& fb, const DisplayState& s, Screen screen, const ScreenContext& c);
void drawNutTerminal(FrameBuffer& fb, const DisplayState& s, Screen screen, const ScreenContext& c);
void drawGameOfLife(FrameBuffer& fb, const DisplayState& s, Screen screen, const ScreenContext& c);
// Admin access QR code, outside the cycle: clear the frame, then draw the screen
void drawAdminQr(FrameBuffer& fb, const QrCode& qr, uint8_t seconds_left);
void drawAdminOpened(FrameBuffer& fb, const char* client);

}  // namespace ScreenRenderer

#endif  // SCREEN_RENDERER_H
