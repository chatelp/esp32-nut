#ifndef BUTTON_LOGIC_H
#define BUTTON_LOGIC_H

#include <stdint.h>

enum class ButtonEvent : uint8_t { NONE, SHORT, LONG };

/**
 * @brief Turns raw samples of the BOOT button into debounced events (docs/fork/oled-display.md,
 * "BOOT button"): SHORT when released before 2 s, LONG once when held for 2 s (nothing on the
 * release that follows). A level counts once it has been stable for DEBOUNCE_MS; the press
 * time is the first edge of the stable level. Safe across the millis() wrap.
 */
class ButtonLogic {
public:
    static const uint32_t DEBOUNCE_MS = 30;
    static const uint32_t LONG_MS = 2000;

    // pressed: true while the button is held (the adapter inverts the active-low GPIO)
    ButtonEvent update(bool pressed, uint32_t now_ms);

private:
    bool raw_ = false;
    uint32_t raw_since_ms_ = 0;
    bool stable_ = false;
    uint32_t pressed_at_ms_ = 0;
    bool long_sent_ = false;
};

#endif  // BUTTON_LOGIC_H
