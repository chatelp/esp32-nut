#include "FrameBuffer.h"

#include <string.h>

const FrameBuffer::SegmentStyle FrameBuffer::SEG_SMALL = {10, 18, 2};
const FrameBuffer::SegmentStyle FrameBuffer::SEG_LARGE = {16, 28, 3};

namespace {

// Segments a..g in bits 0..6
const uint8_t SEG_DIGITS[10] = {0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F};
const uint8_t SEG_DASH = 0x40;
const uint8_t SEG_HOURS = 0x74;  // lowercase h: c, e, f, g

const int16_t CELL = 6;
const int16_t GLYPH_W = 5;
const int16_t DIGIT_GAP = 4;
const int16_t COLON_GAP = 5;

}  // namespace

FrameBuffer::FrameBuffer() { clear(); }

void FrameBuffer::clear() { memset(buf_, 0, sizeof(buf_)); }

bool FrameBuffer::pixel(int16_t x, int16_t y) const {
    if (x < 0 || x >= WIDTH || y < 0 || y >= HEIGHT) return false;
    return (buf_[(y / 8) * WIDTH + x] >> (y % 8)) & 1;
}

bool FrameBuffer::operator==(const FrameBuffer& other) const {
    return memcmp(buf_, other.buf_, sizeof(buf_)) == 0;
}

void FrameBuffer::setPixel(int16_t x, int16_t y, Ink ink) {
    if (x < 0 || x >= WIDTH || y < 0 || y >= HEIGHT) return;
    uint8_t& b = buf_[(y / 8) * WIDTH + x];
    const uint8_t bit = static_cast<uint8_t>(1u << (y % 8));
    switch (ink) {
        case Ink::ON: b |= bit; break;
        case Ink::OFF: b &= static_cast<uint8_t>(~bit); break;
        case Ink::XOR: b ^= bit; break;
    }
}

void FrameBuffer::fillRect(int16_t x, int16_t y, int16_t w, int16_t h, Ink ink) {
    for (int16_t j = 0; j < h; j++)
        for (int16_t i = 0; i < w; i++) setPixel(x + i, y + j, ink);
}

void FrameBuffer::hline(int16_t x, int16_t y, int16_t w, Ink ink) { fillRect(x, y, w, 1, ink); }

void FrameBuffer::vline(int16_t x, int16_t y, int16_t h, Ink ink) { fillRect(x, y, 1, h, ink); }

void FrameBuffer::frameRect(int16_t x, int16_t y, int16_t w, int16_t h, Ink ink) {
    hline(x, y, w, ink);
    hline(x, y + h - 1, w, ink);
    vline(x, y + 1, h - 2, ink);
    vline(x + w - 1, y + 1, h - 2, ink);
}

void FrameBuffer::invertRect(int16_t x, int16_t y, int16_t w, int16_t h) { fillRect(x, y, w, h, Ink::XOR); }

void FrameBuffer::bitmap(int16_t x, int16_t y, const Bitmap& b, Ink ink) {
    for (uint8_t j = 0; j < b.h; j++)
        for (uint8_t i = 0; i < b.w; i++)
            if ((b.rows[j] >> (b.w - 1 - i)) & 1) setPixel(x + i, y + j, ink);
}

int16_t FrameBuffer::text(int16_t x, int16_t y, const char* s, Ink ink, uint8_t scale) {
    for (; *s != '\0'; s++) {
        const uint8_t* g = DisplayGlyphs::glyph(*s);
        for (uint8_t r = 0; r < DisplayGlyphs::GLYPH_ROWS; r++)
            for (uint8_t c = 0; c < GLYPH_W; c++)
                if ((g[r] >> (GLYPH_W - 1 - c)) & 1) fillRect(x + c * scale, y + r * scale, scale, scale, ink);
        x += CELL * scale;
    }
    return x;
}

int16_t FrameBuffer::textWidth(const char* s, uint8_t scale) {
    const int16_t n = static_cast<int16_t>(strlen(s));
    return n == 0 ? 0 : n * CELL * scale - scale;
}

void FrameBuffer::line(int16_t x0, int16_t y0, int16_t x1, int16_t y1, Ink ink) {
    const int16_t dx = x1 > x0 ? x1 - x0 : x0 - x1;
    const int16_t dy = y1 > y0 ? y0 - y1 : y1 - y0;  // negative
    const int16_t sx = x0 < x1 ? 1 : -1;
    const int16_t sy = y0 < y1 ? 1 : -1;
    int16_t err = dx + dy;
    for (;;) {
        setPixel(x0, y0, ink);
        if (x0 == x1 && y0 == y1) return;
        const int16_t e2 = 2 * err;
        if (e2 >= dy) {
            err += dy;
            x0 += sx;
        }
        if (e2 <= dx) {
            err += dx;
            y0 += sy;
        }
    }
}

void FrameBuffer::textRight(int16_t xr, int16_t y, const char* s, Ink ink, uint8_t scale) {
    text(xr - textWidth(s, scale) + 1, y, s, ink, scale);
}

int16_t FrameBuffer::textCentre(int16_t y, const char* s, Ink ink, uint8_t scale) {
    const int16_t span = WIDTH - 1 - textWidth(s, scale);
    // floor((127 - width) / 2), also for text wider than the panel
    const int16_t x = span >= 0 ? span / 2 : -((1 - span) / 2);
    text(x, y, s, ink, scale);
    return x;
}

void FrameBuffer::segmentDigit(int16_t x, int16_t y, uint8_t m, const SegmentStyle& st, Ink ink) {
    const int16_t w = st.w, h = st.h, t = st.t;
    const int16_t mid = (h - t) / 2;
    const int16_t low = h - 2 * t - mid;  // height of the lower vertical segments
    if (m & 0x01) fillRect(x + t, y, w - 2 * t, t, ink);                 // a
    if (m & 0x02) fillRect(x + w - t, y + t, t, mid - t, ink);           // b
    if (m & 0x04) fillRect(x + w - t, y + mid + t, t, low, ink);         // c
    if (m & 0x08) fillRect(x + t, y + h - t, w - 2 * t, t, ink);         // d
    if (m & 0x10) fillRect(x, y + mid + t, t, low, ink);                 // e
    if (m & 0x20) fillRect(x, y + t, t, mid - t, ink);                   // f
    if (m & 0x40) fillRect(x + t, y + mid, w - 2 * t, t, ink);           // g
}

void FrameBuffer::segmentText(int16_t x, int16_t y, const char* s, const SegmentStyle& st, Ink ink) {
    for (; *s != '\0'; s++) {
        if (*s == ':') {
            fillRect(x + 2, y + st.h * 28 / 100, st.t, st.t, ink);
            fillRect(x + 2, y + st.h * 66 / 100, st.t, st.t, ink);
            x += st.t + COLON_GAP;
            continue;
        }
        uint8_t mask = 0;
        if (*s >= '0' && *s <= '9') mask = SEG_DIGITS[*s - '0'];
        else if (*s == '-') mask = SEG_DASH;
        else if (*s == 'h') mask = SEG_HOURS;
        segmentDigit(x, y, mask, st, ink);
        x += st.w + DIGIT_GAP;
    }
}

int16_t FrameBuffer::segmentWidth(const char* s, const SegmentStyle& st) {
    int16_t n = 0;
    for (; *s != '\0'; s++) n += *s == ':' ? st.t + COLON_GAP : st.w + DIGIT_GAP;
    return n == 0 ? 0 : n - DIGIT_GAP;
}

bool FrameBuffer::assignShifted(const FrameBuffer& src, uint8_t dx, uint8_t dy) {
    bool changed = false;
    for (int16_t page = 0; page < HEIGHT / 8; page++) {
        for (int16_t x = 0; x < WIDTH; x++) {
            const int16_t sx = x - dx;
            uint8_t v = 0;
            if (sx >= 0) {
                const uint8_t* col = src.buf_ + sx;
                v = static_cast<uint8_t>(col[page * WIDTH] << dy);
                if (dy && page > 0) v |= col[(page - 1) * WIDTH] >> 7;
            }
            uint8_t& d = buf_[page * WIDTH + x];
            if (d != v) {
                d = v;
                changed = true;
            }
        }
    }
    return changed;
}
