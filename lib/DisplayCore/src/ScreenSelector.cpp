#include "ScreenSelector.h"

#include <string.h>

namespace ScreenSelector {

Screen select(const DisplayState& s) {
    if (s.sys.ota_active) return Screen::OTA;
    if (s.sys.booting) return Screen::BOOT;
    if (s.net.ap_mode) return Screen::SETUP_AP;
    const bool on_battery = hasStatusToken(s.ups.status, "OB");
    // LB on mains (charging after an outage) is not the shutdown screen
    if (on_battery && hasStatusToken(s.ups.status, "LB")) return Screen::LOW_BATTERY;
    if (on_battery) return Screen::ON_BATTERY;
    if (!s.ups.connected || s.ups.stale) return Screen::DATA_STALE;
    if (hasStatusToken(s.ups.status, "CHRG")) return Screen::CHARGING;
    return Screen::ONLINE;
}

bool isAlert(Screen screen) {
    switch (screen) {
        case Screen::OTA:
        case Screen::SETUP_AP:
        case Screen::LOW_BATTERY:
        case Screen::ON_BATTERY:
        case Screen::DATA_STALE:
            return true;
        default:
            return false;
    }
}

bool hasPages(Screen screen) {
    return screen != Screen::OTA && screen != Screen::BOOT && screen != Screen::SETUP_AP;
}

bool hasStatusToken(const char* status, const char* token) {
    const size_t len = strlen(token);
    for (const char* p = status; *p != '\0';) {
        while (*p == ' ') p++;
        const char* end = p;
        while (*end != '\0' && *end != ' ') end++;
        if (static_cast<size_t>(end - p) == len && strncmp(p, token, len) == 0) return true;
        p = end;
    }
    return false;
}

}  // namespace ScreenSelector
