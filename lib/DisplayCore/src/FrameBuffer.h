#ifndef FRAME_BUFFER_H
#define FRAME_BUFFER_H

#include <stdint.h>
#include "DisplayGlyphs.h"

// How a primitive changes the pixels it covers
enum class Ink : uint8_t { OFF, ON, XOR };

/**
 * @brief 128x64 monochrome frame in the SSD1306 page layout: byte (y / 8) * 128 + x holds
 * 8 vertical pixels, bit y % 8. The adapter sends data() to the panel as it is.
 *
 * Drawing primitives of docs/fork/oled-display.md ("Fonts and drawing primitives"), ported from
 * the mockup: they clip at the panel edges and never allocate.
 */
class FrameBuffer {
public:
    static const int16_t WIDTH = 128;
    static const int16_t HEIGHT = 64;
    static const uint16_t BYTES = WIDTH * HEIGHT / 8;

    // Seven-segment digit size and stroke; a digit advances by w + 4, a colon by t + 5
    struct SegmentStyle {
        uint8_t w;
        uint8_t h;
        uint8_t t;
    };
    static const SegmentStyle SEG_SMALL;  // 10x18, stroke 2
    static const SegmentStyle SEG_LARGE;  // 16x28, stroke 3

    FrameBuffer();

    void clear();
    const uint8_t* data() const { return buf_; }
    bool pixel(int16_t x, int16_t y) const;
    bool operator==(const FrameBuffer& other) const;

    void setPixel(int16_t x, int16_t y, Ink ink = Ink::ON);
    void fillRect(int16_t x, int16_t y, int16_t w, int16_t h, Ink ink = Ink::ON);
    void hline(int16_t x, int16_t y, int16_t w, Ink ink = Ink::ON);
    void vline(int16_t x, int16_t y, int16_t h, Ink ink = Ink::ON);
    void frameRect(int16_t x, int16_t y, int16_t w, int16_t h, Ink ink = Ink::ON);
    // Bresenham line, both ends included
    void line(int16_t x0, int16_t y0, int16_t x1, int16_t y1, Ink ink = Ink::ON);
    void invertRect(int16_t x, int16_t y, int16_t w, int16_t h);
    void bitmap(int16_t x, int16_t y, const Bitmap& b, Ink ink = Ink::ON);

    // 5x7 text in a 6x8 cell, scaled by `scale`; only the glyph pixels are drawn.
    // Returns the x of the next cell.
    int16_t text(int16_t x, int16_t y, const char* s, Ink ink = Ink::ON, uint8_t scale = 1);
    // Text whose last lit column is xr
    void textRight(int16_t xr, int16_t y, const char* s, Ink ink = Ink::ON, uint8_t scale = 1);
    // Text centred on the 127 usable columns; returns its x
    int16_t textCentre(int16_t y, const char* s, Ink ink = Ink::ON, uint8_t scale = 1);
    static int16_t textWidth(const char* s, uint8_t scale = 1);

    // Seven-segment string: digits, ':' (two square dots), '-' (middle bar), 'h' (hours mark)
    // and ' ' (blank digit)
    void segmentText(int16_t x, int16_t y, const char* s, const SegmentStyle& st, Ink ink = Ink::ON);
    static int16_t segmentWidth(const char* s, const SegmentStyle& st);

    // Makes this frame a copy of src moved by (dx, dy), each 0 or 1 (burn-in pixel shift).
    // Pixels moved past the right or bottom edge are dropped. Returns true if the frame changed.
    bool assignShifted(const FrameBuffer& src, uint8_t dx, uint8_t dy);

private:
    void segmentDigit(int16_t x, int16_t y, uint8_t mask, const SegmentStyle& st, Ink ink);

    uint8_t buf_[BYTES];
};

#endif  // FRAME_BUFFER_H
