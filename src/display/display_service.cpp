#include "display/display_service.h"

#include <Arduino.h>
#include <WiFi.h>
#include "esp_timer.h"
#include "USBHostUPS.h"
#include "NUTServer.h"
#include "core/app_logger.h"
#include "core/chip_temp_sampler.h"
#include "display/display_sampler.h"
#include "network/network_manager.h"
#include "network/ntp_clock.h"

#ifndef FIRMWARE_VERSION
#define FIRMWARE_VERSION "dev"
#endif

namespace {

const char* lookupUpsVar(void* ctx, const char* key) {
    const String* v = static_cast<const UPSData*>(ctx)->find(key);
    return v ? v->c_str() : nullptr;
}

void copyString(char* out, size_t size, const String& text) {
    copyDisplayText(out, size, text.c_str());
}

// The screens add the "v"
const char* versionWithoutPrefix(const char* version) {
    return (version[0] == 'v' || version[0] == 'V') ? version + 1 : version;
}

}  // namespace

DisplayService::DisplayService(Ssd1306Panel& panel) : _panel(panel) {}

void DisplayService::begin(const BoardConfig& board, const DisplaySettings& settings) {
    _board = &board;
    _settings = settings;
    _begin_ms = millis();
    _ups_lost_ms = _begin_ms;
    _state.sys.booting = true;
    _state.ups.charge = DISPLAY_UNKNOWN;
    _state.ups.runtime_s = DISPLAY_UNKNOWN;
    _state.ups.realpower_w = DISPLAY_UNKNOWN;
    _state.ups.realpower_nominal_w = DISPLAY_UNKNOWN;
    _state.ups.load_pct = DISPLAY_UNKNOWN;
    _state.ups.output_v = DISPLAY_UNKNOWN;
    _state.net.rssi_dbm = DISPLAY_UNKNOWN;
    _state.sys.chip_temp_c = DISPLAY_UNKNOWN;
    _state.sys.clock_min = DISPLAY_UNKNOWN;
    copyDisplayText(_state.sys.version, sizeof(_state.sys.version), versionWithoutPrefix(FIRMWARE_VERSION));
    copyDisplayText(_state.net.ap_password, sizeof(_state.net.ap_password), board.defaults.ap_password);
    configureController();
    if (_settings.enabled) startPanel();
    tick(_begin_ms);
}

void DisplayService::apply(const DisplaySettings& settings) {
    const bool restart = settings.enabled != _settings.enabled || settings.sda != _settings.sda ||
                         settings.scl != _settings.scl || settings.address != _settings.address;
    _settings = settings;
    configureController();
    if (!restart) {
        if (running()) {
            applyBrightness();
            _panel.setRotated180(_settings.rotate_180);
        }
        return;
    }
    if (_settings.enabled) {
        startPanel();
    } else {
        if (_panel.ready()) _panel.setOn(false);
        _panel.end();
        AppLogger::log("INFO", "[DISPLAY] Off");
    }
}

void DisplayService::applyBrightness() {
    const DisplayBrightness b = displayBrightness(_dimmed ? 1 : _settings.brightness);
    _panel.setBrightness(b.contrast, b.precharge, b.vcomh);
}

void DisplayService::startPanel() {
    if (!_panel.begin(_settings.sda, _settings.scl, _settings.address)) {
        AppLogger::log("WARN", "[DISPLAY] No SSD1306 at 0x%02X on SDA %d / SCL %d: display left dark",
                       (unsigned)_settings.address, (int)_settings.sda, (int)_settings.scl);
        return;
    }
    applyBrightness();
    _panel.setRotated180(_settings.rotate_180);
    // begin() leaves the panel off: tick() turns it on after the first frame
    _panel_lit = false;
    if (_settings.button && _board && _board->display.button >= 0) {
        pinMode(_board->display.button, INPUT_PULLUP);
        if (!_button.begin(_board->display.button)) {
            AppLogger::log("WARN", "[DISPLAY] Button task not started: the button is read by the loop");
        }
    }
    // The new panel needs the whole frame, even if nothing changed on the controller side
    _needs_frame = true;
    AppLogger::log("INFO", "[DISPLAY] SSD1306 at 0x%02X on SDA %d / SCL %d", (unsigned)_settings.address,
                   (int)_settings.sda, (int)_settings.scl);
}

void DisplayService::configureController() {
    DisplayOptions options;
    options.pixel_shift = _settings.pixel_shift;
    options.auto_off_min = _settings.auto_off_min;
    options.history = _settings.history;
    options.button = _settings.button;
    options.night_dim = _settings.night_dim;
    options.night_schedule = _settings.night_schedule;
    options.night_start_min = _settings.night_start_min;
    options.night_end_min = _settings.night_end_min;
    options.page_return = static_cast<PageReturn>(_settings.page_return);
    options.page_network = _settings.page_network;
    options.page_nut = _settings.page_nut;
    options.page_system = _settings.page_system;
    options.page_vu = _settings.page_vu;
    options.page_flow = _settings.page_flow;
    options.page_terminal = _settings.page_terminal;
    options.page_life = _settings.page_life;
    options.admin_qr = _settings.admin_qr;
    _controller.configure(options);
}

void DisplayService::setApReason(const char* reason) {
    copyDisplayText(_state.net.ap_reason, sizeof(_state.net.ap_reason), reason);
}

void DisplayService::setBootStep(BootItem item, BootStep step) {
    switch (item) {
        case BootItem::USB_HOST: _state.sys.boot_usb = step; break;
        case BootItem::WIFI: _state.sys.boot_wifi = step; break;
        case BootItem::NUT_SERVER: _state.sys.boot_nut = step; break;
    }
    tick(millis());
}

void DisplayService::setOta(bool active, uint8_t percent, const char* new_version) {
    const bool changed = active != _state.sys.ota_active || percent != _state.sys.ota_percent;
    _state.sys.ota_active = active;
    _state.sys.ota_percent = percent;
    copyDisplayText(_state.sys.ota_new_version, sizeof(_state.sys.ota_new_version), new_version);
    // The upload runs inside the web server: loop() does not run until it ends
    if (changed) tick(millis());
}

void DisplayService::loop(uint32_t now_ms) {
    if (!running()) return;
    if (!_sampled || now_ms - _last_sample_ms >= SAMPLE_PERIOD_MS) {
        _sampled = true;
        _last_sample_ms = now_ms;
        sample(now_ms);
    }
    if (now_ms - _last_tick_ms >= TICK_PERIOD_MS) tick(now_ms);
}

void DisplayService::sample(uint32_t now_ms) {
    sampleUps(now_ms);
    sampleNetwork();
    sampleSystem();
    updateBoot(now_ms);
}

void DisplayService::sampleUps(uint32_t now_ms) {
    DisplayUps& u = _state.ups;
    if (!_sources.ups) return;
    IUSBHostUPS& ups = *_sources.ups;
    u.connected = ups.isConnected();
    u.stale = ups.isDataStale();
    {
        // The data lock lasts until the end of the block
        auto data = ups.getUPSData();
        fillDisplayUps(u, lookupUpsVar, const_cast<UPSData*>(&data.get()));
    }
    copyString(u.status, sizeof(u.status), ups.getUPSStatusString());
    u.usb_vid = ups.getVID();
    u.usb_pid = ups.getPID();
    // Since the link was lost, or since boot when it was never up
    const bool ok = u.connected && !u.stale;
    if (_ups_ok && !ok) _ups_lost_ms = now_ms;
    _ups_ok = ok;
    u.stale_since_s = ok ? 0 : (now_ms - _ups_lost_ms) / 1000;
    u.retry = _usb_retry.update(ok, ups.recoveryActions());
}

void DisplayService::sampleNetwork() {
    DisplayNet& n = _state.net;
    if (!_sources.network) return;
    NetLinkInfo info;
    _sources.network->linkInfo(info);
    n.ap_mode = info.state == NetLinkState::ACCESS_POINT;
    n.sta_up = info.state == NetLinkState::CONNECTED;
    copyString(n.ip, sizeof(n.ip), info.ip);
    copyString(n.gateway, sizeof(n.gateway), info.gateway);
    snprintf(n.mac, sizeof(n.mac), "%02X:%02X:%02X:%02X:%02X:%02X", info.mac[0], info.mac[1], info.mac[2],
             info.mac[3], info.mac[4], info.mac[5]);
    n.rssi_dbm = info.has_rssi ? (int16_t)info.rssi : DISPLAY_UNKNOWN;
    const bool wifi = strcmp(info.type, "wifi") == 0;
    n.channel = wifi && n.sta_up ? (uint8_t)WiFi.channel() : 0;
    n.sta_retry = info.retries;
    if (n.ap_mode) {
        copyString(n.ap_ssid, sizeof(n.ap_ssid), info.ssid);
        copyString(n.ap_ip, sizeof(n.ap_ip), info.ip);
        n.ap_stations = (uint8_t)_sources.network->apStationCount();
        n.ssid[0] = '\0';
    } else {
        copyString(n.ssid, sizeof(n.ssid), info.ssid);
    }
}

void DisplayService::sampleSystem() {
    DisplaySystem& s = _state.sys;
    s.uptime_s = (uint32_t)(esp_timer_get_time() / 1000000);
    s.free_heap_kb = ESP.getFreeHeap() / 1024;
    const ChipTemperatureReading* t = _sources.chip_temperature;
    s.chip_temp_c = (t && t->valid) ? (int16_t)lroundf(t->celsius) : DISPLAY_UNKNOWN;
    sampleNut(s);
    s.clock_min = localMinutes();
}

void DisplayService::sampleNut(DisplaySystem& s) const {
    s.nut_clients = 0;
    s.nut_requests = 0;
    s.nut_port = 0;
    s.nut_log_count = 0;
    if (!_sources.nut) return;
    s.nut_clients = _sources.nut->activeClientCount();
    s.nut_requests = _sources.nut->requestCount();
    s.nut_port = _sources.nut->port();
    const NutTrafficLog& traffic = _sources.nut->traffic();
    s.nut_log_seq = traffic.sequence();
    NutTrafficLog::Exchange e;
    while (s.nut_log_count < DISPLAY_NUT_LOG && traffic.exchange(s.nut_log_count, e)) {
        DisplayNutExchange& out = s.nut_log[s.nut_log_count++];
        out.peer = e.peer;
        copyDisplayText(out.request, sizeof(out.request), e.request);
        copyDisplayText(out.reply, sizeof(out.reply), e.reply);
    }
    // The NUT server clock is millis() on the board
    const uint32_t now = millis();
    uint8_t listed = 0;
    for (int slot = 0; slot < NUT_MAX_CLIENTS && listed < DISPLAY_NUT_SESSIONS; slot++) {
        String peer;
        uint32_t since = 0;
        if (!_sources.nut->sessionInfo(slot, peer, since)) continue;
        DisplayNutSession& out = s.nut_sessions[listed++];
        copyString(out.peer, sizeof(out.peer), peer);
        out.age_s = (now - since) / 1000;
    }
}

int16_t DisplayService::localMinutes() const {
    int64_t epoch_ms = 0;
    if (!_sources.clock || !_sources.clock->epochMsAt(millis(), epoch_ms)) return DISPLAY_UNKNOWN;
    struct tm local = {};
    NtpClock::localTm(epoch_ms, local);
    return (int16_t)(local.tm_hour * 60 + local.tm_min);
}

void DisplayService::updateBoot(uint32_t now_ms) {
    DisplaySystem& s = _state.sys;
    if (!s.booting) return;
    const bool linked = _state.net.sta_up || _state.net.ap_mode;
    s.boot_wifi = linked ? BootStep::DONE : BootStep::IN_PROGRESS;
    const bool done = s.boot_usb == BootStep::DONE && s.boot_wifi == BootStep::DONE && s.boot_nut == BootStep::DONE;
    if (done && !_boot_ready) {
        _boot_ready = true;
        _boot_ready_ms = now_ms;
    }
    // The console shows "ready" for a moment. Without Wi-Fi or a NUT configuration the main
    // screens tell the rest
    const bool held = _boot_ready && now_ms - _boot_ready_ms >= BOOT_HOLD_MS;
    if (held || now_ms - _begin_ms >= BOOT_TIMEOUT_MS) s.booting = false;
}

bool DisplayService::readButton(uint32_t now_ms) {
    if (!_settings.button || !_board || _board->display.button < 0) return false;
    if (!_button.running()) return digitalRead(_board->display.button) == LOW;
    ButtonSampler::Edge edge;
    while (_button.next(now_ms, edge)) _controller.buttonEdge(edge.pressed, edge.at_ms);
    return _button.pressed();
}

void DisplayService::tick(uint32_t now_ms) {
    if (!running()) return;
    _last_tick_ms = now_ms;
    _controller.update(_state, readButton(now_ms), now_ms);
    const bool lit = _controller.panelOn();
    if (_controller.dimmed() != _dimmed) {
        _dimmed = _controller.dimmed();
        applyBrightness();
    }
    // Frame first, then the panel on: never show the RAM left from before
    if (lit && (_controller.frameDirty() || _needs_frame)) {
        if (_panel.writeFrame(_controller.frame().data())) {
            _controller.clearDirty();
            _needs_frame = false;
        }
    }
    if (lit != _panel_lit && !_needs_frame) {
        _panel.setOn(lit);
        _panel_lit = lit;
    }
}
