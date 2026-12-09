#ifndef NUT_TRAFFIC_LOG_H
#define NUT_TRAFFIC_LOG_H

#include <stddef.h>
#include <stdint.h>

/**
 * @brief The last NUT requests and a short form of their replies, for the NUT terminal of the
 * status display (docs/fork/oled-display.md, "NUT terminal"). Hardware-free.
 *
 * The request leaves out the UPS name and masks the PASSWORD argument; the reply keeps the
 * value of a VAR line, the number of items of a list, or the first line as it is.
 */
class NutTrafficLog {
public:
    static const uint8_t SIZE = 3;       // six lines on the screen: request and reply
    static const size_t TEXT_MAX = 33;

    struct Exchange {
        uint8_t peer;                     // last byte of the client IPv4 address, 0 otherwise
        char request[TEXT_MAX];
        char reply[TEXT_MAX];
    };

    // reply_first_line is the first line sent back; reply_lines counts all its lines
    void record(const char* peer_ip, const char* command_line, const char* ups_name,
                const char* reply_first_line, uint32_t reply_lines);
    // age 0 is the newest exchange; false when there are fewer
    bool exchange(uint8_t age, Exchange& out) const;
    // Exchanges recorded since boot, so a reader can tell a new one
    uint32_t sequence() const { return sequence_; }

private:
    Exchange exchanges_[SIZE] = {};
    uint32_t sequence_ = 0;
};

#endif  // NUT_TRAFFIC_LOG_H
