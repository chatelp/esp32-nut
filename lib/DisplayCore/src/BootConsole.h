#ifndef BOOT_CONSOLE_H
#define BOOT_CONSOLE_H

#include <stdint.h>
#include "DisplayState.h"

/**
 * @brief Lines of the retro console boot screen (docs/fork/oled-display.md, "Boot") and when
 * each one appeared, so the renderer can type it in from that time. A line appears the first
 * time its condition holds and stays, as on a console. The logo splash comes first, for
 * SPLASH_MS from the first update; no line is typed before it ends. Hardware-free.
 */
class BootConsole {
public:
    enum Line : uint8_t { USB, UPS, WIFI, IP, NUT, READY, LINE_COUNT };
    static const uint32_t SPLASH_MS = 2000;

    // Records the lines whose condition holds for the first time
    void update(const DisplayState& s, uint32_t now_ms);
    bool shown(uint8_t line) const { return line < LINE_COUNT && shown_[line]; }
    // When the line starts typing: when it appeared, not before the splash ends; meaningful
    // only when shown()
    uint32_t shownAt(uint8_t line) const;
    // The logo splash is up (from the first update, for SPLASH_MS)
    bool splash(uint32_t now_ms) const { return !started_ || now_ms - start_ms_ < SPLASH_MS; }

private:
    bool started_ = false;
    uint32_t start_ms_ = 0;
    bool shown_[LINE_COUNT] = {};
    uint32_t at_[LINE_COUNT] = {};
};

#endif  // BOOT_CONSOLE_H
