#ifndef DISPLAY_GLYPHS_H
#define DISPLAY_GLYPHS_H

#include <stdint.h>

/**
 * @brief 1-bit bitmap up to 32 pixels wide: one row per entry, bit (w - 1 - i) is column i.
 */
struct Bitmap {
    uint8_t w;
    uint8_t h;
    const uint32_t* rows;
};

/**
 * @brief Font and icon data of the status display, ported from the mockup
 * (docs/fork/assets/oled-mockups.html). Constant data only, kept in flash.
 */
namespace DisplayGlyphs {

static const uint8_t GLYPH_ROWS = 7;

// 5x7 glyph of an ASCII 32-126 character: 7 rows, bit 4 is the leftmost column.
// Any other character gives the '?' glyph.
const uint8_t* glyph(char c);

extern const Bitmap BELL;           // 7x8, beeper
extern const Bitmap MONITOR;        // 7x7, NUT clients
extern const Bitmap BOLT;           // 5x7, charging
extern const Bitmap WARNING;        // 9x8, low battery
extern const Bitmap WIFI_CROSS;     // 5x5, STA link down
extern const Bitmap UNPLUG_CROSS;   // 3x3, between plug and socket (DATA-STALE)
extern const Bitmap MOON;           // 7x7, night clock
extern const Bitmap NUT_LOGO;       // 32x32, NUTshell logo (boot splash)

}  // namespace DisplayGlyphs

#endif  // DISPLAY_GLYPHS_H
