#include "NutTrafficLog.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

namespace {

uint8_t lastByte(const char* ip) {
    const char* dot = strrchr(ip, '.');
    if (dot == nullptr) return 0;
    return static_cast<uint8_t>(atoi(dot + 1));
}

bool sameWord(const char* word, size_t len, const char* text) {
    return strlen(text) == len && strncasecmp(word, text, len) == 0;
}

// Words of the command line joined by one space, without the UPS name; PASSWORD hides its
// argument
void formatRequest(char* out, size_t size, const char* line, const char* ups_name) {
    size_t used = 0;
    out[0] = '\0';
    bool masked = false;
    const char* p = line;
    for (uint8_t word = 0; *p != '\0'; word++) {
        while (isspace(static_cast<unsigned char>(*p))) p++;
        if (*p == '\0') break;
        const char* start = p;
        while (*p != '\0' && !isspace(static_cast<unsigned char>(*p))) p++;
        const size_t len = static_cast<size_t>(p - start);
        if (word == 0 && sameWord(start, len, "PASSWORD")) {
            snprintf(out, size, "PASSWORD ***");
            masked = true;
        }
        if (masked) return;
        if (strlen(ups_name) == len && strncmp(start, ups_name, len) == 0) continue;
        const int n = snprintf(out + used, size - used, "%s%.*s", used > 0 ? " " : "", static_cast<int>(len), start);
        if (n < 0 || used + n >= size) return;
        used += n;
    }
}

void formatReply(char* out, size_t size, const char* first, uint32_t lines) {
    if (strncmp(first, "BEGIN LIST", 10) == 0) {
        snprintf(out, size, "%lu items", static_cast<unsigned long>(lines >= 2 ? lines - 2 : 0));
        return;
    }
    const char* open = strchr(first, '"');
    const char* close = open ? strrchr(first, '"') : nullptr;
    if (strncmp(first, "VAR ", 4) == 0 && open != nullptr && close > open) {
        snprintf(out, size, "%.*s", static_cast<int>(close - open - 1), open + 1);
        return;
    }
    snprintf(out, size, "%s", first);
}

}  // namespace

void NutTrafficLog::record(const char* peer_ip, const char* command_line, const char* ups_name,
                           const char* reply_first_line, uint32_t reply_lines) {
    for (uint8_t i = SIZE - 1; i > 0; i--) exchanges_[i] = exchanges_[i - 1];
    Exchange& e = exchanges_[0];
    e.peer = lastByte(peer_ip);
    formatRequest(e.request, sizeof(e.request), command_line, ups_name);
    formatReply(e.reply, sizeof(e.reply), reply_first_line, reply_lines);
    sequence_++;
}

bool NutTrafficLog::exchange(uint8_t age, Exchange& out) const {
    if (age >= SIZE || age >= sequence_) return false;
    out = exchanges_[age];
    return true;
}
