#ifndef ADMIN_LINK_BRIDGE_H
#define ADMIN_LINK_BRIDGE_H

#include <stdio.h>
#include "AdminLink.h"
#include "AdminLinkPort.h"

/**
 * @brief Thin adapter (ADR 0010): the display's AdminLinkPort over the web server's AdminLink,
 * so that DisplayCore and WebAuth stay independent of each other.
 */
class AdminLinkBridge : public AdminLinkPort {
public:
    explicit AdminLinkBridge(AdminLink& link) : _link(link) {}

    bool open(char* token, size_t size, uint32_t now_ms) override {
        if (size < AdminLink::TOKEN_LENGTH + 1) return false;
        _link.issue(now_ms, token);
        return true;
    }

    bool takeRedeemed(char* client, size_t size) override {
        char redeemed[AdminLink::CLIENT_SIZE];
        if (!_link.takeRedeemed(redeemed)) return false;
        snprintf(client, size, "%s", redeemed);
        return true;
    }

    void cancel() override { _link.cancel(); }

private:
    AdminLink& _link;
};

#endif  // ADMIN_LINK_BRIDGE_H
