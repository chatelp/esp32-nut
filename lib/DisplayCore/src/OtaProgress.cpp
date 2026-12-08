#include "OtaProgress.h"

#include <string.h>

namespace {

// esp_image_header_t (24 bytes) and the first esp_image_segment_header_t (8 bytes) come
// before esp_app_desc_t, whose version field starts 16 bytes in
const size_t APP_DESC_OFFSET = 32;
const size_t VERSION_OFFSET = APP_DESC_OFFSET + 16;
const size_t VERSION_LEN = 32;
const uint8_t APP_DESC_MAGIC[4] = { 0x32, 0x54, 0xCD, 0xAB };  // 0xABCD5432, little endian

}  // namespace

bool otaImageVersion(const uint8_t* chunk, size_t len, char* out, size_t out_size) {
    if (out_size == 0) return false;
    out[0] = '\0';
    if (!chunk || len < VERSION_OFFSET + VERSION_LEN) return false;
    if (memcmp(chunk + APP_DESC_OFFSET, APP_DESC_MAGIC, sizeof(APP_DESC_MAGIC)) != 0) return false;
    const char* version = reinterpret_cast<const char*>(chunk + VERSION_OFFSET);
    size_t n = strnlen(version, VERSION_LEN);
    if (n > 0 && (version[0] == 'v' || version[0] == 'V')) {
        version++;
        n--;
    }
    if (n >= out_size) n = out_size - 1;
    memcpy(out, version, n);
    out[n] = '\0';
    return true;
}

uint8_t otaPercent(size_t received, size_t content_length) {
    if (content_length == 0) return 0;
    const uint64_t pct = static_cast<uint64_t>(received) * 100 / content_length;
    return pct > 99 ? 99 : static_cast<uint8_t>(pct);
}
