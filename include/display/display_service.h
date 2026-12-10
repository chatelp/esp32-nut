#ifndef DISPLAY_SERVICE_H
#define DISPLAY_SERVICE_H

#include <stdint.h>
#include "board/board.h"
#include "board/display_settings.h"
#include "DisplayController.h"
#include "display/button_sampler.h"
#include "RetryCount.h"
#include "display/ssd1306_panel.h"

class IUSBHostUPS;
class AppNetworkManager;
class NUTServer;
struct ChipTemperatureReading;
class NtpClock;

// What the status display reads; every pointer may be null until its module is up
struct DisplaySources {
    IUSBHostUPS* ups;
    AppNetworkManager* network;
    NUTServer* nut;
    const ChipTemperatureReading* chip_temperature;
    const NtpClock* clock;  // local time for the night schedule
};

enum class BootItem : uint8_t { USB_HOST, WIFI, NUT_SERVER };

/**
 * @brief Thin adapter of the optional status display (docs/fork/oled-display.md, ADR 0010).
 *
 * It samples the firmware state into a DisplayState once a second, reads the BOOT button
 * about every 50 ms, and sends the frames of DisplayController to the SSD1306 panel. What
 * to draw and when lives in DisplayCore, tested natively; here are only the reads of the
 * other modules, the GPIO and the I2C calls. A disabled display, or a panel that does not
 * answer, costs one check per loop and leaves the rest of the firmware unaffected.
 */
class DisplayService {
public:
    explicit DisplayService(Ssd1306Panel& panel);

    // Starts the panel with the stored settings and shows the boot screen
    void begin(const BoardConfig& board, const DisplaySettings& settings);
    // Settings saved in the web UI, applied at once
    void apply(const DisplaySettings& settings);
    void setSources(const DisplaySources& sources) { _sources = sources; }
    // Tokens of the admin access QR code (double press of BOOT)
    void setAdminLink(AdminLinkPort* link) { _controller.setAdminLink(link); }
    // Why the setup access point is running, shown on the SETUP AP screen
    void setApReason(const char* reason);

    // Boot steps reached in setup(); the frame is sent at once (loop() is not running yet)
    void setBootStep(BootItem item, BootStep step);
    // Firmware upload from the web UI (WebConfigServer::OtaProgressHook)
    void setOta(bool active, uint8_t percent, const char* new_version);

    void loop(uint32_t now_ms);

private:
    static const uint32_t SAMPLE_PERIOD_MS = 1000;
    static const uint32_t TICK_PERIOD_MS = 50;
    static const uint32_t BOOT_TIMEOUT_MS = 30000;
    static const uint32_t BOOT_HOLD_MS = 1000;  // the console shows "ready" this long

    bool running() const { return _settings.enabled && _panel.ready(); }
    void startPanel();
    void applyBrightness();
    void configureController();
    void sample(uint32_t now_ms);
    void sampleUps(uint32_t now_ms);
    void sampleNetwork();
    void sampleSystem();
    int16_t localMinutes() const;
    void sampleNut(DisplaySystem& s) const;
    void updateBoot(uint32_t now_ms);
    // Passes the button changes queued since the last tick, and gives the level now
    bool readButton(uint32_t now_ms);
    void tick(uint32_t now_ms);

    Ssd1306Panel& _panel;
    const BoardConfig* _board = nullptr;
    DisplaySettings _settings = {};
    DisplaySources _sources = {};
    DisplayController _controller;
    ButtonSampler _button;
    DisplayState _state = {};

    uint32_t _begin_ms = 0;
    bool _boot_ready = false;
    uint32_t _boot_ready_ms = 0;
    uint32_t _last_sample_ms = 0;
    uint32_t _last_tick_ms = 0;
    bool _sampled = false;
    bool _dimmed = false;  // night mode at brightness level 1
    bool _panel_lit = false;
    bool _needs_frame = false;
    bool _ups_ok = false;
    uint32_t _ups_lost_ms = 0;
    RetryCount _usb_retry;
};

#endif // DISPLAY_SERVICE_H
