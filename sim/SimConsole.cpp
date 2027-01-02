#include "SimConsole.h"

#include "SdlDriver.h"
#include <Arduino.h>
#include <ArduinoJson.h>
#include <Preferences.h>
#include <SDL.h>
#include <WiFi.h>
#include <cstdio>
#include <deque>
#include <display/core/Controller.h>
#include <display/main.h>
#include <display/plugins/ClientAuthPlugin.h>
#include <display/ui/default/DefaultUI.h>
#include <display/ui/default/RadialShotView.h>
#include <display/ui/default/ModeSwipe.h>
#include <lvgl.h>
#include <poll.h>
#include <sstream>
#include <string>
#include <unistd.h>

namespace {

constexpr unsigned long TAP_HOLD_MS = 120;   // long enough for LVGL to see the press, short of a long press
constexpr unsigned long TAP_SETTLE_MS = 400; // time for the click to be handled and drawn before the next command

bool enabled = false;
std::string pending; // bytes read, not yet a whole line
std::deque<std::string> commands;
unsigned long busyUntil = 0; // commands wait while a tap or a `wait` is in progress
unsigned long releaseAt = 0; // when to lift the simulated finger; 0 when it is up
int tapX = 0;
int tapY = 0;
// A swipe in progress: the finger moves from (tapX, tapY) to (swipeToX, swipeToY) in swipeSteps moves, and may rest
// for swipePauseMs halfway (and where it landed, before the first move).
constexpr unsigned long SWIPE_MS = 200; // unless the command says
constexpr unsigned long SWIPE_STEP_MS = 20;
int swipeFromX = 0, swipeFromY = 0, swipeToX = 0, swipeToY = 0;
int swipeSteps = 0;
int swipeStep = 0; // the next move; 0 when no swipe is in progress
unsigned long swipePauseMs = 0;
unsigned long swipeHoldMs = 0; // how long the finger stays where the stroke ends before it lifts
unsigned long swipeNextAt = 0;

void reply(const std::string &text) {
    printf("sim> %s\n", text.c_str());
    fflush(stdout);
}

void pushMouse(Uint32 type, int x, int y) {
    SDL_Event event{};
    event.type = type;
    event.button.button = SDL_BUTTON_LEFT;
    event.button.x = x;
    event.button.y = y;
    SDL_PushEvent(&event);
}

// The mode, the screen, and the modes the menu and the swipe offer (openspec/specs/mode-swipe).
std::string modesState() {
    const mode_menu::Modes modes = controller.getUI()->offeredModes();
    std::string offered;
    for (int i = 0; i < modes.count; i++)
        offered += (i ? "," : "") + std::to_string(modes.mode[i]);
    return "{\"mode\":" + std::to_string(controller.getMode()) +
           ",\"screen\":" + std::to_string(static_cast<int>(controller.getUI()->getCurrentScreen())) +
           ",\"active\":" + (controller.isActive() ? "true" : "false") + ",\"offered\":[" + offered + "]}";
}

// The generated side buttons and page icons of one mode page (the homeControls widgets of scripts/eez/fork_edits.py).
struct HomePage {
    int mode;
    lv_obj_t *const *root;
    lv_obj_t *const *buttons[4]; // profile, adjust, standby, flush; null where the page has none
    lv_obj_t *const *icons[mode_menu::MAX_MODES]; // grind, water, brew, steam: the pages in order
};

const HomePage HOME_PAGES[] = {
    {MODE_BREW, &objects.brew_home_controls,
     {&objects.brew_profile_button, &objects.brew_adjust_button, &objects.brew_standby_button, &objects.brew_flush_button},
     {&objects.brew_page_icon_grind, &objects.brew_page_icon_water, &objects.brew_page_icon_brew, &objects.brew_page_icon_steam}},
    {MODE_STEAM, &objects.steam_home_controls, {nullptr, nullptr, &objects.steam_standby_button, nullptr},
     {&objects.steam_page_icon_grind, &objects.steam_page_icon_water, &objects.steam_page_icon_brew,
      &objects.steam_page_icon_steam}},
    {MODE_WATER, &objects.water_home_controls, {nullptr, nullptr, &objects.water_standby_button, nullptr},
     {&objects.water_page_icon_grind, &objects.water_page_icon_water, &objects.water_page_icon_brew,
      &objects.water_page_icon_steam}},
    {MODE_GRIND, &objects.grind_home_controls, {nullptr, nullptr, &objects.grind_standby_button, nullptr},
     {&objects.grind_page_icon_grind, &objects.grind_page_icon_water, &objects.grind_page_icon_brew,
      &objects.grind_page_icon_steam}},
};
const int ICON_MODES[mode_menu::MAX_MODES] = {MODE_GRIND, MODE_WATER, MODE_BREW, MODE_STEAM};

// Whether `object` and everything it is in are shown.
bool visible(const lv_obj_t *object) {
    for (; object != nullptr; object = lv_obj_get_parent(object)) {
        if (lv_obj_has_flag(object, LV_OBJ_FLAG_HIDDEN))
            return false;
    }
    return true;
}

// Whether `object`, or anything shown inside it, is a label or an image that lies under `area`. `skip` and what is
// in it are passed over.
bool drawsUnder(const lv_obj_t *object, const lv_area_t &area, const lv_obj_t *skip) {
    if (object == skip || lv_obj_has_flag(object, LV_OBJ_FLAG_HIDDEN))
        return false;
    lv_area_t coords;
    lv_obj_get_coords(object, &coords);
    const bool draws = lv_obj_check_type(object, &lv_label_class) || lv_obj_check_type(object, &lv_img_class) ||
                       lv_obj_check_type(object, &lv_imgbtn_class);
    lv_area_t common;
    if (draws && _lv_area_intersect(&common, &coords, &area))
        return true;
    for (uint32_t i = 0; i < lv_obj_get_child_cnt(object); i++) {
        if (drawsUnder(lv_obj_get_child(object, i), area, skip))
            return true;
    }
    return false;
}

// The side buttons and page icons (openspec/specs/home-controls) as they are on the glass: which buttons are shown,
// live and amber and where the middle of each is; the page icons in order, where each is, which is the shown page's
// and whether they are dimmed; whether the row of icons lies over no label or image of the page; and whether the
// brew page's two icons beside the profile's name are hidden.
std::string homeState() {
    static const char *const NAMES[] = {"profile", "adjust", "standby", "flush"};
    const auto flag = [](bool value) { return value ? "true" : "false"; };
    const HomePage *page = nullptr;
    for (const HomePage &candidate : HOME_PAGES) {
        if (*candidate.root != nullptr && lv_obj_get_screen(*candidate.root) == lv_scr_act())
            page = &candidate;
    }
    lv_obj_update_layout(lv_scr_act());
    const bool built = page != nullptr && visible(*page->root);
    std::string out = std::string("{\"built\":") + flag(built);
    for (int i = 0; i < 4; i++) {
        const lv_obj_t *button = page != nullptr && page->buttons[i] != nullptr ? *page->buttons[i] : nullptr;
        const bool shown = built && button != nullptr && visible(button);
        lv_area_t at{};
        if (button != nullptr)
            lv_obj_get_coords(button, &at);
        out += std::string(",\"") + NAMES[i] + "\":{\"shown\":" + flag(shown) +
               ",\"live\":" + flag(shown && !lv_obj_has_state(button, LV_STATE_DISABLED)) +
               ",\"amber\":" + flag(shown && lv_obj_has_state(button, LV_STATE_CHECKED)) +
               ",\"x\":" + std::to_string((at.x1 + at.x2 + 1) / 2) + ",\"y\":" + std::to_string((at.y1 + at.y2 + 1) / 2) + "}";
    }
    std::string pages, places;
    int count = 0, shownPage = -1;
    bool dim = false, first = true;
    lv_area_t row{};
    for (int i = 0; built && i < mode_menu::MAX_MODES; i++) {
        const lv_obj_t *icon = *page->icons[i];
        if (icon == nullptr || !visible(icon))
            continue;
        lv_area_t at;
        lv_obj_get_coords(icon, &at);
        if (first)
            row = at;
        else
            _lv_area_join(&row, &row, &at);
        first = false;
        if (ICON_MODES[i] == page->mode)
            shownPage = count;
        dim = dim || lv_obj_has_state(icon, LV_STATE_CHECKED);
        pages += (count ? "," : "") + std::to_string(ICON_MODES[i]);
        places += std::string(count ? "," : "") + "[" + std::to_string((at.x1 + at.x2 + 1) / 2) + "," +
                  std::to_string((at.y1 + at.y2 + 1) / 2) + "]";
        count++;
    }
    const bool clear = built && (count == 0 || !drawsUnder(lv_scr_act(), row, *page->root));
    const bool iconsHidden = objects.profile_select_button != nullptr && objects.settings_button != nullptr &&
                             lv_obj_has_flag(objects.profile_select_button, LV_OBJ_FLAG_HIDDEN) &&
                             lv_obj_has_flag(objects.settings_button, LV_OBJ_FLAG_HIDDEN);
    out += ",\"pageIcons\":[" + pages + "],\"pageIconAt\":[" + places + "],\"shownPage\":" + std::to_string(shownPage) +
           ",\"dim\":" + flag(dim) + ",\"pageIconsClear\":" + flag(clear) + ",\"iconsHidden\":" + flag(iconsHidden) + "}";
    return out;
}

std::string pairingState() {
    const PairingState state = ClientAuth.pairingState();
    JsonDocument doc;
    doc["required"] = state.required;
    doc["unsigned"] = state.unsignedRequests;
    doc["canPair"] = state.canPair;
    JsonArray clients = doc["clients"].to<JsonArray>();
    for (const auto &client : state.clients) {
        JsonObject item = clients.add<JsonObject>();
        item["cid"] = client.cid;
        item["name"] = client.name.c_str();
    }
    doc["pairing"] = state.pairing;
    if (state.pairing) {
        doc["cid"] = state.pairingCid;
        doc["typed"] = pairing_code::typed(state.pairingCid, state.code).c_str();
        doc["secondsLeft"] = state.secondsLeft;
    }
    String out;
    serializeJson(doc, out);
    return out.c_str();
}

// What the display shows: the screen, how many tap handlers the info screen's QR code has (-1 when that screen does
// not exist), and whether anything sits on LVGL's top layer (the pairing panel).
// The warning row on the screen shown: the steam valve reminder's icon and, of upstream's, the steam switch's.
// `"valveIcon":-1` when the screen has no row; else 1 or 0 for shown, with the colour it is in, whether the steam
// switch's icon shows and in its error state, and the theme's text, warning and error colours. The generator numbers
// the row's two placements (obj0 on the brew page, obj1 on the menu) because upstream gave them no name.
std::string warningIconsState() {
    const lv_obj_t *valve = nullptr;
    for (const lv_obj_t *icon : {objects.obj0__steam_valve, objects.obj1__steam_valve})
        if (icon != nullptr && lv_obj_get_screen(icon) == lv_scr_act())
            valve = icon;
    if (valve == nullptr)
        return ",\"valveIcon\":-1";
    const bool valveShown = !lv_obj_has_flag(valve, LV_OBJ_FLAG_HIDDEN);
    const uint32_t valveRgb = lv_color_to32(lv_obj_get_style_img_recolor(valve, LV_PART_MAIN));
    const auto hex = [](uint32_t rgb) {
        char text[8];
        snprintf(text, sizeof(text), "%06x", static_cast<unsigned>(rgb & 0xffffff));
        return std::string("\"") + text + "\"";
    };
    // As the display draws them: through its own colour depth, like the icon's.
    const auto theme = [](int slot) {
        return lv_color_to32(lv_color_hex(theme_colors[eez_flow_get_selected_theme_index()][slot]));
    };
    bool switchShown = false, switchError = false;
    for (const lv_obj_t *icon : {objects.obj0__steam_switch_on, objects.obj1__steam_switch_on}) {
        if (icon == nullptr || lv_obj_get_screen(icon) != lv_scr_act())
            continue;
        switchShown = !lv_obj_has_flag(icon, LV_OBJ_FLAG_HIDDEN);
        switchError = lv_obj_has_state(icon, LV_STATE_CHECKED);
    }
    return std::string(",\"valveIcon\":") + (valveShown ? "1" : "0") + ",\"valveIconColor\":" + hex(valveRgb) +
           ",\"switchIcon\":" + (switchShown ? "1" : "0") + ",\"switchIconError\":" + (switchError ? "1" : "0") +
           ",\"themeText\":" + hex(theme(COLOR_ID_NICE_WHITE)) + ",\"themeWarn\":" + hex(theme(COLOR_ID_WARNING)) +
           ",\"themeError\":" + hex(theme(COLOR_ID_TEMPERATURE));
}

// Whether the refill notice (the generated refillNotice widget) is showing on the screen that is up.
bool refillNoticeShown() {
    for (lv_obj_t *notice : {objects.brew_refill_notice, objects.water_refill_notice, objects.grind_refill_notice})
        if (notice != nullptr && lv_obj_get_screen(notice) == lv_scr_act() && !lv_obj_has_flag(notice, LV_OBJ_FLAG_HIDDEN))
            return true;
    return false;
}

std::string uiState() {
    int handlers = -1;
    if (objects.qrcode != nullptr)
        handlers = objects.qrcode->spec_attr == nullptr ? 0 : objects.qrcode->spec_attr->event_dsc_cnt;
    return "{\"screen\":" + std::to_string(static_cast<int>(controller.getUI()->getCurrentScreen())) +
           ",\"qrHandlers\":" + std::to_string(handlers) +
           ",\"topLayer\":" + std::to_string(lv_obj_get_child_cnt(lv_layer_top())) +
           ",\"flushPrompt\":" + (controller.getUI()->isFlushPromptVisible() ? "1" : "0") +
           ",\"brewConfirm\":" + (controller.getUI()->isBrewConfirmVisible() ? "1" : "0") +
           ",\"mode\":" + std::to_string(controller.getMode()) +
           ",\"refill\":" + (controller.isRefilling() ? "1" : "0") +
           ",\"standbyFollows\":" + (controller.isStandbyAfterRefill() ? "1" : "0") +
           ",\"refillNotice\":" + (refillNoticeShown() ? "1" : "0") +
           ",\"grind\":" + (controller.isGrindActive() ? "1" : "0") + warningIconsState() +
           ",\"scaleTares\":" + std::to_string(controller.getClientController()->hardwareScaleTares) + "}";
}

// The shot view (openspec/specs/shot-view/spec.md): whether it is on the display, which view, what it hid, its shot and
// the words and numbers it shows.
std::string shotViewState() {
    const radial_shot_view::State state = radial_shot_view::state();
    JsonDocument doc;
    doc["built"] = state.built;
    doc["shown"] = state.shown;
    doc["glance"] = state.glance;
    doc["dialsHidden"] = state.dialsHidden;
    doc["contentsHidden"] = state.contentsHidden;
    doc["running"] = state.running;
    doc["checkShown"] = state.checkShown;
    doc["cup"] = state.cup;
    doc["fillRow"] = state.fillRow;
    doc["samples"] = state.samples;
    doc["elapsedMs"] = state.elapsedMs;
    doc["spanMs"] = state.spanMs;
    doc["top"] = state.top;
    doc["controlX"] = state.controlX;
    doc["controlY"] = state.controlY;
    const radial_shot::Readout &text = state.text;
    doc["note"] = text.note;
    doc["noteTone"] = static_cast<int>(text.noteTone);
    doc["hero"] = text.hero;
    doc["heroUnit"] = text.heroUnit;
    doc["sub"] = text.sub;
    JsonArray columns = doc["columns"].to<JsonArray>();
    for (int i = 0; i < text.columns; i++) {
        JsonArray column = columns.add<JsonArray>();
        column.add(text.column[i].value);
        column.add(text.column[i].caption);
    }
    doc["temperature"] = text.temperature;
    doc["temperatureUnit"] = text.temperatureUnit;
    doc["temperatureTone"] = static_cast<int>(text.temperatureTone);
    doc["scaleTop"] = text.scaleTop;
    doc["scaleSaid"] = text.scaleSaid;
    String out;
    serializeJson(doc, out);
    return out.c_str();
}

// What a press at a point lands on, as LVGL finds it: the area that takes the press (with any extended click area),
// whether that is the screen itself, and whether the press stays with it when the finger slides off (press lock).
std::string hitState(int x, int y) {
    lv_point_t point{static_cast<lv_coord_t>(x), static_cast<lv_coord_t>(y)};
    lv_obj_t *hit = lv_indev_search_obj(lv_layer_sys(), &point);
    if (hit == nullptr)
        hit = lv_indev_search_obj(lv_layer_top(), &point);
    if (hit == nullptr)
        hit = lv_indev_search_obj(lv_scr_act(), &point);
    if (hit == nullptr)
        return "{\"hit\":false}";
    lv_area_t area;
    lv_obj_get_click_area(hit, &area);
    return std::string("{\"hit\":true,\"screen\":") + (hit == lv_scr_act() ? "true" : "false") + ",\"area\":[" +
           std::to_string(area.x1) + "," + std::to_string(area.y1) + "," + std::to_string(area.x2) + "," +
           std::to_string(area.y2) + "],\"pressLock\":" + (lv_obj_has_flag(hit, LV_OBJ_FLAG_PRESS_LOCK) ? "true" : "false") +
           "}";
}

// The last press that travelled beyond a tap, as the display's log line had it (ModeSwipe.h).
std::string touchState() {
    const DragReport &drag = lastDrag();
    if (drag.count == 0)
        return "{\"count\":0}";
    return "{\"count\":" + std::to_string(drag.count) + ",\"verdict\":\"" + drag.verdict + "\",\"made\":\"" + drag.made +
           "\",\"dx\":" + std::to_string(drag.dx) + ",\"dy\":" + std::to_string(drag.dy) + ",\"ms\":" + std::to_string(drag.ms) +
           ",\"samples\":" + std::to_string(drag.samples) + ",\"gapMs\":" + std::to_string(drag.gapMs) +
           ",\"atLift\":" + (drag.atLift ? "true" : "false") + ",\"stepDx\":" + std::to_string(drag.stepDx) +
           ",\"stepDy\":" + std::to_string(drag.stepDy) + ",\"stepMs\":" + std::to_string(drag.stepMs) +
           ",\"upMs\":" + std::to_string(drag.upMs) + ",\"sinceLiftMs\":" + std::to_string(drag.sinceLiftMs) + "}";
}

void run(const std::string &line) {
    std::istringstream words(line);
    std::string command, first, second;
    words >> command >> first >> second;
    if (command == "tap" && !second.empty()) {
        tapX = atoi(first.c_str());
        tapY = atoi(second.c_str());
        pushMouse(SDL_MOUSEBUTTONDOWN, tapX, tapY);
        releaseAt = millis() + TAP_HOLD_MS;
        busyUntil = releaseAt + TAP_SETTLE_MS;
        reply("ok");
    } else if (command == "swipe" && !second.empty()) {
        std::string third, fourth, duration, pause, rest, hold;
        words >> third >> fourth >> duration >> pause >> rest >> hold;
        tapX = swipeFromX = atoi(first.c_str());
        tapY = swipeFromY = atoi(second.c_str());
        swipeToX = fourth.empty() ? swipeFromX : atoi(third.c_str());
        swipeToY = fourth.empty() ? swipeFromY : atoi(fourth.c_str());
        const unsigned long ms = duration.empty() ? SWIPE_MS : strtoul(duration.c_str(), nullptr, 10);
        swipeSteps = ms < SWIPE_STEP_MS ? 1 : static_cast<int>(ms / SWIPE_STEP_MS);
        swipePauseMs = strtoul(pause.c_str(), nullptr, 10);
        // A stroke that stops and rests before it lifts, unless told otherwise: 0 lifts the finger on its last move, as
        // a flick does, and no read need ever see it there.
        swipeHoldMs = hold.empty() ? TAP_HOLD_MS : strtoul(hold.c_str(), nullptr, 10);
        pushMouse(SDL_MOUSEBUTTONDOWN, tapX, tapY);
        swipeStep = 1;
        // LVGL reads the press before the finger moves, which it does after resting where it landed for `rest`.
        swipeNextAt = millis() + 2 * SWIPE_STEP_MS + strtoul(rest.c_str(), nullptr, 10);
        busyUntil = swipeNextAt + swipeSteps * SWIPE_STEP_MS + swipePauseMs + swipeHoldMs + TAP_SETTLE_MS;
        reply("ok");
    } else if (command == "scale" && !first.empty()) {
        // The simulated Bluetooth scale (keys 0 and 3 to 6 in the window): `off`, or the grams on it.
        g_simScaleTarget = first == "off" ? -1.0f : strtof(first.c_str(), nullptr);
        if (first == "off")
            g_simScaleOffset = 0.0f;
        reply("ok");
    } else if (command == "wait") {
        busyUntil = millis() + strtoul(first.c_str(), nullptr, 10);
        reply("ok");
    } else if (command == "shot" && !first.empty()) {
        SdlDriver::getInstance()->screenshot(first.c_str());
        reply("ok");
    } else if (command == "screen" && (first == "info" || first == "standby")) {
        controller.getUI()->changeScreen(first == "info" ? SCREEN_ID_INFO_SCREEN : SCREEN_ID_STANDBY_SCREEN);
        busyUntil = millis() + TAP_SETTLE_MS;
        reply("ok");
    } else if (command == "standby" && first == "request") {
        controller.requestStandby();
        busyUntil = millis() + TAP_SETTLE_MS;
        reply("ok");
    } else if (command == "flush" && first == "ask") {
        controller.getUI()->askFlush();
        busyUntil = millis() + TAP_SETTLE_MS;
        reply("ok");
    } else if (command == "ui") {
        reply(uiState());
    } else if (command == "shotview") {
        reply(shotViewState());
    } else if (command == "pairing" && first == "state") {
        reply(pairingState());
    } else if (command == "pairing" && first == "open") {
        reply(ClientAuth.openPairing() ? pairingState() : "error: no free slot");
    } else if (command == "pairing" && first == "cancel") {
        ClientAuth.cancelPairing();
        reply("ok");
    } else if (command == "pairing" && first == "revoke" && !second.empty()) {
        reply(ClientAuth.revokeClient(atoi(second.c_str())) ? "ok" : "error: not saved");
    } else if (command == "pairing" && first == "require" && (second == "on" || second == "off")) {
        reply(ClientAuth.setRequirePairing(second == "on") ? "ok" : "error: not saved");
    } else if (command == "nvs" && first == "fail" && (second == "on" || second == "off")) {
        g_simNvsFail = second == "on";
        reply("ok");
    } else if (command == "controller" && first == "diagnostics" && (second == "on" || second == "off")) {
        controller.getClientController()->simulateDiagnostics(second == "on");
        reply("ok");
    } else if (command == "controller" && first == "heat" && (second == "on" || second == "off")) {
        controller.getClientController()->simulateRogueHeat(second == "on");
        reply("ok");
    } else if (command == "controller" && (first == "brew-switch" || first == "steam-switch") &&
               (second == "on" || second == "off")) {
        controller.getClientController()->simulateButton(first == "brew-switch" ? 0 : 1, second == "on");
        reply("ok");
    } else if (command == "controller" && first == "trip") {
        controller.getClientController()->simulateSilentTrip();
        reply("ok");
    } else if (command == "controller" && first == "error" && !second.empty()) {
        controller.getClientController()->simulateError(atoi(second.c_str()));
        reply("ok");
    } else if (command == "wifi" && first == "state") {
        reply("{\"mode\":" + std::to_string(static_cast<int>(WiFi.getMode())) + ",\"connected\":" +
              (WiFi.status() == WL_CONNECTED ? "true" : "false") + ",\"begins\":" + std::to_string(WiFi.simBegins) + "}");
    } else if (command == "wifi" && first == "misses" && !second.empty()) {
        WiFi.simMisses = atoi(second.c_str());
        reply("ok");
    } else if (command == "wifi" && first == "clients" && !second.empty()) {
        WiFi.simApClients = atoi(second.c_str());
        reply("ok");
    } else if (command == "hold" && !second.empty()) {
        std::string duration;
        words >> duration;
        tapX = atoi(first.c_str());
        tapY = atoi(second.c_str());
        pushMouse(SDL_MOUSEBUTTONDOWN, tapX, tapY);
        releaseAt = millis() + strtoul(duration.c_str(), nullptr, 10);
        busyUntil = releaseAt + TAP_SETTLE_MS;
        reply("ok");
    } else if (command == "hit" && !second.empty()) {
        reply(hitState(atoi(first.c_str()), atoi(second.c_str())));
    } else if (command == "touch") {
        reply(touchState());
    } else if (command == "home") {
        reply(homeState());
    } else if (command == "modes") {
        reply(modesState());
    } else if (command == "altrelay" && !first.empty()) {
        controller.getSettings().setAltRelayFunction(atoi(first.c_str()));
        busyUntil = millis() + TAP_SETTLE_MS;
        reply("ok");
    } else if (command == "quit") {
        reply("ok");
        SDL_Event event{};
        event.type = SDL_QUIT;
        SDL_PushEvent(&event);
    } else if (!command.empty()) {
        reply("error: unknown command: " + line);
    }
}

void readInput() {
    pollfd in{STDIN_FILENO, POLLIN, 0};
    while (enabled && poll(&in, 1, 0) > 0) {
        char buffer[512];
        const ssize_t count = read(STDIN_FILENO, buffer, sizeof(buffer));
        if (count <= 0) { // end of input: stop reading, keep running
            enabled = false;
            break;
        }
        pending.append(buffer, static_cast<size_t>(count));
    }
    size_t newline;
    while ((newline = pending.find('\n')) != std::string::npos) {
        commands.push_back(pending.substr(0, newline));
        pending.erase(0, newline + 1);
    }
}

} // namespace

void simConsoleEnable() { enabled = true; }

void simConsolePoll() {
    if (!enabled && commands.empty() && releaseAt == 0 && swipeStep == 0)
        return;
    readInput();
    const unsigned long now = millis();
    if (swipeStep != 0 && now >= swipeNextAt) {
        // The moves are due at fixed times, so the stroke takes the time it was given however often this is called:
        // a call that comes late makes every move that is due, and the finger is where the last of them puts it.
        bool done = false;
        while (!done && now >= swipeNextAt) {
            tapX = swipeFromX + (swipeToX - swipeFromX) * swipeStep / swipeSteps;
            tapY = swipeFromY + (swipeToY - swipeFromY) * swipeStep / swipeSteps;
            swipeNextAt += SWIPE_STEP_MS + (swipeStep == (swipeSteps + 1) / 2 ? swipePauseMs : 0);
            done = swipeStep++ == swipeSteps;
        }
        SDL_Event event{};
        event.type = SDL_MOUSEMOTION;
        event.motion.x = tapX;
        event.motion.y = tapY;
        SDL_PushEvent(&event);
        if (done) {
            swipeStep = 0;
            releaseAt = now + swipeHoldMs;
        }
    }
    if (releaseAt != 0 && now >= releaseAt) {
        pushMouse(SDL_MOUSEBUTTONUP, tapX, tapY);
        releaseAt = 0;
        // On a busy host the finger lifts later than planned: the next command still waits for the settle time.
        if (busyUntil < now + TAP_SETTLE_MS)
            busyUntil = now + TAP_SETTLE_MS;
    }
    // The next command waits for the finger to be up, however long the stroke really took.
    if (now < busyUntil || swipeStep != 0 || releaseAt != 0 || commands.empty())
        return;
    const std::string line = commands.front();
    commands.pop_front();
    run(line);
}
