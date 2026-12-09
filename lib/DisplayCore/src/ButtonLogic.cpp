#include "ButtonLogic.h"

ButtonEvent ButtonLogic::update(bool pressed, uint32_t now_ms) {
    if (pressed != raw_) {
        raw_ = pressed;
        raw_since_ms_ = now_ms;
    }
    if (raw_ != stable_ && now_ms - raw_since_ms_ >= DEBOUNCE_MS) {
        stable_ = raw_;
        if (stable_) {
            pressed_at_ms_ = raw_since_ms_;
            long_sent_ = false;
            second_press_ = short_pending_;
            short_pending_ = false;
        } else if (!long_sent_) {
            if (!double_press_) return ButtonEvent::SHORT;
            if (second_press_) {
                second_press_ = false;
                return ButtonEvent::DOUBLE;
            }
            short_pending_ = true;
            released_at_ms_ = raw_since_ms_;
        }
    }
    if (short_pending_ && !stable_ && now_ms - released_at_ms_ >= DOUBLE_WINDOW_MS) {
        short_pending_ = false;
        return ButtonEvent::SHORT;
    }
    if (stable_ && !long_sent_ && now_ms - pressed_at_ms_ >= LONG_MS) {
        long_sent_ = true;
        second_press_ = false;
        return ButtonEvent::LONG;
    }
    return ButtonEvent::NONE;
}
