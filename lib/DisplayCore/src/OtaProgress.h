#ifndef OTA_PROGRESS_H
#define OTA_PROGRESS_H

#include <stddef.h>
#include <stdint.h>

/**
 * @brief Values of the OTA screen of the status display, from the web upload
 * (docs/fork/oled-display.md). Pure logic, so it runs in the native unit tests.
 */

// Firmware version in the app descriptor of the image's first chunk, without a leading "v";
// false and "" when the chunk is too short or is not an ESP-IDF application image
bool otaImageVersion(const uint8_t* chunk, size_t len, char* out, size_t out_size);

// Upload progress from the bytes received and the request length (0 = unknown); at most 99:
// the request also carries the multipart headers, 100 is shown when the upload ends
uint8_t otaPercent(size_t received, size_t content_length);

#endif // OTA_PROGRESS_H
