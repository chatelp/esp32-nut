#ifndef RETRY_COUNT_H
#define RETRY_COUNT_H

#include <stdint.h>

/**
 * @brief Attempts since a link was lost, for `retry #N` on the UPS-lost screen
 * (docs/fork/oled-display.md). The source gives a running total of its attempts (USB recovery
 * actions); the count starts again at each loss. A link that was never up counts from boot.
 */
class RetryCount {
public:
    // 0 while the link is up; the attempts since the loss otherwise, capped at 65535
    uint16_t update(bool up, uint32_t total) {
        if (up) {
            up_ = true;
            return 0;
        }
        if (up_) {
            up_ = false;
            base_ = total;
        }
        const uint32_t n = total - base_;
        return n > 0xFFFF ? 0xFFFF : static_cast<uint16_t>(n);
    }

private:
    bool up_ = false;
    uint32_t base_ = 0;
};

#endif  // RETRY_COUNT_H
