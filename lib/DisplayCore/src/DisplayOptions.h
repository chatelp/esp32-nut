#ifndef DISPLAY_OPTIONS_H
#define DISPLAY_OPTIONS_H

#include <stdint.h>

/**
 * @brief The user settings the display logic needs (docs/fork/oled-display.md, "Web UI
 * settings"). The adapter copies them from the stored DisplaySettings; panel settings
 * (pins, address, brightness, rotation) stay in the adapter. Defaults follow the spec.
 */
// What follows a page change with the BOOT button
enum class PageReturn : uint8_t { AFTER_30_S, AFTER_5_MIN, STAY, CAROUSEL };

struct DisplayOptions {
    bool pixel_shift = true;
    uint8_t auto_off_min = 0;  // 0 = never, 10 or 60
    bool history = true;       // power history band
    bool button = true;        // BOOT button: pages and night mode
    bool night_dim = false;    // night mode: lowest brightness instead of a dark panel
    bool night_schedule = false;
    uint16_t night_start_min = 22 * 60;  // local time, minutes after midnight
    uint16_t night_end_min = 7 * 60;
    PageReturn page_return = PageReturn::AFTER_30_S;
    bool admin_qr = true;      // double press of BOOT: admin access QR code
    bool page_network = true;  // secondary screens reached with the BOOT button
    bool page_nut = true;
    bool page_system = true;
    bool page_vu = true;
    bool page_flow = true;
    bool page_terminal = true;
    bool page_life = true;
};

// True when the minute of the day falls in [start, end), a window that may cross midnight
inline bool isNightTime(uint16_t start_min, uint16_t end_min, uint16_t minute) {
    if (start_min <= end_min) return minute >= start_min && minute < end_min;
    return minute >= start_min || minute < end_min;
}

#endif  // DISPLAY_OPTIONS_H
