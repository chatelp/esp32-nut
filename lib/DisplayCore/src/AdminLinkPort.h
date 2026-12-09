#ifndef ADMIN_LINK_PORT_H
#define ADMIN_LINK_PORT_H

#include <stddef.h>
#include <stdint.h>

/**
 * @brief What the admin access QR code needs from the web side (docs/fork/oled-display.md,
 * "Admin access QR code"): a new one-use token at each showing, the client that used it, and
 * the cancel on an alert. The firmware implements it over the web server's AdminLink; the
 * native tests use a fake.
 */
class AdminLinkPort {
public:
    virtual ~AdminLinkPort() = default;
    // Writes a new token (upper case, alphanumeric QR set); false when none can be issued
    virtual bool open(char* token, size_t size, uint32_t now_ms) = 0;
    // True once after the token was used, with the client address
    virtual bool takeRedeemed(char* client, size_t size) = 0;
    virtual void cancel() = 0;
};

#endif  // ADMIN_LINK_PORT_H
