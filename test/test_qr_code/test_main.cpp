#include <unity.h>
#include <stdio.h>
#include <string.h>
#include "QrCode.h"
#include "qr_golden.h"

// QR code version 2-M of the admin access screen (docs/fork/oled-display.md), compared module
// by module with reference matrices from an independent encoder (qr_golden.h): an even-length
// URL, an odd-length one (6-bit last character) and the longest admin URL (37 characters).

void setUp(void) {}
void tearDown(void) {}

static const size_t GOLDEN_COUNT = sizeof(QR_GOLDEN) / sizeof(QR_GOLDEN[0]);

static void assertMatrix(const QrCode& qr, const char* const rows[QrCode::SIZE], size_t text, uint8_t mask) {
    char msg[64];
    for (uint8_t y = 0; y < QrCode::SIZE; y++) {
        for (uint8_t x = 0; x < QrCode::SIZE; x++) {
            snprintf(msg, sizeof(msg), "text %u mask %u module %u,%u", (unsigned)text, mask, x, y);
            TEST_ASSERT_EQUAL_MESSAGE(rows[y][x] == '1', qr.module(x, y), msg);
        }
    }
}

void test_every_mask_matches_the_reference(void) {
    QrCode qr;
    for (size_t t = 0; t < GOLDEN_COUNT; t++) {
        for (uint8_t m = 0; m < 8; m++) {
            TEST_ASSERT_TRUE(qr.encode(QR_GOLDEN[t].text, m));
            TEST_ASSERT_EQUAL_UINT8(m, qr.mask());
            assertMatrix(qr, QR_GOLDEN[t].masks[m], t, m);
        }
    }
}

// The automatic mask scores the penalty rules of the standard. Encoders read rule 3 (finder-like
// patterns) differently, so the chosen mask may differ from the reference encoder's; any mask
// gives a valid code, and the matrix must be the reference one for that mask.
void test_automatic_mask_gives_a_reference_matrix(void) {
    QrCode qr;
    for (size_t t = 0; t < GOLDEN_COUNT; t++) {
        TEST_ASSERT_TRUE(qr.encode(QR_GOLDEN[t].text));
        TEST_ASSERT_TRUE(qr.mask() < 8);
        assertMatrix(qr, QR_GOLDEN[t].masks[qr.mask()], t, qr.mask());
    }
}

void test_refuses_what_version_2_m_cannot_hold(void) {
    QrCode qr;
    TEST_ASSERT_TRUE(qr.encode("ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789AB"));  // 38, the capacity
    TEST_ASSERT_FALSE(qr.encode("ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789ABC"));  // 39
    TEST_ASSERT_FALSE(qr.encode("http://lower.case"));  // not in the alphanumeric set
    TEST_ASSERT_FALSE(qr.encode(QR_GOLDEN[0].text, 8));  // no such mask
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_every_mask_matches_the_reference);
    RUN_TEST(test_automatic_mask_gives_a_reference_matrix);
    RUN_TEST(test_refuses_what_version_2_m_cannot_hold);
    return UNITY_END();
}
