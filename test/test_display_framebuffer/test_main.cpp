#include <unity.h>
#include <stdio.h>
#include "FrameBuffer.h"
#include "DisplayGlyphs.h"

// 1-bit frame buffer and drawing primitives of the status display (docs/fork/oled-display.md,
// "Fonts and drawing primitives")

static FrameBuffer fb;

void setUp(void) { fb.clear(); }
void tearDown(void) {}

// Compares the region at (x, y) with rows of '#' (lit) and '.' (dark)
static void assertRegion(const FrameBuffer& f, int16_t x, int16_t y, const char* const* rows, uint8_t count) {
    char msg[64];
    for (uint8_t j = 0; j < count; j++) {
        for (uint8_t i = 0; rows[j][i] != '\0'; i++) {
            snprintf(msg, sizeof(msg), "pixel %d,%d", x + i, y + j);
            TEST_ASSERT_EQUAL_MESSAGE(rows[j][i] == '#', f.pixel(x + i, y + j), msg);
        }
    }
}

static uint16_t litCount(const FrameBuffer& f) {
    uint16_t n = 0;
    for (int16_t y = 0; y < FrameBuffer::HEIGHT; y++)
        for (int16_t x = 0; x < FrameBuffer::WIDTH; x++) n += f.pixel(x, y) ? 1 : 0;
    return n;
}

void test_buffer_uses_ssd1306_page_layout(void) {
    TEST_ASSERT_EQUAL(1024, FrameBuffer::BYTES);
    fb.setPixel(5, 0);
    TEST_ASSERT_EQUAL_HEX8(0x01, fb.data()[5]);
    fb.setPixel(5, 7);
    TEST_ASSERT_EQUAL_HEX8(0x81, fb.data()[5]);
    fb.setPixel(3, 9);  // page 1, bit 1
    TEST_ASSERT_EQUAL_HEX8(0x02, fb.data()[128 + 3]);
    fb.setPixel(127, 63);
    TEST_ASSERT_EQUAL_HEX8(0x80, fb.data()[1023]);
}

void test_pixel_set_clear_xor_and_clipping(void) {
    fb.setPixel(10, 10, Ink::ON);
    TEST_ASSERT_TRUE(fb.pixel(10, 10));
    fb.setPixel(10, 10, Ink::XOR);
    TEST_ASSERT_FALSE(fb.pixel(10, 10));
    fb.setPixel(10, 10, Ink::XOR);
    TEST_ASSERT_TRUE(fb.pixel(10, 10));
    fb.setPixel(10, 10, Ink::OFF);
    TEST_ASSERT_FALSE(fb.pixel(10, 10));
    fb.setPixel(-1, 0);
    fb.setPixel(128, 0);
    fb.setPixel(0, 64);
    fb.setPixel(0, -3);
    TEST_ASSERT_EQUAL_UINT16(0, litCount(fb));
    TEST_ASSERT_FALSE(fb.pixel(200, 200));
}

void test_fill_rect_lines_and_frame(void) {
    fb.fillRect(2, 3, 4, 2);
    TEST_ASSERT_EQUAL_UINT16(8, litCount(fb));
    TEST_ASSERT_TRUE(fb.pixel(2, 3));
    TEST_ASSERT_TRUE(fb.pixel(5, 4));
    TEST_ASSERT_FALSE(fb.pixel(6, 4));
    fb.clear();
    fb.hline(0, 11, 127);
    TEST_ASSERT_EQUAL_UINT16(127, litCount(fb));
    TEST_ASSERT_FALSE(fb.pixel(127, 11));
    fb.clear();
    fb.vline(4, 60, 10);  // clipped at row 63
    TEST_ASSERT_EQUAL_UINT16(4, litCount(fb));
    fb.clear();
    fb.frameRect(0, 15, 24, 14);
    TEST_ASSERT_EQUAL_UINT16(2 * 24 + 2 * 12, litCount(fb));
    TEST_ASSERT_TRUE(fb.pixel(23, 28));
    TEST_ASSERT_FALSE(fb.pixel(1, 16));
}

void test_invert_region(void) {
    fb.setPixel(1, 1);
    fb.invertRect(0, 0, 3, 3);
    TEST_ASSERT_FALSE(fb.pixel(1, 1));
    TEST_ASSERT_TRUE(fb.pixel(0, 0));
    TEST_ASSERT_EQUAL_UINT16(8, litCount(fb));
}

void test_font_covers_printable_ascii(void) {
    for (char c = 33; c <= 126; c++) {
        bool lit = false;
        const uint8_t* g = DisplayGlyphs::glyph(c);
        for (uint8_t r = 0; r < 7; r++) lit = lit || g[r] != 0;
        char msg[16];
        snprintf(msg, sizeof(msg), "char %d", c);
        TEST_ASSERT_TRUE_MESSAGE(lit, msg);
    }
    // A character outside ASCII 32-126 draws as '?'
    TEST_ASSERT_EQUAL_PTR(DisplayGlyphs::glyph('?'), DisplayGlyphs::glyph('\x7f'));
}

void test_text_draws_5x7_glyphs_in_6x8_cells(void) {
    int16_t end = fb.text(1, 2, "OL");
    TEST_ASSERT_EQUAL_INT16(13, end);
    static const char* const ROWS[] = {
        ".###..#.....",
        "#...#.#.....",
        "#...#.#.....",
        "#...#.#.....",
        "#...#.#.....",
        "#...#.#.....",
        ".###..#####.",
        "............",
    };
    assertRegion(fb, 1, 2, ROWS, 8);
}

void test_text_width_and_alignment(void) {
    TEST_ASSERT_EQUAL_INT16(29, FrameBuffer::textWidth("230 V"));
    TEST_ASSERT_EQUAL_INT16(0, FrameBuffer::textWidth(""));
    TEST_ASSERT_EQUAL_INT16(58, FrameBuffer::textWidth("ESP32", 2));
    // Right-aligned: the last lit column of 'V' is 126
    fb.textRight(126, 31, "230 V");
    TEST_ASSERT_TRUE(fb.pixel(126, 31));
    TEST_ASSERT_FALSE(fb.pixel(127, 31));
    TEST_ASSERT_TRUE(fb.pixel(98, 32));  // left edge of '2'
    fb.clear();
    // Centred: x = floor((127 - width) / 2)
    TEST_ASSERT_EQUAL_INT16(25, fb.textCentre(55, "do not unplug"));
    TEST_ASSERT_TRUE(fb.pixel(29, 55));  // 'd' starts with 01: column 4 of the cell
    TEST_ASSERT_FALSE(fb.pixel(25, 55));
    TEST_ASSERT_TRUE(fb.pixel(26, 57));  // 'd' row 2 is 0D: column 1 lit
}

void test_text_scale_2(void) {
    fb.text(0, 0, "I", Ink::ON, 2);
    // 'I' top row is 0E: columns 1..3 scaled to 2..7
    TEST_ASSERT_FALSE(fb.pixel(1, 0));
    TEST_ASSERT_TRUE(fb.pixel(2, 0));
    TEST_ASSERT_TRUE(fb.pixel(7, 1));
    TEST_ASSERT_FALSE(fb.pixel(8, 0));
    TEST_ASSERT_TRUE(fb.pixel(4, 13));
}

void test_text_in_dark_ink_on_lit_band(void) {
    fb.fillRect(0, 0, 20, 10);
    fb.text(1, 2, "I", Ink::OFF);
    TEST_ASSERT_FALSE(fb.pixel(2, 2));
    TEST_ASSERT_TRUE(fb.pixel(1, 2));
}

void test_small_seven_segment_digit_8(void) {
    fb.segmentText(0, 0, "8", FrameBuffer::SEG_SMALL);
    // 10x18 stroke 2, corners empty
    TEST_ASSERT_FALSE(fb.pixel(0, 0));
    TEST_ASSERT_FALSE(fb.pixel(1, 1));
    TEST_ASSERT_TRUE(fb.pixel(2, 0));
    TEST_ASSERT_TRUE(fb.pixel(7, 1));
    TEST_ASSERT_FALSE(fb.pixel(8, 0));
    TEST_ASSERT_TRUE(fb.pixel(0, 2));
    TEST_ASSERT_TRUE(fb.pixel(9, 7));
    TEST_ASSERT_TRUE(fb.pixel(4, 8));   // middle segment at mid = 8
    TEST_ASSERT_TRUE(fb.pixel(4, 9));
    TEST_ASSERT_TRUE(fb.pixel(0, 15));
    TEST_ASSERT_TRUE(fb.pixel(5, 17));
    TEST_ASSERT_FALSE(fb.pixel(0, 17));
    TEST_ASSERT_FALSE(fb.pixel(10, 5));
}

void test_seven_segment_advance_and_colon(void) {
    TEST_ASSERT_EQUAL_INT16(14 * 3 - 4, FrameBuffer::segmentWidth("100", FrameBuffer::SEG_SMALL));
    TEST_ASSERT_EQUAL_INT16(84, FrameBuffer::segmentWidth("18:32", FrameBuffer::SEG_LARGE));
    fb.segmentText(0, 0, "1:", FrameBuffer::SEG_LARGE);
    // Digit 1 lights segments b and c only (right stroke x 13..15)
    TEST_ASSERT_TRUE(fb.pixel(13, 3));
    TEST_ASSERT_FALSE(fb.pixel(0, 5));
    // Colon dots 3x3 at x+2, y + floor(28*.28) = 7 and y + floor(28*.66) = 18
    TEST_ASSERT_TRUE(fb.pixel(22, 7));
    TEST_ASSERT_TRUE(fb.pixel(24, 9));
    TEST_ASSERT_FALSE(fb.pixel(25, 7));
    TEST_ASSERT_TRUE(fb.pixel(22, 18));
    TEST_ASSERT_FALSE(fb.pixel(22, 10));
}

void test_seven_segment_space_dash_and_hour_mark(void) {
    fb.segmentText(0, 0, " ", FrameBuffer::SEG_SMALL);
    TEST_ASSERT_EQUAL_UINT16(0, litCount(fb));
    fb.segmentText(0, 0, "-", FrameBuffer::SEG_SMALL);
    TEST_ASSERT_EQUAL_UINT16(6 * 2, litCount(fb));
    fb.clear();
    fb.segmentText(0, 0, "h", FrameBuffer::SEG_SMALL);
    TEST_ASSERT_TRUE(fb.pixel(0, 3));    // f
    TEST_ASSERT_FALSE(fb.pixel(9, 3));   // no b
    TEST_ASSERT_TRUE(fb.pixel(9, 12));   // c
}

void test_bitmap_and_xor_bitmap(void) {
    fb.bitmap(9, 18, DisplayGlyphs::BOLT);
    static const char* const BOLT[] = {
        "...##", "..##.", ".##..", "#####", "..##.", ".##..", "##...",
    };
    assertRegion(fb, 9, 18, BOLT, 7);
    fb.bitmap(9, 18, DisplayGlyphs::BOLT, Ink::XOR);
    TEST_ASSERT_EQUAL_UINT16(0, litCount(fb));
    fb.bitmap(2, 30, DisplayGlyphs::WARNING);
    static const char* const WARN[] = {
        "....#....", "...#.#...", "...#.#...", "..#.#.#..",
        "..#.#.#..", ".#.....#.", ".#..#..#.", "#########",
    };
    assertRegion(fb, 2, 30, WARN, 8);
}

void test_shifted_copy_moves_frame_and_reports_change(void) {
    FrameBuffer out;
    fb.setPixel(0, 0);
    fb.setPixel(126, 7);   // crosses a page boundary when shifted down
    fb.setPixel(127, 63);  // falls off the panel
    TEST_ASSERT_TRUE(out.assignShifted(fb, 1, 1));
    TEST_ASSERT_TRUE(out.pixel(1, 1));
    TEST_ASSERT_TRUE(out.pixel(127, 8));
    TEST_ASSERT_FALSE(out.pixel(0, 0));
    TEST_ASSERT_EQUAL_UINT16(2, litCount(out));
    TEST_ASSERT_FALSE(out.assignShifted(fb, 1, 1));
    TEST_ASSERT_TRUE(out.assignShifted(fb, 0, 0));
    TEST_ASSERT_TRUE(out == fb);
    TEST_ASSERT_TRUE(out.assignShifted(fb, 1, 0));
    TEST_ASSERT_TRUE(out.pixel(1, 0));
    TEST_ASSERT_TRUE(out.assignShifted(fb, 0, 1));
    TEST_ASSERT_TRUE(out.pixel(0, 1));
    TEST_ASSERT_TRUE(out.pixel(126, 8));
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_buffer_uses_ssd1306_page_layout);
    RUN_TEST(test_pixel_set_clear_xor_and_clipping);
    RUN_TEST(test_fill_rect_lines_and_frame);
    RUN_TEST(test_invert_region);
    RUN_TEST(test_font_covers_printable_ascii);
    RUN_TEST(test_text_draws_5x7_glyphs_in_6x8_cells);
    RUN_TEST(test_text_width_and_alignment);
    RUN_TEST(test_text_scale_2);
    RUN_TEST(test_text_in_dark_ink_on_lit_band);
    RUN_TEST(test_small_seven_segment_digit_8);
    RUN_TEST(test_seven_segment_advance_and_colon);
    RUN_TEST(test_seven_segment_space_dash_and_hour_mark);
    RUN_TEST(test_bitmap_and_xor_bitmap);
    RUN_TEST(test_shifted_copy_moves_frame_and_reports_change);
    return UNITY_END();
}
