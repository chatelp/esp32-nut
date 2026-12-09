#include "BootConsole.h"

void BootConsole::update(const DisplayState& s, uint32_t now_ms) {
    const bool identified = s.ups.connected && (s.ups.mfr[0] != '\0' || s.ups.model[0] != '\0');
    const bool ready = s.sys.boot_usb == BootStep::DONE && s.sys.boot_wifi == BootStep::DONE &&
                       s.sys.boot_nut == BootStep::DONE;
    const bool now_shown[LINE_COUNT] = {
        true,
        identified,
        s.sys.boot_wifi != BootStep::PENDING,
        s.net.sta_up,
        s.sys.boot_nut != BootStep::PENDING,
        ready,
    };
    for (uint8_t i = 0; i < LINE_COUNT; i++) {
        if (shown_[i] || !now_shown[i]) continue;
        shown_[i] = true;
        at_[i] = now_ms;
    }
}
