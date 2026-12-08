#include <unity.h>
#include <string.h>
#include "OtaProgress.h"

// What the status display shows during a web upload (docs/fork/oled-display.md, OTA screen)

static uint8_t image[128];

// ESP-IDF image: 24-byte image header, 8-byte segment header, then esp_app_desc_t with its
// magic word (0xABCD5432, little endian) and the version at offset 16 of the descriptor
static void makeImage(const char* version) {
    memset(image, 0, sizeof(image));
    image[0] = 0xE9;
    image[32] = 0x32;
    image[33] = 0x54;
    image[34] = 0xCD;
    image[35] = 0xAB;
    strncpy(reinterpret_cast<char*>(image + 48), version, 31);
}

void setUp(void) {}
void tearDown(void) {}

void test_version_read_from_the_app_descriptor(void) {
    makeImage("v1.23.0");
    char out[16];
    TEST_ASSERT_TRUE(otaImageVersion(image, sizeof(image), out, sizeof(out)));
    TEST_ASSERT_EQUAL_STRING("1.23.0", out);  // the screen adds the "v"
}

void test_version_without_prefix_kept(void) {
    makeImage("1.23.0-fork");
    char out[16];
    TEST_ASSERT_TRUE(otaImageVersion(image, sizeof(image), out, sizeof(out)));
    TEST_ASSERT_EQUAL_STRING("1.23.0-fork", out);
}

void test_version_truncated_to_the_output(void) {
    makeImage("v1.23.0-very-long-suffix");
    char out[8];
    TEST_ASSERT_TRUE(otaImageVersion(image, sizeof(image), out, sizeof(out)));
    TEST_ASSERT_EQUAL_STRING("1.23.0-", out);
}

void test_no_version_without_the_magic_word(void) {
    makeImage("v1.23.0");
    image[35] = 0x00;
    char out[16] = "x";
    TEST_ASSERT_FALSE(otaImageVersion(image, sizeof(image), out, sizeof(out)));
    TEST_ASSERT_EQUAL_STRING("", out);
}

void test_no_version_from_a_short_chunk(void) {
    makeImage("v1.23.0");
    char out[16] = "x";
    TEST_ASSERT_FALSE(otaImageVersion(image, 60, out, sizeof(out)));
    TEST_ASSERT_EQUAL_STRING("", out);
}

void test_percent_of_the_request_body(void) {
    TEST_ASSERT_EQUAL_UINT8(0, otaPercent(0, 1000));
    TEST_ASSERT_EQUAL_UINT8(40, otaPercent(400, 1000));
    // The body carries the multipart headers: 100 % only when the upload ends
    TEST_ASSERT_EQUAL_UINT8(99, otaPercent(1000, 1000));
    TEST_ASSERT_EQUAL_UINT8(99, otaPercent(1200, 1000));
}

void test_percent_unknown_length(void) {
    TEST_ASSERT_EQUAL_UINT8(0, otaPercent(5000, 0));
}

void test_percent_large_image(void) {
    // 1.6 MB image: no overflow in the product
    TEST_ASSERT_EQUAL_UINT8(50, otaPercent(1600000, 3200000));
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_version_read_from_the_app_descriptor);
    RUN_TEST(test_version_without_prefix_kept);
    RUN_TEST(test_version_truncated_to_the_output);
    RUN_TEST(test_no_version_without_the_magic_word);
    RUN_TEST(test_no_version_from_a_short_chunk);
    RUN_TEST(test_percent_of_the_request_body);
    RUN_TEST(test_percent_unknown_length);
    RUN_TEST(test_percent_large_image);
    return UNITY_END();
}
