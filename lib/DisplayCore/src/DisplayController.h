#ifndef DISPLAY_CONTROLLER_H
#define DISPLAY_CONTROLLER_H

#include <stdint.h>
#include "ButtonLogic.h"
#include "DisplayOptions.h"
#include "DisplayState.h"
#include "FrameBuffer.h"
#include "PowerHistory.h"
#include "ScreenRenderer.h"
#include "ScreenSelector.h"

/**
 * @brief The status display as the adapter sees it (docs/fork/oled-display.md): it takes the
 * sampled state and the BOOT button level, and gives the frame to send and whether the panel
 * is lit. Hardware-free (ADR 0010); the adapter only drives I2C and reads GPIO 0.
 *
 * It owns the time-based rules: current page and its 30 s return to main, return to main on a
 * ups.status change, night mode (long press) and auto-off with wake-up on alert, pixel shift
 * every 60 s, the local runtime countdown and the on-battery timer, the history sampling every
 * 36 s and the animation clock.
 */
class DisplayController {
public:
    static const uint32_t PAGE_TIMEOUT_MS = 30000;
    static const uint32_t HISTORY_PERIOD_MS = 36000;
    static const uint32_t SHIFT_PERIOD_MS = 60000;

    void configure(const DisplayOptions& options);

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

private:
    void trackScreen(const DisplayState& s, Screen screen);
    void trackBattery(const DisplayState& s, uint32_t now_ms);
    void sampleHistory(const DisplayState& s, uint32_t now_ms);
    void handleButton(ButtonEvent event, uint32_t now_ms);
    void followSchedule(const DisplayState& s);
    bool idleExpired(uint32_t now_ms) const;
    ScreenContext context(uint32_t now_ms) const;
    void renderFrame(const DisplayState& s, uint32_t now_ms);

    DisplayOptions options_;
    ButtonLogic button_;
    PowerHistory history_;
    FrameBuffer canvas_;  // the frame as drawn
    FrameBuffer frame_;   // the frame as sent, shifted

    bool started_ = false;
    uint32_t start_ms_ = 0;
    Screen screen_ = Screen::BOOT;
    DisplayPage page_ = DisplayPage::MAIN;
    char status_[DISPLAY_TEXT_MAX] = {};
    uint32_t page_press_ms_ = 0;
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
};

#endif  // DISPLAY_CONTROLLER_H
