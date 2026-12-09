#ifndef DISPLAY_SETTINGS_H
#define DISPLAY_SETTINGS_H

#include <stdint.h>
#include <stdio.h>
#include "board/board.h"

/**
 * @brief User settings of the optional SSD1306 status display (docs/fork/oled-display.md).
 *
 * Pure logic, so it runs in the native unit tests. The display is off by default; the
 * initial pins come from the board profile (BoardConfig::display). PDR 0002 D4 allows the
 * I2C pins in the web UI because checkDisplaySettings() refuses the GPIOs the board
 * reserves (flash, PSRAM, USB towards the UPS, serial console, status LED, BOOT button)
 * and a panel that does not answer only leaves the display dark: the network, the NUT
 * server and the web UI do not depend on it.
 */
struct DisplaySettings {
    bool enabled;
    int8_t sda;
    int8_t scl;
    uint8_t address;      // 7-bit I2C address: 0x3C or 0x3D
    uint8_t brightness;   // 1-5
    bool rotate_180;
    bool pixel_shift;
    uint8_t auto_off_min; // 0 = never, 10 or 60
    bool history;         // ups.realpower history band
    bool button;          // BOOT button: pages and night mode
    bool night_dim;       // night mode: brightness level 1 instead of a dark panel
    bool night_schedule;  // night mode between night_start_min and night_end_min
    uint16_t night_start_min;  // local time, minutes after midnight
    uint16_t night_end_min;
    uint8_t page_return;  // after a page change: DISPLAY_PAGE_RETURN_*
    bool page_network;    // secondary screens of the BOOT button
    bool page_nut;
    bool page_system;
    bool page_vu;         // geek screens
    bool page_flow;
    bool page_terminal;
    bool page_life;
    bool admin_qr;        // double press of BOOT: admin access QR code
};

static const uint8_t DISPLAY_LEVELS = 5;
static const uint8_t DISPLAY_DEFAULT_LEVEL = 2;
static const uint8_t DISPLAY_ADDRESS_DEFAULT = 0x3C;
static const uint8_t DISPLAY_ADDRESS_ALT = 0x3D;
static const uint16_t DISPLAY_NIGHT_START_DEFAULT = 22 * 60;
static const uint16_t DISPLAY_NIGHT_END_DEFAULT = 7 * 60;
static const uint16_t DISPLAY_MINUTES_PER_DAY = 24 * 60;
// After a page change: back to main after 30 s or 5 min, stay, or carousel of 10 s per screen
static const uint8_t DISPLAY_PAGE_RETURN_30_S = 0;
static const uint8_t DISPLAY_PAGE_RETURN_5_MIN = 1;
static const uint8_t DISPLAY_PAGE_RETURN_STAY = 2;
static const uint8_t DISPLAY_PAGE_RETURN_CAROUSEL = 3;

// Panel registers for one brightness level: contrast (0x81), pre-charge period (0xD9,
// phase 2 in the high nibble) and VCOMH deselect level (0xDB)
struct DisplayBrightness {
    uint8_t contrast;
    uint8_t precharge;
    uint8_t vcomh;
};

// Contrast 1 at full pre-charge and VCOMH is already very bright on a 2.42" SSD1309, so
// the lower levels shorten the pre-charge and lower VCOMH. Pre-charge phases of one clock
// (0x11) leave some rows dark, so two clocks is the floor. A wrong level gives the default
inline DisplayBrightness displayBrightness(uint8_t level) {
    static const DisplayBrightness TABLE[DISPLAY_LEVELS] = {
        { 1, 0x22, 0x00 },
        { 1, 0x44, 0x20 },
        { 1, 0xF1, 0x20 },
        { 16, 0xF1, 0x40 },
        { 64, 0xF1, 0x40 },
    };
    if (level < 1 || level > DISPLAY_LEVELS) level = DISPLAY_DEFAULT_LEVEL;
    return TABLE[level - 1];
}

inline bool isDisplayAutoOff(uint8_t minutes) {
    return minutes == 0 || minutes == 10 || minutes == 60;
}

inline bool hasDisplayOption(const BoardConfig& b) {
    return b.display.available;
}

inline DisplaySettings displayDefaultsFor(const BoardConfig& b) {
    DisplaySettings s = {};
    s.enabled = false;
    s.sda = b.display.available ? b.display.sda : -1;
    s.scl = b.display.available ? b.display.scl : -1;
    s.address = DISPLAY_ADDRESS_DEFAULT;
    s.brightness = DISPLAY_DEFAULT_LEVEL;
    s.rotate_180 = false;
    s.pixel_shift = true;
    s.auto_off_min = 0;
    s.history = true;
    // A zero-filled option (no display) has button 0: available decides first
    s.button = b.display.available && b.display.button >= 0;
    s.night_dim = false;
    s.night_schedule = false;
    s.night_start_min = DISPLAY_NIGHT_START_DEFAULT;
    s.night_end_min = DISPLAY_NIGHT_END_DEFAULT;
    s.page_return = DISPLAY_PAGE_RETURN_30_S;
    s.page_network = true;
    s.page_nut = true;
    s.page_system = true;
    s.page_vu = true;
    s.page_flow = true;
    s.page_terminal = true;
    s.page_life = true;
    s.admin_qr = true;
    return s;
}

inline bool operator==(const DisplaySettings& a, const DisplaySettings& b) {
    return a.enabled == b.enabled && a.sda == b.sda && a.scl == b.scl && a.address == b.address &&
           a.brightness == b.brightness && a.rotate_180 == b.rotate_180 && a.pixel_shift == b.pixel_shift &&
           a.auto_off_min == b.auto_off_min && a.history == b.history && a.button == b.button &&
           a.night_dim == b.night_dim && a.night_schedule == b.night_schedule &&
           a.night_start_min == b.night_start_min && a.night_end_min == b.night_end_min &&
           a.page_return == b.page_return && a.page_network == b.page_network && a.page_nut == b.page_nut &&
           a.page_system == b.page_system && a.page_vu == b.page_vu && a.page_flow == b.page_flow &&
           a.page_terminal == b.page_terminal && a.page_life == b.page_life && a.admin_qr == b.admin_qr;
}

inline bool operator!=(const DisplaySettings& a, const DisplaySettings& b) {
    return !(a == b);
}

struct DisplayCheck {
    bool ok;
    char message[96];  // the first problem found, for the web UI and the API (400)
};

// Checks one I2C pin; false with the reason in out.message
inline bool checkDisplayPin(const BoardConfig& b, int pin, const char* name, DisplayCheck& out) {
    if (pin < 0 || pin > b.spi_eth.gpio_max) {
        snprintf(out.message, sizeof(out.message), "GPIO %d does not exist on this board", pin);
        return false;
    }
    for (uint8_t r = 0; r < b.spi_eth.reserved_count && r < 6; r++) {
        const ReservedGpio& rg = b.spi_eth.reserved[r];
        if (pin >= rg.first && pin <= rg.last) {
            snprintf(out.message, sizeof(out.message), "GPIO %d cannot be used for %s: %s", pin, name, rg.reason);
            return false;
        }
    }
    if (pin == b.led.pin || pin == b.led.power_pin) {
        snprintf(out.message, sizeof(out.message), "GPIO %d cannot be used for %s: status LED", pin, name);
        return false;
    }
    if (pin == b.display.button) {
        snprintf(out.message, sizeof(out.message), "GPIO %d cannot be used for %s: BOOT button", pin, name);
        return false;
    }
    return true;
}

/**
 * Checks the settings the web UI sends. The pins are checked even when the display is off,
 * so a forbidden GPIO is never saved. Returns false with the first problem in out.message.
 */
inline bool checkDisplaySettings(const BoardConfig& b, const DisplaySettings& s, DisplayCheck& out) {
    out.ok = false;
    out.message[0] = '\0';
    if (!b.display.available) {
        snprintf(out.message, sizeof(out.message), "No display support on this board");
        return false;
    }
    if (!checkDisplayPin(b, s.sda, "SDA", out)) return false;
    if (!checkDisplayPin(b, s.scl, "SCL", out)) return false;
    if (s.sda == s.scl) {
        snprintf(out.message, sizeof(out.message), "GPIO %d is used for both SDA and SCL", s.sda);
        return false;
    }
    if (s.address != DISPLAY_ADDRESS_DEFAULT && s.address != DISPLAY_ADDRESS_ALT) {
        snprintf(out.message, sizeof(out.message), "I2C address must be 0x3C or 0x3D");
        return false;
    }
    if (s.brightness < 1 || s.brightness > DISPLAY_LEVELS) {
        snprintf(out.message, sizeof(out.message), "Brightness must be between 1 and 5");
        return false;
    }
    if (!isDisplayAutoOff(s.auto_off_min)) {
        snprintf(out.message, sizeof(out.message), "Auto-off must be 0, 10 or 60 minutes");
        return false;
    }
    if (s.button && b.display.button < 0) {
        snprintf(out.message, sizeof(out.message), "No BOOT button on this board");
        return false;
    }
    if (s.night_start_min >= DISPLAY_MINUTES_PER_DAY || s.night_end_min >= DISPLAY_MINUTES_PER_DAY) {
        snprintf(out.message, sizeof(out.message), "Night times must be between 00:00 and 23:59");
        return false;
    }
    if (s.night_schedule && s.night_start_min == s.night_end_min) {
        snprintf(out.message, sizeof(out.message), "Night start and end must differ");
        return false;
    }
    if (s.page_return > DISPLAY_PAGE_RETURN_CAROUSEL) {
        snprintf(out.message, sizeof(out.message), "After a page change must be 0 to 3");
        return false;
    }
    out.ok = true;
    return true;
}

// Brings a value read from NVS back to something valid: any setting checkDisplaySettings()
// would refuse returns to the default, and the display is turned off if a pin is wrong
inline DisplaySettings sanitizeDisplay(const BoardConfig& b, DisplaySettings s) {
    const DisplaySettings d = displayDefaultsFor(b);
    if (!b.display.available) return d;
    DisplayCheck pin = {};
    if (!checkDisplayPin(b, s.sda, "SDA", pin) || !checkDisplayPin(b, s.scl, "SCL", pin) || s.sda == s.scl) {
        s.sda = d.sda;
        s.scl = d.scl;
        s.enabled = false;
    }
    if (s.address != DISPLAY_ADDRESS_DEFAULT && s.address != DISPLAY_ADDRESS_ALT) s.address = d.address;
    if (s.brightness < 1 || s.brightness > DISPLAY_LEVELS) s.brightness = d.brightness;
    if (!isDisplayAutoOff(s.auto_off_min)) s.auto_off_min = d.auto_off_min;
    if (b.display.button < 0) s.button = false;
    if (s.night_start_min >= DISPLAY_MINUTES_PER_DAY) s.night_start_min = d.night_start_min;
    if (s.night_end_min >= DISPLAY_MINUTES_PER_DAY) s.night_end_min = d.night_end_min;
    if (s.night_start_min == s.night_end_min) s.night_schedule = false;
    if (s.page_return > DISPLAY_PAGE_RETURN_CAROUSEL) s.page_return = d.page_return;
    return s;
}

#endif // DISPLAY_SETTINGS_H
