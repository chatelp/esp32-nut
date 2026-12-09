#ifndef ADMIN_LINK_H
#define ADMIN_LINK_H

#include <stdint.h>
#include "AuthPlatform.h"

/**
 * @brief One-use token of the admin access QR code (docs/fork/oled-display.md, "Admin access
 * QR code"). The display asks for a new token at each showing; the web route /Q/<token>
 * redeems it once, within VALID_MS, for a normal admin session (AuthService::adminLinkLogin).
 * One token at a time: a new one replaces the earlier one. Hardware-free (ADR 0010).
 */
class AdminLink {
public:
    static const uint8_t TOKEN_LENGTH = 12;  // base-32 characters, 60 random bits
    static const uint32_t VALID_MS = 120000;
    static const uint8_t CLIENT_SIZE = 16;   // dotted IPv4 address and its terminator

    explicit AdminLink(IAuthCrypto& crypto) : crypto_(crypto) {}

    // Writes a new token (upper-case base 32, so that the QR code holds it in alphanumeric mode)
    void issue(uint32_t now_ms, char token[TOKEN_LENGTH + 1]);
    // True once for the current token within VALID_MS; records the client for takeRedeemed().
    // A wrong token does not spend the current one.
    bool redeem(const char* token, const char* client, uint32_t now_ms);
    // Forgets the current token (an alert replaced the QR code)
    void cancel();
    // True once after a redeem, with the client address
    bool takeRedeemed(char client[CLIENT_SIZE]);

private:
    IAuthCrypto& crypto_;
    char token_[TOKEN_LENGTH + 1] = {};
    bool valid_ = false;
    uint32_t issued_ms_ = 0;
    bool redeemed_ = false;
    char client_[CLIENT_SIZE] = {};
};

#endif  // ADMIN_LINK_H
