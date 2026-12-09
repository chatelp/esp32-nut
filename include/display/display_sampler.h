#ifndef DISPLAY_SAMPLER_H
#define DISPLAY_SAMPLER_H

#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "DisplayState.h"

/**
 * @brief Turns the NUT variables of the UPS into the values of the status display.
 *
 * Pure logic, so it runs in the native unit tests: the display adapter passes a lookup
 * over the UPS data (nullptr for a missing key) and fills the rest of DisplayState itself.
 * A missing or non-numeric value becomes DISPLAY_UNKNOWN, decimals are rounded.
 */

typedef const char* (*DisplayLookup)(void* ctx, const char* key);

// Bounded copy that always terminates the string; nullptr gives ""
inline void copyDisplayText(char* out, size_t size, const char* text) {
    if (size == 0) return;
    if (!text) text = "";
    strncpy(out, text, size - 1);
    out[size - 1] = '\0';
}

// Rounded number, or DISPLAY_UNKNOWN when the text is missing, empty or not a number
inline long displayNumber(const char* text) {
    if (!text || !*text) return DISPLAY_UNKNOWN;
    char* end = nullptr;
    const double v = strtod(text, &end);
    if (end == text) return DISPLAY_UNKNOWN;
    return lround(v);
}

inline DisplayBeeper displayBeeper(const char* text) {
    if (!text) return DisplayBeeper::UNKNOWN;
    if (strcmp(text, "enabled") == 0) return DisplayBeeper::ON;
    if (strcmp(text, "disabled") == 0 || strcmp(text, "muted") == 0) return DisplayBeeper::OFF;
    return DisplayBeeper::UNKNOWN;
}

// Fills the values that come from NUT variables; connection, status and link fields
// are set by the caller
inline void fillDisplayUps(DisplayUps& u, DisplayLookup lookup, void* ctx) {
    u.charge = (int16_t)displayNumber(lookup(ctx, "battery.charge"));
    u.runtime_s = (int32_t)displayNumber(lookup(ctx, "battery.runtime"));
    u.realpower_w = (int16_t)displayNumber(lookup(ctx, "ups.realpower"));
    u.realpower_nominal_w = (int16_t)displayNumber(lookup(ctx, "ups.realpower.nominal"));
    u.load_pct = (int16_t)displayNumber(lookup(ctx, "ups.load"));
    u.output_v = (int16_t)displayNumber(lookup(ctx, "output.voltage"));
    u.beeper = displayBeeper(lookup(ctx, "ups.beeper.status"));
    copyDisplayText(u.model, sizeof(u.model), lookup(ctx, "ups.model"));
    copyDisplayText(u.mfr, sizeof(u.mfr), lookup(ctx, "ups.mfr"));
}

#endif // DISPLAY_SAMPLER_H
