#ifndef BUTTON_LOGIC_H
#define BUTTON_LOGIC_H

#include <stdint.h>

enum class ButtonEvent : uint8_t { NONE, SHORT, LONG, DOUBLE };

/**
 * @brief Turns raw samples of the BOOT button into debounced events (docs/fork/oled-display.md,
 * "BOOT button"): SHORT when released before 2 s, LONG once when held for 2 s (nothing on the
 * release that follows). A level counts once it has been stable for DEBOUNCE_MS; the press
 * time is the first edge of the stable level. Safe across the millis() wrap.
 *
 * With the double press on (admin access QR code), a short press waits DOUBLE_WINDOW_MS after
 * its release: a second short press in the window gives DOUBLE instead of two SHORT, and a
 * second press held 2 s gives LONG alone.
 *
 * A level that lasted DEBOUNCE_MS counts at its next change, so the logic also works from the
 * level changes alone: edge() takes them, with their time, from a sampler faster than the
 * calls to update().
 */
class ButtonLogic {
public:
    static const uint32_t DEBOUNCE_MS = 30;
    static const uint32_t LONG_MS = 2000;
    static const uint32_t DOUBLE_WINDOW_MS = 400;

    void setDoublePress(bool on) { double_press_ = on; }

    // pressed: true while the button is held (the adapter inverts the active-low GPIO).
    // Returns the events of the edges first, one per call.
    ButtonEvent update(bool pressed, uint32_t now_ms);
    // A level change seen at at_ms, between two update() calls, in time order
    void edge(bool pressed, uint32_t at_ms);

private:
    static const uint8_t QUEUE_SIZE = 4;

    ButtonEvent step(bool pressed, uint32_t now_ms);
    ButtonEvent settle(uint32_t now_ms);

    ButtonEvent queue_[QUEUE_SIZE] = {};  // events of the edges, oldest first
    uint8_t queued_ = 0;
    bool raw_ = false;
    uint32_t raw_since_ms_ = 0;
    bool stable_ = false;
    uint32_t pressed_at_ms_ = 0;
    bool long_sent_ = false;
    bool double_press_ = false;
    bool short_pending_ = false;  // a short press waiting for the double press window
    uint32_t released_at_ms_ = 0;
    bool second_press_ = false;   // the current press came within the window
};

#endif  // BUTTON_LOGIC_H
