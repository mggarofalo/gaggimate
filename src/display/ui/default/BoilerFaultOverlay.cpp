#include "BoilerFaultOverlay.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <display/ui/default/eez/screens.h>
#include <display/ui/default/eez/ui.h>
#include <lvgl.h>
#include <string>

namespace {

constexpr uint32_t CONFIRM_MS = 4000; // how long "Confirm" waits for the second tap

lv_obj_t *panel = nullptr; // covers the screen while a fault shows; everything else is its child
lv_obj_t *titleLabel = nullptr;
lv_obj_t *detailLabel = nullptr;
lv_obj_t *temperatureLabel = nullptr;
lv_obj_t *button = nullptr;
lv_obj_t *buttonLabel = nullptr;
lv_obj_t *noteLabel = nullptr;

std::function<void()> onAcknowledge;
bool confirming = false; // the button reads "Confirm"
uint32_t confirmSince = 0;
bool ready = false;   // the view last shown could be acknowledged
std::string drawn[4]; // the texts last set: title, detail, temperature, note

lv_color_t textColor() { return lv_color_hex(theme_colors[eez_flow_get_selected_theme_index()][COLOR_ID_NICE_WHITE]); }
lv_color_t backgroundColor() { return lv_color_hex(theme_colors[eez_flow_get_selected_theme_index()][COLOR_ID_DARK]); }

lv_obj_t *makeLabel(const lv_font_t *font, lv_coord_t width, lv_coord_t y) {
    lv_obj_t *label = lv_label_create(panel);
    lv_obj_set_style_text_font(label, font, LV_PART_MAIN);
    lv_obj_set_style_text_color(label, textColor(), LV_PART_MAIN);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);
    lv_label_set_long_mode(label, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(label, width);
    lv_label_set_text(label, "");
    lv_obj_align(label, LV_ALIGN_CENTER, 0, y);
    return label;
}

// Redrawing a label that has not changed would repaint the panel on every render.
void setText(lv_obj_t *label, std::string &last, const std::string &text) {
    if (text == last)
        return;
    last = text;
    lv_label_set_text(label, text.c_str());
}

// The button as `ready` and `confirming` have it.
void drawButton() {
    if (ready)
        lv_obj_clear_state(button, LV_STATE_DISABLED);
    else
        lv_obj_add_state(button, LV_STATE_DISABLED);
    const char *caption = confirming ? "Confirm" : "Acknowledge";
    if (strcmp(lv_label_get_text(buttonLabel), caption) == 0)
        return;
    lv_label_set_text(buttonLabel, caption);
    lv_obj_set_style_bg_color(button, lv_palette_main(confirming ? LV_PALETTE_RED : LV_PALETTE_BLUE), LV_PART_MAIN);
}

void onButtonClicked(lv_event_t *) {
    if (!ready)
        return;
    if (!confirming) { // the first tap only arms the button
        confirming = true;
        confirmSince = lv_tick_get();
        drawButton();
        return;
    }
    confirming = false;
    drawButton();
    if (onAcknowledge)
        onAcknowledge();
}

void build() {
    panel = lv_obj_create(lv_layer_top());
    lv_obj_remove_style_all(panel);
    lv_obj_set_size(panel, lv_pct(100), lv_pct(100)); // the panels are 480 or 466 pixels across
    lv_obj_center(panel);
    lv_obj_clear_flag(panel, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(panel, backgroundColor(), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(panel, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_add_flag(panel, LV_OBJ_FLAG_CLICKABLE); // taps do not reach the screen underneath

    // The screen is round: the widths follow the chord at each height.
    titleLabel = makeLabel(&lv_font_montserrat_24, 300, -168);
    lv_obj_set_style_text_color(titleLabel, lv_palette_main(LV_PALETTE_RED), LV_PART_MAIN);
    detailLabel = makeLabel(&lv_font_montserrat_16, 380, -66);
    temperatureLabel = makeLabel(&lv_font_montserrat_24, 380, 42);

    button = lv_btn_create(panel);
    lv_obj_set_size(button, 200, 52);
    lv_obj_align(button, LV_ALIGN_CENTER, 0, 110);
    lv_obj_add_event_cb(button, onButtonClicked, LV_EVENT_CLICKED, nullptr);
    buttonLabel = lv_label_create(button);
    lv_obj_set_style_text_font(buttonLabel, &lv_font_montserrat_18, LV_PART_MAIN);
    lv_label_set_text(buttonLabel, "");
    lv_obj_center(buttonLabel);

    noteLabel = makeLabel(&lv_font_montserrat_14, 300, 170);
    lv_obj_set_style_text_opa(noteLabel, LV_OPA_70, LV_PART_MAIN);

    confirming = ready = false;
    for (auto &text : drawn)
        text.clear();
}

void remove() {
    lv_obj_del(panel);
    panel = titleLabel = detailLabel = temperatureLabel = button = buttonLabel = noteLabel = nullptr;
}

} // namespace

bool boiler_fault_overlay::shown() { return panel != nullptr; }

void boiler_fault_overlay::update(const View &view, const std::function<void()> &acknowledge) {
    onAcknowledge = acknowledge;
    if (view.title == nullptr) {
        if (panel != nullptr)
            remove();
        return;
    }
    if (panel == nullptr)
        build();

    setText(titleLabel, drawn[0], view.title);
    setText(detailLabel, drawn[1], view.detail);
    char line[48] = "";
    if (view.hasTemperature && std::isfinite(view.temperature))
        snprintf(line, sizeof(line), "Boiler %.0f °C", static_cast<double>(view.temperature));
    setText(temperatureLabel, drawn[2], line);

    if (!view.acknowledgeable) { // the controller's trip clears when the machine is restarted, not here
        lv_obj_add_flag(button, LV_OBJ_FLAG_HIDDEN);
        setText(noteLabel, drawn[3], "");
        return;
    }
    lv_obj_clear_flag(button, LV_OBJ_FLAG_HIDDEN);
    ready = view.canAcknowledge;
    if (!ready || (confirming && lv_tick_elaps(confirmSince) > CONFIRM_MS))
        confirming = false;
    drawButton();
    char note[96] = "";
    if (confirming && view.unread) // the second tap is the one that counts: what was not checked stays said
        snprintf(note, sizeof(note), "The boiler cannot be checked. Tap again only if it has cooled.");
    else if (confirming)
        snprintf(note, sizeof(note), "Tap again to allow heating");
    else if (!ready && view.waitSeconds > 0)
        snprintf(note, sizeof(note), "Checking that the boiler has stopped heating: %lu s",
                 static_cast<unsigned long>(view.waitSeconds));
    else if (!ready)
        snprintf(note, sizeof(note), "Checking that the boiler has stopped heating");
    else if (view.unread) // nothing was checked: say so, and leave the judgement to the owner
        snprintf(note, sizeof(note), "The boiler cannot be checked. Acknowledge only if it has cooled.");
    setText(noteLabel, drawn[3], note);
}
