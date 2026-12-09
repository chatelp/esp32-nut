#ifndef DISPLAY_STATE_H
#define DISPLAY_STATE_H

#include <stdint.h>

/**
 * @brief Everything the status display shows, sampled once a second by the display adapter
 * (docs/fork/oled-display.md). Plain data with no Arduino or ESP-IDF type, so the screen
 * choice and the layouts run in the native unit tests.
 *
 * Numbers use a sentinel when the UPS does not report the value: the layouts then leave the
 * field out ("--" or nothing), as the spec says for each element.
 */

static const int16_t DISPLAY_UNKNOWN = -1;
static const uint8_t DISPLAY_TEXT_MAX = 33;

enum class DisplayBeeper : uint8_t { UNKNOWN, ON, OFF };

// Boot step state on the boot screen
enum class BootStep : uint8_t { PENDING, IN_PROGRESS, DONE };

struct DisplayUps {
    bool connected;          // a supported UPS is attached
    bool stale;              // data can no longer be refreshed (DATA-STALE)
    char status[DISPLAY_TEXT_MAX];  // ups.status, e.g. "OL CHRG", "OB DISCHRG LB"
    int16_t charge;          // battery.charge, %
    int32_t runtime_s;       // battery.runtime, s
    int16_t realpower_w;     // ups.realpower, W
    int16_t realpower_nominal_w;  // ups.realpower.nominal, W: full scale of the VU meter
    int16_t load_pct;        // ups.load, %
    int16_t output_v;        // output.voltage, V (rounded)
    DisplayBeeper beeper;    // ups.beeper.status
    char model[DISPLAY_TEXT_MAX];   // ups.model
    char mfr[DISPLAY_TEXT_MAX];     // ups.mfr
    uint16_t usb_vid;
    uint16_t usb_pid;
    uint32_t stale_since_s;  // seconds since the link was lost (DATA-STALE)
    uint16_t retry;          // reconnection attempts since the link was lost
};

struct DisplayNet {
    bool sta_up;             // station link has an address
    bool ap_mode;            // setup access point is running (SETUP AP)
    char ssid[DISPLAY_TEXT_MAX];
    char ip[16];
    char gateway[16];
    char mac[18];
    int16_t rssi_dbm;        // DISPLAY_UNKNOWN when not connected
    uint8_t channel;
    uint16_t sta_retry;      // Wi-Fi reconnection attempts while the STA link is down
    // Access point mode
    char ap_ssid[DISPLAY_TEXT_MAX];
    char ap_password[DISPLAY_TEXT_MAX];
    char ap_ip[16];
    char ap_reason[DISPLAY_TEXT_MAX];  // e.g. "Wi-Fi not configured"
    uint8_t ap_stations;
};

// One NUT session on the NUT page
static const uint8_t DISPLAY_NUT_SESSIONS = 3;
struct DisplayNutSession {
    char peer[16];           // client IP
    uint32_t age_s;          // time since the session opened
};

// One NUT request and its reply on the NUT terminal
static const uint8_t DISPLAY_NUT_LOG = 3;
struct DisplayNutExchange {
    uint8_t peer;            // last byte of the client IP
    char request[DISPLAY_TEXT_MAX];  // without the UPS name, PASSWORD masked
    char reply[DISPLAY_TEXT_MAX];    // VAR value, number of list items or first line
};

struct DisplaySystem {
    char version[16];        // firmware version without the leading "v"
    uint32_t uptime_s;
    int16_t clock_min;       // local time in minutes after midnight, DISPLAY_UNKNOWN without the time
    int16_t chip_temp_c;     // DISPLAY_UNKNOWN when not sampled
    uint32_t free_heap_kb;
    uint8_t nut_clients;
    DisplayNutSession nut_sessions[DISPLAY_NUT_SESSIONS];  // the first open sessions, in slot order
    uint32_t nut_requests;   // NUT command lines since boot
    uint16_t nut_port;
    DisplayNutExchange nut_log[DISPLAY_NUT_LOG];  // newest first
    uint8_t nut_log_count;
    uint32_t nut_log_seq;    // exchanges since boot: a change means a new one
    bool booting;            // the boot screen is shown until the three steps are done
    BootStep boot_usb;
    BootStep boot_wifi;
    BootStep boot_nut;
    bool ota_active;
    uint8_t ota_percent;
    char ota_new_version[16];
};

struct DisplayState {
    DisplayUps ups;
    DisplayNet net;
    DisplaySystem sys;
};

#endif // DISPLAY_STATE_H
