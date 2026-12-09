#ifndef BOOT_CONSOLE_H
#define BOOT_CONSOLE_H

#include <stdint.h>
#include "DisplayState.h"

/**
 * @brief Lines of the retro console boot screen (docs/fork/oled-display.md, "Boot") and when
 * each one appeared, so the renderer can type it in from that time. A line appears the first
 * time its condition holds and stays, as on a console. Hardware-free.
 */
class BootConsole {
public:
    enum Line : uint8_t { USB, UPS, WIFI, IP, NUT, READY, LINE_COUNT };

    // Records the lines whose condition holds for the first time
    void update(const DisplayState& s, uint32_t now_ms);
    bool shown(uint8_t line) const { return line < LINE_COUNT && shown_[line]; }
    // When the line appeared; meaningful only when shown()
    uint32_t shownAt(uint8_t line) const { return line < LINE_COUNT ? at_[line] : 0; }

private:
    bool shown_[LINE_COUNT] = {};
    uint32_t at_[LINE_COUNT] = {};
};

#endif  // BOOT_CONSOLE_H
