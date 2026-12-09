#include "core/display_settings_store.h"
#include <Preferences.h>
#include "core/nvs_namespace.h"
#include "core/app_logger.h"

static const char* kNamespace = "display";
static const char* kKeyOn = "on";
static const char* kKeySda = "sda";
static const char* kKeyScl = "scl";
static const char* kKeyAddress = "addr";
static const char* kKeyLevel = "level";
static const char* kKeyRotate = "rot180";
static const char* kKeyPixelShift = "pxshift";
static const char* kKeyAutoOff = "autooff";
static const char* kKeyHistory = "history";
static const char* kKeyButton = "button";
static const char* kKeyNightDim = "nightdim";
static const char* kKeyNightSchedule = "nightsched";
static const char* kKeyNightStart = "nightstart";
static const char* kKeyNightEnd = "nightend";
static const char* kKeyPageReturn = "pagereturn";
static const char* kKeyPageNetwork = "pagenet";
static const char* kKeyPageNut = "pagenut";
static const char* kKeyPageSystem = "pagesys";
static const char* kKeyPageVu = "pagevu";
static const char* kKeyPageFlow = "pageflow";
static const char* kKeyPageTerminal = "pageterm";
static const char* kKeyPageLife = "pagelife";
static const char* kKeyAdminQr = "adminqr";

DisplaySettings DisplaySettingsStore::load(const BoardConfig& board) {
    DisplaySettings s = displayDefaultsFor(board);
    Preferences prefs;
    // Read-only: begin() fails while the namespace does not exist, i.e. nothing saved yet
    if (!NvsNamespace::beginRead(prefs, kNamespace)) return s;
    s.enabled = prefs.getBool(kKeyOn, s.enabled);
    s.sda = prefs.getChar(kKeySda, s.sda);
    s.scl = prefs.getChar(kKeyScl, s.scl);
    s.address = prefs.getUChar(kKeyAddress, s.address);
    s.brightness = prefs.getUChar(kKeyLevel, s.brightness);
    s.rotate_180 = prefs.getBool(kKeyRotate, s.rotate_180);
    s.pixel_shift = prefs.getBool(kKeyPixelShift, s.pixel_shift);
    s.auto_off_min = prefs.getUChar(kKeyAutoOff, s.auto_off_min);
    s.history = prefs.getBool(kKeyHistory, s.history);
    s.button = prefs.getBool(kKeyButton, s.button);
    s.night_dim = prefs.getBool(kKeyNightDim, s.night_dim);
    s.night_schedule = prefs.getBool(kKeyNightSchedule, s.night_schedule);
    s.night_start_min = prefs.getUShort(kKeyNightStart, s.night_start_min);
    s.night_end_min = prefs.getUShort(kKeyNightEnd, s.night_end_min);
    s.page_return = prefs.getUChar(kKeyPageReturn, s.page_return);
    s.page_network = prefs.getBool(kKeyPageNetwork, s.page_network);
    s.page_nut = prefs.getBool(kKeyPageNut, s.page_nut);
    s.page_system = prefs.getBool(kKeyPageSystem, s.page_system);
    s.page_vu = prefs.getBool(kKeyPageVu, s.page_vu);
    s.page_flow = prefs.getBool(kKeyPageFlow, s.page_flow);
    s.page_terminal = prefs.getBool(kKeyPageTerminal, s.page_terminal);
    s.page_life = prefs.getBool(kKeyPageLife, s.page_life);
    s.admin_qr = prefs.getBool(kKeyAdminQr, s.admin_qr);
    prefs.end();
    const DisplaySettings clean = sanitizeDisplay(board, s);
    if (s.enabled && !clean.enabled) {
        DisplayCheck check;
        checkDisplaySettings(board, s, check);
        AppLogger::log("WARN", "[DISPLAY] Saved display pins not valid: display disabled (%s)", check.message);
    }
    return clean;
}

bool DisplaySettingsStore::save(const DisplaySettings& settings) {
    Preferences prefs;
    if (!prefs.begin(kNamespace, false)) return false;
    bool ok = prefs.putBool(kKeyOn, settings.enabled) > 0 &&
              prefs.putChar(kKeySda, settings.sda) > 0 &&
              prefs.putChar(kKeyScl, settings.scl) > 0 &&
              prefs.putUChar(kKeyAddress, settings.address) > 0 &&
              prefs.putUChar(kKeyLevel, settings.brightness) > 0 &&
              prefs.putBool(kKeyRotate, settings.rotate_180) > 0 &&
              prefs.putBool(kKeyPixelShift, settings.pixel_shift) > 0 &&
              prefs.putUChar(kKeyAutoOff, settings.auto_off_min) > 0 &&
              prefs.putBool(kKeyHistory, settings.history) > 0 &&
              prefs.putBool(kKeyButton, settings.button) > 0 &&
              prefs.putBool(kKeyNightDim, settings.night_dim) > 0 &&
              prefs.putBool(kKeyNightSchedule, settings.night_schedule) > 0 &&
              prefs.putUShort(kKeyNightStart, settings.night_start_min) > 0 &&
              prefs.putUShort(kKeyNightEnd, settings.night_end_min) > 0 &&
              prefs.putUChar(kKeyPageReturn, settings.page_return) > 0 &&
              prefs.putBool(kKeyPageNetwork, settings.page_network) > 0 &&
              prefs.putBool(kKeyPageNut, settings.page_nut) > 0 &&
              prefs.putBool(kKeyPageSystem, settings.page_system) > 0 &&
              prefs.putBool(kKeyPageVu, settings.page_vu) > 0 &&
              prefs.putBool(kKeyPageFlow, settings.page_flow) > 0 &&
              prefs.putBool(kKeyPageTerminal, settings.page_terminal) > 0 &&
              prefs.putBool(kKeyPageLife, settings.page_life) > 0 &&
              prefs.putBool(kKeyAdminQr, settings.admin_qr) > 0;
    prefs.end();
    return ok;
}
