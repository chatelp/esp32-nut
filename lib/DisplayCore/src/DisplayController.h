#ifndef DISPLAY_CONTROLLER_H
#define DISPLAY_CONTROLLER_H

#include <stdint.h>
#include "BootConsole.h"
#include "ButtonLogic.h"
#include "LifeGrid.h"
#include "DisplayOptions.h"
#include "DisplayState.h"
#include "FrameBuffer.h"
#include "AdminLinkPort.h"
#include "PowerHistory.h"
#include "QrCode.h"
#include "ScreenRenderer.h"
#include "ScreenSelector.h"

/**
 * @brief The status display as the adapter sees it (docs/fork/oled-display.md): it takes the
 * sampled state and the BOOT button level, and gives the frame to send and whether the panel
 * is lit. Hardware-free (ADR 0010); the adapter only drives I2C and reads GPIO 0.
 *
 * It owns the time-based rules: current page and what follows a page change (return to main
 * after 30 s or 5 min, stay, carousel), return to main on a ups.status change, night mode
 * (long press, schedule) and auto-off with wake-up on alert, pixel shift every 60 s, the local
 * runtime countdown and the on-battery timer, the sampling of the trends (power every 30 s,
 * RSSI and NUT requests every 10 s, chip temperature every minute, the VU peak every second),
 * the arrival of NUT exchanges, the Game of Life generations and the animation clock, and the
 * admin access QR code (double press, 60 s, 5 s confirmation after the scan).
 */
// Admin access QR code, shown over any screen but an alert
enum class AdminView : uint8_t { NONE, QR, OPENED };

class DisplayController {
public:
    static const uint32_t PAGE_TIMEOUT_MS = 30000;
    static const uint32_t PAGE_TIMEOUT_LONG_MS = 300000;
    static const uint32_t CAROUSEL_MS = 10000;
    static const uint32_t FAST_PERIOD_MS = 10000;  // RSSI and NUT requests
    static const uint32_t TEMP_PERIOD_MS = 60000;
    static const uint32_t HISTORY_PERIOD_MS = 30000;
    static const uint32_t SHIFT_PERIOD_MS = 60000;
    static const uint32_t PEAK_PERIOD_MS = 1000;   // one power reading a second for the VU peak
    static const uint32_t LIFE_PERIOD_MS = 500;    // one generation every half second
    static const uint32_t PAGE_BADGE_MS = 2000;  // n/N badge of the full pages
    static const uint32_t QR_SHOW_MS = 60000;
    static const uint32_t OPENED_SHOW_MS = 5000;

    void configure(const DisplayOptions& options);
    // Source of the admin access tokens; without one the double press is off
    void setAdminLink(AdminLinkPort* link);
    // A level change of the BOOT button seen at at_ms by the adapter's sampler, between two
    // update() calls (the frame write blocks the loop longer than a quick press)
    void buttonEdge(bool pressed, uint32_t at_ms);

    // Called about every 50 ms with the latest state (refreshed once a second) and the button
    // level (true = pressed). Renders the frame.
    void update(const DisplayState& s, bool button_pressed, uint32_t now_ms);

    // The frame to send, pixel shift applied
    const FrameBuffer& frame() const { return frame_; }
    // False while the panel must be dark (night mode, auto-off, no alert)
    bool panelOn() const { return panel_on_; }
    // True while the panel shows the night mode at the lowest brightness
    bool dimmed() const { return dimmed_; }
    // True when the frame changed, or the panel turned on, since clearDirty()
    bool frameDirty() const { return dirty_; }
    void clearDirty() { dirty_ = false; }

    Screen screen() const { return screen_; }
    DisplayPage page() const { return page_; }
    const LifeGrid& life() const { return life_; }
    AdminView adminView() const { return admin_; }

private:
    void trackScreen(const DisplayState& s, Screen screen);
    void trackBattery(const DisplayState& s, uint32_t now_ms);
    void sampleHistory(const DisplayState& s, uint32_t now_ms);
    void sampleNetwork(const DisplayState& s, uint32_t now_ms);
    void sampleTemperature(const DisplayState& s, uint32_t now_ms);
    void samplePeak(const DisplayState& s, uint32_t now_ms);
    void trackNutLog(const DisplayState& s, uint32_t now_ms);
    void runLife(const DisplayState& s, uint32_t now_ms);
    void followPageReturn(uint32_t now_ms);
    bool pageEnabled(DisplayPage page) const;
    DisplayPage nextPage(DisplayPage page) const;
    uint8_t pageNumber(DisplayPage page) const;
    uint8_t pageCount() const;
    void handleButton(ButtonEvent event, const DisplayState& s, uint32_t now_ms);
    bool adminQrEnabled() const;
    void showAdminQr(const DisplayState& s, uint32_t now_ms);
    void followAdmin(uint32_t now_ms);
    void followSchedule(const DisplayState& s);
    bool idleExpired(uint32_t now_ms) const;
    ScreenContext context(uint32_t now_ms) const;
    void renderFrame(const DisplayState& s, uint32_t now_ms);

    DisplayOptions options_;
    ButtonLogic button_;
    PowerHistory history_;
    BootConsole boot_;    // lines of the boot screen, recorded while the board boots
    Trend rssi_{87};      // 15 minutes
    Trend nut_rate_{87};
    Trend temp_{69};      // 69 minutes
    Trend peak_{60};      // one minute of ups.realpower for the VU peak
    LifeGrid life_;
    FrameBuffer canvas_;  // the frame as drawn
    FrameBuffer frame_;   // the frame as sent, shifted

    bool started_ = false;
    uint32_t start_ms_ = 0;
    Screen screen_ = Screen::BOOT;
    DisplayPage page_ = DisplayPage::MAIN;
    char status_[DISPLAY_TEXT_MAX] = {};
    uint32_t page_press_ms_ = 0;  // last page change, by the button or the carousel
    bool carousel_ = false;
    uint32_t activity_ms_ = 0;  // last button event, for auto-off
    bool night_ = false;
    // Last schedule state seen: night starts or ends only when it changes, so a long press
    // holds until the next change. -1 until the time is known with the schedule on
    int8_t scheduled_night_ = -1;
    bool panel_on_ = true;
    bool dimmed_ = false;
    bool dirty_ = false;

    bool on_battery_ = false;
    uint32_t on_battery_since_ms_ = 0;
    int32_t runtime_s_ = DISPLAY_UNKNOWN;  // last battery.runtime reported
    uint32_t runtime_at_ms_ = 0;

    bool history_sampled_ = false;
    uint32_t history_at_ms_ = 0;
    bool network_sampled_ = false;
    uint32_t network_at_ms_ = 0;
    // NUT request totals of the last minute, one every 10 s, oldest first
    uint32_t request_totals_[7] = {};
    uint8_t request_count_ = 0;
    bool temp_sampled_ = false;
    uint32_t temp_at_ms_ = 0;
    bool peak_sampled_ = false;
    uint32_t peak_at_ms_ = 0;
    uint32_t nut_log_seq_ = 0;
    uint32_t terminal_at_ms_ = 0;  // when the newest NUT exchange was seen
    uint32_t life_at_ms_ = 0;      // last generation

    AdminLinkPort* link_ = nullptr;
    AdminView admin_ = AdminView::NONE;
    uint32_t admin_at_ms_ = 0;  // when the QR code or the confirmation showed
    QrCode qr_;
    char admin_client_[16] = {};
};

#endif  // DISPLAY_CONTROLLER_H
