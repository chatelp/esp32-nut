#include "DisplayController.h"

#include <stdio.h>
#include <string.h>

namespace {

// Pixel shift positions: (0,0) > (1,0) > (1,1) > (0,1)
const uint8_t SHIFT_DX[4] = {0, 1, 1, 0};
const uint8_t SHIFT_DY[4] = {0, 0, 1, 1};

DisplayPage nextPage(DisplayPage page) {
    switch (page) {
        case DisplayPage::MAIN: return DisplayPage::NETWORK;
        case DisplayPage::NETWORK: return DisplayPage::SYSTEM;
        default: return DisplayPage::MAIN;
    }
}

}  // namespace

void DisplayController::configure(const DisplayOptions& options) {
    const bool was_scheduled = options_.night_schedule;
    options_ = options;
    // New settings: the schedule applies again from the current time
    scheduled_night_ = -1;
    // Without the button or the schedule nothing could end the night mode
    if (!options_.button && !options_.night_schedule) night_ = false;
    if (was_scheduled && !options_.night_schedule) night_ = false;
}

void DisplayController::update(const DisplayState& s, bool button_pressed, uint32_t now_ms) {
    if (!started_) {
        started_ = true;
        start_ms_ = now_ms;
        activity_ms_ = now_ms;
        dirty_ = true;
    }
    const ButtonEvent event = button_.update(button_pressed, now_ms);
    trackScreen(s, ScreenSelector::select(s));
    trackBattery(s, now_ms);
    sampleHistory(s, now_ms);
    followSchedule(s);
    if (options_.button) handleButton(event, now_ms);
    if (page_ != DisplayPage::MAIN && now_ms - page_press_ms_ >= PAGE_TIMEOUT_MS) page_ = DisplayPage::MAIN;

    const bool alert = ScreenSelector::isAlert(screen_);
    const bool dark_night = night_ && !options_.night_dim;
    const bool on = alert || !(dark_night || idleExpired(now_ms));
    if (on && !panel_on_) dirty_ = true;
    panel_on_ = on;
    // An alert shows at the normal brightness
    dimmed_ = on && !alert && night_ && options_.night_dim;
    renderFrame(s, now_ms);
}

void DisplayController::trackScreen(const DisplayState& s, Screen screen) {
    if (screen == screen_ && strcmp(status_, s.ups.status) == 0) return;
    // A new screen or ups.status shows at once and leaves the button pages
    screen_ = screen;
    snprintf(status_, sizeof(status_), "%s", s.ups.status);
    page_ = DisplayPage::MAIN;
}

void DisplayController::trackBattery(const DisplayState& s, uint32_t now_ms) {
    const bool on_battery = ScreenSelector::hasStatusToken(s.ups.status, "OB");
    const bool outage_start = on_battery && !on_battery_;
    on_battery_ = on_battery;
    if (outage_start) on_battery_since_ms_ = now_ms;
    // The countdown restarts from each new battery.runtime the UPS reports
    if (outage_start || s.ups.runtime_s != runtime_s_) {
        runtime_s_ = s.ups.runtime_s;
        runtime_at_ms_ = now_ms;
    }
}

void DisplayController::sampleHistory(const DisplayState& s, uint32_t now_ms) {
    if (!s.ups.connected || s.ups.stale) return;
    if (history_sampled_ && now_ms - history_at_ms_ < HISTORY_PERIOD_MS) return;
    history_.add(s.ups.realpower_w, s.ups.load_pct);
    history_sampled_ = true;
    history_at_ms_ = now_ms;
}

void DisplayController::followSchedule(const DisplayState& s) {
    if (!options_.night_schedule || s.sys.clock_min < 0) return;
    const int8_t night = isNightTime(options_.night_start_min, options_.night_end_min,
                                     static_cast<uint16_t>(s.sys.clock_min)) ? 1 : 0;
    if (night == scheduled_night_) return;
    // The first reading only starts a night: during the day it keeps a manual night
    if (scheduled_night_ >= 0 || night) night_ = night != 0;
    scheduled_night_ = night;
}

void DisplayController::handleButton(ButtonEvent event, uint32_t now_ms) {
    if (event == ButtonEvent::NONE) return;
    if (event == ButtonEvent::LONG) {
        // Night mode toggles from what the panel would show without an alert
        night_ = !(night_ || idleExpired(now_ms));
        activity_ms_ = now_ms;
        return;
    }
    const bool was_on = panel_on_;
    activity_ms_ = now_ms;
    if (!was_on) {
        // A short press on a dark panel only turns it on
        night_ = false;
        return;
    }
    if (ScreenSelector::hasPages(screen_)) {
        page_ = nextPage(page_);
        page_press_ms_ = now_ms;
    }
}

bool DisplayController::idleExpired(uint32_t now_ms) const {
    return options_.auto_off_min != 0 && now_ms - activity_ms_ >= options_.auto_off_min * 60000UL;
}

ScreenContext DisplayController::context(uint32_t now_ms) const {
    ScreenContext c = {};
    c.now_ms = now_ms;
    if (runtime_s_ < 0) {
        c.countdown_s = DISPLAY_UNKNOWN;
    } else {
        const int32_t left = runtime_s_ - static_cast<int32_t>((now_ms - runtime_at_ms_) / 1000);
        c.countdown_s = left > 0 ? left : 0;
    }
    c.on_battery_s = on_battery_ ? (now_ms - on_battery_since_ms_) / 1000 : 0;
    c.history = options_.history ? &history_ : nullptr;
    c.night_clock = dimmed_;
    return c;
}

void DisplayController::renderFrame(const DisplayState& s, uint32_t now_ms) {
    ScreenRenderer::render(canvas_, screen_, page_, s, context(now_ms));
    uint8_t position = 0;
    if (options_.pixel_shift) position = static_cast<uint8_t>(((now_ms - start_ms_) / SHIFT_PERIOD_MS) % 4);
    if (frame_.assignShifted(canvas_, SHIFT_DX[position], SHIFT_DY[position])) dirty_ = true;
}
