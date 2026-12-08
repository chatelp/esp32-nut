#ifndef CORE_DISPLAY_SETTINGS_STORE_H
#define CORE_DISPLAY_SETTINGS_STORE_H

#include "board/display_settings.h"

/**
 * Settings of the optional status display (docs/fork/oled-display.md), kept in the NVS
 * namespace "display", outside config_json, so they survive a restart and an OTA update:
 * on, history, rot180, pxshift, button (bool), sda, scl (int8), addr, level, autooff
 * (uint8). load() gives the board defaults for missing keys and passes the result through
 * sanitizeDisplay() (PDR 0002 D4: a wrong saved value must not lock the user out).
 */
class DisplaySettingsStore {
public:
    DisplaySettings load(const BoardConfig& board);
    bool save(const DisplaySettings& settings);
};

#endif // CORE_DISPLAY_SETTINGS_STORE_H
