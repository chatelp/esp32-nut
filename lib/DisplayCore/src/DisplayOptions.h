#ifndef DISPLAY_OPTIONS_H
#define DISPLAY_OPTIONS_H

#include <stdint.h>

/**
 * @brief The user settings the display logic needs (docs/fork/oled-display.md, "Web UI
 * settings"). The adapter copies them from the stored DisplaySettings; panel settings
 * (pins, address, brightness, rotation) stay in the adapter. Defaults follow the spec.
 */
struct DisplayOptions {
    bool pixel_shift = true;
    uint8_t auto_off_min = 0;  // 0 = never, 10 or 60
    bool history = true;       // power history band
    bool button = true;        // BOOT button: pages and night mode
};

#endif  // DISPLAY_OPTIONS_H
