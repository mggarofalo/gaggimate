#include "PairingOverlay.h"

#include <Arduino.h>
#include <WiFi.h>
#include <display/core/PairingControl.h>
#include <display/ui/default/eez/screens.h>
#include <display/ui/default/eez/ui.h>
#include <string>

namespace {

constexpr uint32_t REFRESH_MS = 500;
constexpr uint32_t NOTICE_MS = 4000;  // how long "Could not save" stays up
constexpr uint32_t CONFIRM_MS = 4000; // how long "Confirm" waits for the second tap on a revoke button
constexpr lv_coord_t QR_SIZE = 180;
constexpr lv_coord_t QR_QUIET = 14; // white margin around the QR code, which a camera needs on a dark theme

PairingControl *control = nullptr;

lv_obj_t *panel = nullptr;      // covers the screen while open; everything else is its child
lv_obj_t *openedOver = nullptr; // the screen the panel was opened over; it closes when another one loads
lv_timer_t *refreshTimer = nullptr;

lv_obj_t *listView = nullptr;
lv_obj_t *clientList = nullptr;
lv_obj_t *requireSwitch = nullptr;
lv_obj_t *unsignedLabel = nullptr;
lv_obj_t *pairButton = nullptr;

lv_obj_t *pairView = nullptr;
lv_obj_t *qrCode = nullptr;
lv_obj_t *codeLabel = nullptr;
lv_obj_t *countdownLabel = nullptr;

std::string shownRows;    // what the client list was last built from
uint32_t shownSerial = 0; // the pairing window the QR code was last drawn for; the code itself is not kept
bool noticeShown = false; // a change could not be saved; the panel says so for a few seconds
uint32_t noticeSince = 0;
int confirmCid = 0; // the client whose revoke button reads "Confirm"
uint32_t confirmSince = 0;

lv_color_t textColor() { return lv_color_hex(theme_colors[eez_flow_get_selected_theme_index()][COLOR_ID_NICE_WHITE]); }
lv_color_t backgroundColor() { return lv_color_hex(theme_colors[eez_flow_get_selected_theme_index()][COLOR_ID_DARK]); }

// The address a client reaches the web server at: on Wi-Fi, or the access point's while in setup mode.
std::string deviceHost() {
    const IPAddress address = WiFi.status() == WL_CONNECTED ? WiFi.localIP() : WiFi.softAPIP();
    return address.toString().c_str();
}

lv_obj_t *makeLabel(lv_obj_t *parent, const char *text, const lv_font_t *font) {
    lv_obj_t *label = lv_label_create(parent);
    lv_obj_set_style_text_font(label, font, LV_PART_MAIN);
    lv_obj_set_style_text_color(label, textColor(), LV_PART_MAIN);
    lv_label_set_text(label, text);
    return label;
}

lv_obj_t *makeButton(lv_obj_t *parent, const char *text, lv_coord_t width, lv_coord_t height, lv_event_cb_t onClick,
                     void *userData = nullptr) {
    lv_obj_t *button = lv_btn_create(parent);
    lv_obj_set_size(button, width, height);
    lv_obj_add_event_cb(button, onClick, LV_EVENT_CLICKED, userData);
    lv_obj_t *label = lv_label_create(button);
    lv_obj_set_style_text_font(label, &lv_font_montserrat_16, LV_PART_MAIN);
    lv_label_set_text(label, text);
    lv_obj_center(label);
    return button;
}

// A plain container: no background, border, padding or scrolling of its own.
lv_obj_t *makeGroup(lv_obj_t *parent, lv_coord_t width, lv_coord_t height) {
    lv_obj_t *group = lv_obj_create(parent);
    lv_obj_remove_style_all(group);
    lv_obj_set_size(group, width, height);
    lv_obj_clear_flag(group, LV_OBJ_FLAG_SCROLLABLE);
    return group;
}

void showNotice() {
    noticeShown = true;
    noticeSince = lv_tick_get();
}

void close() {
    if (panel == nullptr)
        return;
    control->cancelPairing(); // a code nobody can see any more must not stay valid
    if (refreshTimer != nullptr)
        lv_timer_del(refreshTimer);
    refreshTimer = nullptr;
    lv_obj_del_async(panel); // async: this may run inside an event of one of the panel's own buttons
    panel = openedOver = nullptr;
    listView = clientList = requireSwitch = unsignedLabel = pairButton = nullptr;
    pairView = qrCode = codeLabel = countdownLabel = nullptr;
    shownRows.clear();
    shownSerial = 0;
    noticeShown = false;
    confirmCid = 0;
}

void refresh();
void refreshSoon() {
    lv_async_call(
        [](void *) {
            if (panel != nullptr)
                refresh();
        },
        nullptr);
}

void onRevokeClicked(lv_event_t *event) {
    const int cid = static_cast<int>(reinterpret_cast<intptr_t>(lv_event_get_user_data(event)));
    if (confirmCid == cid) {
        if (!control->revokeClient(cid))
            showNotice();
        confirmCid = 0;
    } else {
        confirmCid = cid; // the first tap only arms the button
        confirmSince = lv_tick_get();
    }
    refreshSoon(); // rebuilding the rows deletes the button this event came from
}

void buildRows(const PairingState &state) {
    lv_obj_clean(clientList);
    if (state.clients.empty()) {
        lv_obj_t *none = makeLabel(clientList, "No clients paired", &lv_font_montserrat_16);
        lv_obj_set_style_text_opa(none, LV_OPA_60, LV_PART_MAIN);
        return;
    }
    for (const auto &client : state.clients) {
        lv_obj_t *row = makeGroup(clientList, lv_pct(100), 44);
        lv_obj_t *name = makeLabel(row, (std::to_string(client.cid) + "   " + client.name).c_str(), &lv_font_montserrat_16);
        lv_label_set_long_mode(name, LV_LABEL_LONG_DOT);
        lv_obj_set_width(name, 190);
        lv_obj_align(name, LV_ALIGN_LEFT_MID, 4, 0);
        const bool confirming = confirmCid == client.cid;
        lv_obj_t *revoke = makeButton(row, confirming ? "Confirm" : "Revoke", 100, 36, onRevokeClicked,
                                      reinterpret_cast<void *>(static_cast<intptr_t>(client.cid)));
        if (confirming)
            lv_obj_set_style_bg_color(revoke, lv_palette_main(LV_PALETTE_RED), LV_PART_MAIN);
        lv_obj_align(revoke, LV_ALIGN_RIGHT_MID, -4, 0);
    }
}

void showList(const PairingState &state) {
    lv_obj_add_flag(pairView, LV_OBJ_FLAG_HIDDEN);
    lv_obj_clear_flag(listView, LV_OBJ_FLAG_HIDDEN);

    if (confirmCid != 0 && lv_tick_elaps(confirmSince) > CONFIRM_MS)
        confirmCid = 0;
    std::string rows = std::to_string(confirmCid);
    for (const auto &client : state.clients)
        rows += "\n" + std::to_string(client.cid) + " " + client.name;
    if (rows != shownRows) {
        shownRows = rows;
        buildRows(state);
    }

    if (state.required)
        lv_obj_add_state(requireSwitch, LV_STATE_CHECKED);
    else
        lv_obj_clear_state(requireSwitch, LV_STATE_CHECKED);
    if (noticeShown && lv_tick_elaps(noticeSince) > NOTICE_MS)
        noticeShown = false;
    if (noticeShown) { // the list and the switch above already show that nothing changed
        lv_label_set_text(unsignedLabel, "Could not save. Nothing changed.");
        lv_obj_set_style_text_color(unsignedLabel, lv_palette_main(LV_PALETTE_RED), LV_PART_MAIN);
        lv_obj_set_style_text_opa(unsignedLabel, LV_OPA_COVER, LV_PART_MAIN);
    } else {
        lv_label_set_text_fmt(unsignedLabel, "Unsigned requests since boot: %lu",
                              static_cast<unsigned long>(state.unsignedRequests));
        lv_obj_set_style_text_color(unsignedLabel, textColor(), LV_PART_MAIN);
        lv_obj_set_style_text_opa(unsignedLabel, LV_OPA_70, LV_PART_MAIN);
    }
    if (state.canPair)
        lv_obj_clear_state(pairButton, LV_STATE_DISABLED);
    else
        lv_obj_add_state(pairButton, LV_STATE_DISABLED);
}

void showPairing(const PairingState &state) {
    lv_obj_add_flag(listView, LV_OBJ_FLAG_HIDDEN);
    lv_obj_clear_flag(pairView, LV_OBJ_FLAG_HIDDEN);

    if (state.pairingSerial != shownSerial) {
        shownSerial = state.pairingSerial;
        std::string url = pairing_code::url(deviceHost(), state.pairingCid, state.code);
        lv_qrcode_update(qrCode, url.c_str(), url.size());
        // "3-AAAQE-AYEAU-DAOCA-JBIFQ-YDIOB-4" on two lines, broken after the third group.
        std::string typed = pairing_code::typed(state.pairingCid, state.code);
        const size_t middle = typed.find('-', typed.find('-', typed.find('-', typed.find('-') + 1) + 1) + 1);
        typed[middle] = '\n';
        lv_label_set_text(codeLabel, typed.c_str());
        // The screen has the code now; these working copies need not outlive it.
        client_auth::wipe(&url[0], url.size());
        client_auth::wipe(&typed[0], typed.size());
    }
    lv_label_set_text_fmt(countdownLabel, "Expires in %lu:%02lu", static_cast<unsigned long>(state.secondsLeft / 60),
                          static_cast<unsigned long>(state.secondsLeft % 60));
}

void refresh() {
    if (lv_scr_act() != openedOver) { // the display moved on (a brew started, standby): do not cover it
        close();
        return;
    }
    const PairingState state = control->pairingState();
    if (state.pairing)
        showPairing(state);
    else
        showList(state); // also where a finished or expired pairing lands
}

void buildListView() {
    listView = makeGroup(panel, 480, 480);
    lv_obj_center(listView);

    lv_obj_t *title = makeLabel(listView, "Paired clients", &lv_font_montserrat_20);
    lv_obj_align(title, LV_ALIGN_CENTER, 0, -185);

    clientList = makeGroup(listView, 320, 176);
    lv_obj_add_flag(clientList, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scroll_dir(clientList, LV_DIR_VER);
    lv_obj_set_flex_flow(clientList, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(clientList, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_align(clientList, LV_ALIGN_CENTER, 0, -72);

    lv_obj_t *requireRow = makeGroup(listView, 300, 40);
    lv_obj_align(requireRow, LV_ALIGN_CENTER, 0, 46);
    lv_obj_t *requireLabel = makeLabel(requireRow, "Require pairing", &lv_font_montserrat_18);
    lv_obj_align(requireLabel, LV_ALIGN_LEFT_MID, 4, 0);
    requireSwitch = lv_switch_create(requireRow);
    lv_obj_set_size(requireSwitch, 64, 34);
    lv_obj_align(requireSwitch, LV_ALIGN_RIGHT_MID, -4, 0);
    lv_obj_add_event_cb(
        requireSwitch,
        [](lv_event_t *event) {
            if (!control->setRequirePairing(lv_obj_has_state(lv_event_get_target(event), LV_STATE_CHECKED)))
                showNotice();
            refreshSoon(); // puts the switch back where the stored value is
        },
        LV_EVENT_VALUE_CHANGED, nullptr);

    unsignedLabel = makeLabel(listView, "", &lv_font_montserrat_14);
    lv_obj_set_style_text_opa(unsignedLabel, LV_OPA_70, LV_PART_MAIN);
    lv_obj_align(unsignedLabel, LV_ALIGN_CENTER, 0, 88);

    pairButton = makeButton(listView, "Pair", 120, 48, [](lv_event_t *) {
        if (control->openPairing())
            refresh();
    });
    lv_obj_align(pairButton, LV_ALIGN_CENTER, -68, 142);
    lv_obj_t *closeButton = makeButton(listView, "Close", 120, 48, [](lv_event_t *) { close(); });
    lv_obj_align(closeButton, LV_ALIGN_CENTER, 68, 142);
}

void buildPairView() {
    pairView = makeGroup(panel, 480, 480);
    lv_obj_center(pairView);

    lv_obj_t *title = makeLabel(pairView, "Scan or type to pair", &lv_font_montserrat_20);
    lv_obj_align(title, LV_ALIGN_CENTER, 0, -196);

    lv_obj_t *quietZone = makeGroup(pairView, QR_SIZE + 2 * QR_QUIET, QR_SIZE + 2 * QR_QUIET);
    lv_obj_set_style_bg_color(quietZone, lv_color_white(), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(quietZone, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_align(quietZone, LV_ALIGN_CENTER, 0, -68);
    qrCode = lv_qrcode_create(quietZone, QR_SIZE, lv_color_black(), lv_color_white());
    lv_obj_center(qrCode);

    codeLabel = makeLabel(pairView, "", &lv_font_montserrat_20);
    lv_obj_set_style_text_align(codeLabel, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);
    lv_obj_set_style_text_letter_space(codeLabel, 1, LV_PART_MAIN);
    lv_obj_align(codeLabel, LV_ALIGN_CENTER, 0, 68);

    countdownLabel = makeLabel(pairView, "", &lv_font_montserrat_16);
    lv_obj_set_style_text_opa(countdownLabel, LV_OPA_70, LV_PART_MAIN);
    lv_obj_align(countdownLabel, LV_ALIGN_CENTER, 0, 116);

    lv_obj_t *cancelButton = makeButton(pairView, "Cancel", 120, 44, [](lv_event_t *) {
        control->cancelPairing();
        refresh();
    });
    lv_obj_align(cancelButton, LV_ALIGN_CENTER, 0, 164);
}

void open() {
    if (panel != nullptr || control == nullptr)
        return;
    openedOver = lv_scr_act();
    panel = makeGroup(lv_layer_top(), 480, 480);
    lv_obj_center(panel);
    lv_obj_set_style_bg_color(panel, backgroundColor(), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(panel, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_add_flag(panel, LV_OBJ_FLAG_CLICKABLE); // taps do not reach the screen underneath
    buildListView();
    buildPairView();
    refreshTimer = lv_timer_create([](lv_timer_t *) { refresh(); }, REFRESH_MS, nullptr);
    refresh();
}

void onTriggerClicked(lv_event_t *) { open(); }

} // namespace

void pairing_overlay::attach(lv_obj_t *trigger, PairingControl &pairingControl) {
    control = &pairingControl;
    if (trigger == nullptr)
        return;
    lv_obj_add_flag(trigger, LV_OBJ_FLAG_CLICKABLE);
    // The caller runs again for the same object when its inputs change; remove first so the handler is there once.
    lv_obj_remove_event_cb(trigger, onTriggerClicked);
    lv_obj_add_event_cb(trigger, onTriggerClicked, LV_EVENT_CLICKED, nullptr);
}
