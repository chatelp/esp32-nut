#include "DisplayController.h"

#include <stdio.h>
#include <string.h>

namespace {

// Pixel shift positions: (0,0) > (1,0) > (1,1) > (0,1)
const uint8_t SHIFT_DX[4] = {0, 1, 1, 0};
const uint8_t SHIFT_DY[4] = {0, 0, 1, 1};

const DisplayPage PAGES[] = {DisplayPage::MAIN, DisplayPage::NETWORK, DisplayPage::NUT,  DisplayPage::SYSTEM,
                             DisplayPage::VU,   DisplayPage::FLOW,    DisplayPage::TERMINAL, DisplayPage::LIFE};
const uint8_t PAGE_COUNT = sizeof(PAGES) / sizeof(PAGES[0]);

// True once `period` has passed since the last sample, or before the first one
bool due(bool sampled, uint32_t at_ms, uint32_t now_ms, uint32_t period) {
    return !sampled || now_ms - at_ms >= period;
}

}  // namespace

void DisplayController::configure(const DisplayOptions& options) {
    const bool was_scheduled = options_.night_schedule;
    options_ = options;
    // New settings: the schedule applies again from the current time
    scheduled_night_ = -1;
    // Without the button or the schedule nothing could end the night mode
    if (!options_.button && !options_.night_schedule) night_ = false;
    if (was_scheduled && !options_.night_schedule) night_ = false;
    button_.setDoublePress(adminQrEnabled());
}

void DisplayController::setAdminLink(AdminLinkPort* link) {
    link_ = link;
    button_.setDoublePress(adminQrEnabled());
}

void DisplayController::buttonEdge(bool pressed, uint32_t at_ms) {
    button_.edge(pressed, at_ms);
}

void DisplayController::update(const DisplayState& s, bool button_pressed, uint32_t now_ms) {
    if (!started_) {
        started_ = true;
        start_ms_ = now_ms;
        activity_ms_ = now_ms;
        dirty_ = true;
    }
    const ButtonEvent event = button_.update(button_pressed, now_ms);
    trackScreen(s, ScreenSelector::select(s));
    if (s.sys.booting) boot_.update(s, now_ms);
    trackBattery(s, now_ms);
    sampleHistory(s, now_ms);
    sampleNetwork(s, now_ms);
    sampleTemperature(s, now_ms);
    samplePeak(s, now_ms);
    trackNutLog(s, now_ms);
    followSchedule(s);
    if (options_.button) handleButton(event, s, now_ms);
    followAdmin(now_ms);
    followPageReturn(now_ms);
    runLife(s, now_ms);

    const bool alert = ScreenSelector::isAlert(screen_);
    const bool dark_night = night_ && !options_.night_dim;
    // The admin QR code shows at the day brightness, also during the night mode
    const bool admin = admin_ != AdminView::NONE;
    const bool on = alert || admin || !(dark_night || idleExpired(now_ms));
    if (on && !panel_on_) dirty_ = true;
    panel_on_ = on;
    // An alert shows at the normal brightness
    dimmed_ = on && !alert && !admin && night_ && options_.night_dim;
    renderFrame(s, now_ms);
}

void DisplayController::trackScreen(const DisplayState& s, Screen screen) {
    if (screen == screen_ && strcmp(status_, s.ups.status) == 0) return;
    // A new screen or ups.status shows at once and leaves the button pages
    screen_ = screen;
    snprintf(status_, sizeof(status_), "%s", s.ups.status);
    page_ = DisplayPage::MAIN;
    carousel_ = false;
    life_.clear();  // seeded again when the Game of Life shows next
}

void DisplayController::trackBattery(const DisplayState& s, uint32_t now_ms) {
    const bool on_battery = ScreenSelector::hasStatusToken(s.ups.status, "OB");
    const bool outage_start = on_battery && !on_battery_;
    on_battery_ = on_battery;
    if (outage_start) on_battery_since_ms_ = now_ms;
    // The countdown restarts from each new battery.runtime the UPS reports
    if (outage_start || s.ups.runtime_s != runtime_s_) {
        runtime_s_ = s.ups.runtime_s;
        runtime_at_ms_ = now_ms;
    }
}

void DisplayController::sampleHistory(const DisplayState& s, uint32_t now_ms) {
    if (!s.ups.connected || s.ups.stale) return;
    if (history_sampled_ && now_ms - history_at_ms_ < HISTORY_PERIOD_MS) return;
    history_.add(s.ups.realpower_w, s.ups.load_pct);
    history_sampled_ = true;
    history_at_ms_ = now_ms;
}

void DisplayController::sampleNetwork(const DisplayState& s, uint32_t now_ms) {
    if (!due(network_sampled_, network_at_ms_, now_ms, FAST_PERIOD_MS)) return;
    network_sampled_ = true;
    network_at_ms_ = now_ms;
    if (s.net.sta_up && s.net.rssi_dbm != DISPLAY_UNKNOWN) rssi_.add(s.net.rssi_dbm);
    // Requests of the last minute; before the first minute the count is scaled up to one
    const uint8_t keep = sizeof(request_totals_) / sizeof(request_totals_[0]);
    if (request_count_ == keep) {
        for (uint8_t i = 1; i < keep; i++) request_totals_[i - 1] = request_totals_[i];
        request_count_--;
    }
    request_totals_[request_count_++] = s.sys.nut_requests;
    if (request_count_ < 2) return;
    const uint32_t oldest = request_totals_[0];
    const uint32_t delta = s.sys.nut_requests >= oldest ? s.sys.nut_requests - oldest : 0;
    const uint32_t rate = delta * (keep - 1) / (request_count_ - 1);
    nut_rate_.add(static_cast<int16_t>(rate > INT16_MAX ? INT16_MAX : rate));
}

void DisplayController::sampleTemperature(const DisplayState& s, uint32_t now_ms) {
    if (!due(temp_sampled_, temp_at_ms_, now_ms, TEMP_PERIOD_MS)) return;
    temp_sampled_ = true;
    temp_at_ms_ = now_ms;
    if (s.sys.chip_temp_c != DISPLAY_UNKNOWN) temp_.add(s.sys.chip_temp_c);
}

void DisplayController::samplePeak(const DisplayState& s, uint32_t now_ms) {
    if (!due(peak_sampled_, peak_at_ms_, now_ms, PEAK_PERIOD_MS)) return;
    peak_sampled_ = true;
    peak_at_ms_ = now_ms;
    if (s.ups.connected && !s.ups.stale && s.ups.realpower_w >= 0) peak_.add(s.ups.realpower_w);
}

void DisplayController::trackNutLog(const DisplayState& s, uint32_t now_ms) {
    if (s.sys.nut_log_seq == nut_log_seq_) return;
    nut_log_seq_ = s.sys.nut_log_seq;
    terminal_at_ms_ = now_ms;
}

// The grid runs only while it shows; the load adds round(load / 6) gliders a generation
void DisplayController::runLife(const DisplayState& s, uint32_t now_ms) {
    if (page_ != DisplayPage::LIFE || !ScreenSelector::hasPages(screen_)) return;
    if (life_.generation() == 0 && life_.population() == 0) {
        life_.seed(now_ms ^ 0x9E3779B9u);
        life_at_ms_ = now_ms;
        return;
    }
    if (now_ms - life_at_ms_ < LIFE_PERIOD_MS) return;
    life_at_ms_ = now_ms;
    const int16_t load = s.ups.load_pct > 0 ? s.ups.load_pct : 0;
    life_.advance(static_cast<uint8_t>((load + 3) / 6));
}

void DisplayController::followPageReturn(uint32_t now_ms) {
    const uint32_t since = now_ms - page_press_ms_;
    switch (options_.page_return) {
        case PageReturn::AFTER_30_S:
            if (page_ != DisplayPage::MAIN && since >= PAGE_TIMEOUT_MS) page_ = DisplayPage::MAIN;
            break;
        case PageReturn::AFTER_5_MIN:
            if (page_ != DisplayPage::MAIN && since >= PAGE_TIMEOUT_LONG_MS) page_ = DisplayPage::MAIN;
            break;
        case PageReturn::STAY: break;
        case PageReturn::CAROUSEL:
            if (carousel_ && since >= CAROUSEL_MS) {
                page_ = nextPage(page_);
                page_press_ms_ = now_ms;
            }
            break;
    }
}

bool DisplayController::pageEnabled(DisplayPage page) const {
    switch (page) {
        case DisplayPage::NETWORK: return options_.page_network;
        case DisplayPage::NUT: return options_.page_nut;
        case DisplayPage::SYSTEM: return options_.page_system;
        case DisplayPage::VU: return options_.page_vu;
        case DisplayPage::FLOW: return options_.page_flow;
        case DisplayPage::TERMINAL: return options_.page_terminal;
        case DisplayPage::LIFE: return options_.page_life;
        default: return true;
    }
}

DisplayPage DisplayController::nextPage(DisplayPage page) const {
    uint8_t i = 0;
    while (i < PAGE_COUNT && PAGES[i] != page) i++;
    for (uint8_t step = 1; step <= PAGE_COUNT; step++) {
        const DisplayPage next = PAGES[(i + step) % PAGE_COUNT];
        if (pageEnabled(next)) return next;
    }
    return DisplayPage::MAIN;
}

// Position of the page among the main screen and the enabled pages, from 1
uint8_t DisplayController::pageNumber(DisplayPage page) const {
    uint8_t n = 0;
    for (uint8_t i = 0; i < PAGE_COUNT; i++) {
        if (pageEnabled(PAGES[i])) n++;
        if (PAGES[i] == page) return n;
    }
    return n;
}

uint8_t DisplayController::pageCount() const {
    uint8_t n = 0;
    for (uint8_t i = 0; i < PAGE_COUNT; i++)
        if (pageEnabled(PAGES[i])) n++;
    return n;
}

void DisplayController::followSchedule(const DisplayState& s) {
    if (!options_.night_schedule || s.sys.clock_min < 0) return;
    const int8_t night = isNightTime(options_.night_start_min, options_.night_end_min,
                                     static_cast<uint16_t>(s.sys.clock_min)) ? 1 : 0;
    if (night == scheduled_night_) return;
    // The first reading only starts a night: during the day it keeps a manual night
    if (scheduled_night_ >= 0 || night) night_ = night != 0;
    scheduled_night_ = night;
}

void DisplayController::handleButton(ButtonEvent event, const DisplayState& s, uint32_t now_ms) {
    if (event == ButtonEvent::NONE) return;
    if (event == ButtonEvent::DOUBLE) {
        showAdminQr(s, now_ms);
        return;
    }
    if (event == ButtonEvent::SHORT && admin_ != AdminView::NONE) {
        // A short press leaves the admin screen; the token stays valid until it expires
        admin_ = AdminView::NONE;
        activity_ms_ = now_ms;
        return;
    }
    if (event == ButtonEvent::LONG) {
        // Night mode toggles from what the panel would show without an alert
        night_ = !(night_ || idleExpired(now_ms));
        activity_ms_ = now_ms;
        return;
    }
    const bool was_on = panel_on_;
    activity_ms_ = now_ms;
    if (!was_on) {
        // A short press on a dark panel only turns it on
        night_ = false;
        return;
    }
    if (ScreenSelector::hasPages(screen_)) {
        page_ = nextPage(page_);
        page_press_ms_ = now_ms;
        carousel_ = options_.page_return == PageReturn::CAROUSEL;
    }
}

bool DisplayController::adminQrEnabled() const {
    return options_.button && options_.admin_qr && link_ != nullptr;
}

void DisplayController::showAdminQr(const DisplayState& s, uint32_t now_ms) {
    if (!adminQrEnabled() || ScreenSelector::isAlert(screen_)) return;
    if (!s.net.sta_up || s.net.ip[0] == '\0') return;  // no address for the link
    char token[24];
    if (!link_->open(token, sizeof(token), now_ms)) return;
    char url[QrCode::CAPACITY + 1];
    snprintf(url, sizeof(url), "HTTP://%s/Q/%s", s.net.ip, token);
    if (!qr_.encode(url)) {
        link_->cancel();
        return;
    }
    admin_ = AdminView::QR;
    admin_at_ms_ = now_ms;
    activity_ms_ = now_ms;
}

void DisplayController::followAdmin(uint32_t now_ms) {
    if (admin_ == AdminView::NONE) return;
    if (ScreenSelector::isAlert(screen_)) {
        // An alert replaces the QR code at once and cancels its token
        if (admin_ == AdminView::QR) link_->cancel();
        admin_ = AdminView::NONE;
        return;
    }
    if (admin_ == AdminView::QR) {
        if (link_->takeRedeemed(admin_client_, sizeof(admin_client_))) {
            admin_ = AdminView::OPENED;
            admin_at_ms_ = now_ms;
        } else if (now_ms - admin_at_ms_ >= QR_SHOW_MS) {
            admin_ = AdminView::NONE;
        }
    } else if (now_ms - admin_at_ms_ >= OPENED_SHOW_MS) {
        admin_ = AdminView::NONE;
    }
}

bool DisplayController::idleExpired(uint32_t now_ms) const {
    return options_.auto_off_min != 0 && now_ms - activity_ms_ >= options_.auto_off_min * 60000UL;
}

ScreenContext DisplayController::context(uint32_t now_ms) const {
    ScreenContext c = {};
    c.now_ms = now_ms;
    if (runtime_s_ < 0) {
        c.countdown_s = DISPLAY_UNKNOWN;
    } else {
        const int32_t left = runtime_s_ - static_cast<int32_t>((now_ms - runtime_at_ms_) / 1000);
        c.countdown_s = left > 0 ? left : 0;
    }
    c.on_battery_s = on_battery_ ? (now_ms - on_battery_since_ms_) / 1000 : 0;
    c.history = options_.history ? &history_ : nullptr;
    c.night_clock = dimmed_;
    c.rssi = &rssi_;
    c.nut_rate = &nut_rate_;
    c.temp = &temp_;
    c.page_number = pageNumber(page_);
    c.page_count = pageCount();
    c.page_badge = page_ != DisplayPage::MAIN && now_ms - page_press_ms_ < PAGE_BADGE_MS;
    c.boot = &boot_;
    int16_t peak = DISPLAY_UNKNOWN;
    c.peak_w = peak_.highest(peak) ? peak : DISPLAY_UNKNOWN;
    c.terminal_at_ms = terminal_at_ms_;
    c.life = &life_;
    return c;
}

void DisplayController::renderFrame(const DisplayState& s, uint32_t now_ms) {
    if (admin_ == AdminView::QR) {
        // 0:59 down to 0:00 over the 60 s
        const uint32_t left_ms = QR_SHOW_MS - (now_ms - admin_at_ms_);
        ScreenRenderer::drawAdminQr(canvas_, qr_, static_cast<uint8_t>((left_ms - 1) / 1000));
    } else if (admin_ == AdminView::OPENED) {
        ScreenRenderer::drawAdminOpened(canvas_, admin_client_);
    } else {
        ScreenRenderer::render(canvas_, screen_, page_, s, context(now_ms));
    }
    uint8_t position = 0;
    if (options_.pixel_shift) position = static_cast<uint8_t>(((now_ms - start_ms_) / SHIFT_PERIOD_MS) % 4);
    if (frame_.assignShifted(canvas_, SHIFT_DX[position], SHIFT_DY[position])) dirty_ = true;
}
