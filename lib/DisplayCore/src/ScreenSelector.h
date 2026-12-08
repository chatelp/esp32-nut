#ifndef SCREEN_SELECTOR_H
#define SCREEN_SELECTOR_H

#include <stdint.h>
#include "DisplayState.h"

// Screens of the status display (docs/fork/oled-display.md, "Screens")
enum class Screen : uint8_t {
    OTA,
    BOOT,
    SETUP_AP,
    LOW_BATTERY,
    ON_BATTERY,
    DATA_STALE,
    CHARGING,
    ONLINE,
};

/**
 * @brief Chooses the screen from the state ("Screen selection and refresh"): the first that
 * applies in OTA > boot > SETUP AP > LB > OB > DATA-STALE > OL CHRG > OL. Wi-Fi lost is a
 * variant of the main screen, not a screen.
 */
namespace ScreenSelector {

Screen select(const DisplayState& s);

// The screens that turn on a display put off by night mode or auto-off
bool isAlert(Screen screen);

// The screens from which the BOOT button opens the Network and System pages
bool hasPages(Screen screen);

// True if `token` is one of the space-separated words of ups.status
bool hasStatusToken(const char* status, const char* token);

}  // namespace ScreenSelector

#endif  // SCREEN_SELECTOR_H
