#include "AdminLink.h"

#include <stdio.h>
#include <string.h>

namespace {
const char BASE32[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ234567";
}

void AdminLink::issue(uint32_t now_ms, char token[TOKEN_LENGTH + 1]) {
    uint8_t random[8];
    crypto_.randomBytes(random, sizeof(random));
    uint64_t bits = 0;
    for (uint8_t b : random) bits = (bits << 8) | b;
    for (uint8_t i = 0; i < TOKEN_LENGTH; i++) {
        token_[i] = BASE32[(bits >> (5 * i)) & 0x1F];
    }
    token_[TOKEN_LENGTH] = '\0';
    memcpy(token, token_, sizeof(token_));
    valid_ = true;
    issued_ms_ = now_ms;
    redeemed_ = false;
}

bool AdminLink::redeem(const char* token, const char* client, uint32_t now_ms) {
    if (!valid_ || now_ms - issued_ms_ >= VALID_MS) return false;
    if (strlen(token) != TOKEN_LENGTH) return false;
    // Constant time over the token length, so the timing tells nothing about a guess
    uint8_t diff = 0;
    for (uint8_t i = 0; i < TOKEN_LENGTH; i++) diff |= static_cast<uint8_t>(token[i] ^ token_[i]);
    if (diff != 0) return false;
    valid_ = false;
    redeemed_ = true;
    snprintf(client_, sizeof(client_), "%s", client);
    return true;
}

void AdminLink::cancel() {
    valid_ = false;
    memset(token_, 0, sizeof(token_));
}

bool AdminLink::takeRedeemed(char client[CLIENT_SIZE]) {
    if (!redeemed_) return false;
    redeemed_ = false;
    memcpy(client, client_, CLIENT_SIZE);
    return true;
}
