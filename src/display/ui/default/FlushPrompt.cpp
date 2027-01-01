#include "FlushPrompt.h"

#include <display/ui/default/eez/screens.h>
#include <display/ui/default/eez/ui.h>

namespace {

// Offsets from the overlay's centre. The generated back and start buttons sit at -50 and +50 on this row; they move
// apart to make room while the flush button shows. If a regenerated screen moves them, change these to match.
constexpr lv_coord_t ROW_Y = 130;
constexpr lv_coord_t GENERATED_X = 50;
constexpr lv_coord_t SPREAD_X = 95;
constexpr lv_coord_t BUTTON_WIDTH = 96;
constexpr lv_coord_t BUTTON_HEIGHT = 40;
constexpr lv_coord_t CAUTION_Y = 94; // between the generated text box (ends at 80) and the row

// The flush button lies where the brew screen's start button is, under the overlay. A second tap of a double tap on
// start must not flush, so presses this soon after the button appears are dropped.
constexpr uint32_t ARM_MS = 700;

// The overlay is deleted and rebuilt with its screen, which deletes these with it. They are found again by tag under
// the current overlay instead of being kept in pointers that could dangle.
char buttonTag;
char cautionTag;
uint32_t shownAt = 0;
lv_event_cb_t pressHandler = nullptr;

lv_obj_t *findChild(lv_obj_t *parent, void *tag) {
    const uint32_t count = lv_obj_get_child_cnt(parent);
    for (uint32_t i = 0; i < count; i++) {
        lv_obj_t *child = lv_obj_get_child(parent, i);
        if (lv_obj_get_user_data(child) == tag)
            return child;
    }
    return nullptr;
}

void onPressed(lv_event_t *event) {
    if (lv_tick_elaps(shownAt) < ARM_MS || pressHandler == nullptr)
        return;
    pressHandler(event);
}

lv_obj_t *buildButton(lv_obj_t *dialog) {
    lv_obj_t *button = lv_btn_create(dialog);
    lv_obj_set_user_data(button, &buttonTag);
    lv_obj_set_size(button, BUTTON_WIDTH, BUTTON_HEIGHT);
    lv_obj_align(button, LV_ALIGN_CENTER, 0, ROW_Y);
    lv_obj_set_style_radius(button, BUTTON_HEIGHT / 2, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(button, LV_OPA_TRANSP, LV_PART_MAIN);
    lv_obj_set_style_shadow_width(button, 0, LV_PART_MAIN);
    lv_obj_set_style_border_width(button, 2, LV_PART_MAIN);
    lv_obj_add_event_cb(button, onPressed, LV_EVENT_PRESSED, nullptr);
    lv_obj_t *label = lv_label_create(button);
    lv_obj_set_style_text_font(label, &lv_font_montserrat_18, LV_PART_MAIN);
    lv_label_set_text_static(label, "Flush");
    lv_obj_center(label);
    return button;
}

lv_obj_t *buildCaution(lv_obj_t *dialog) {
    lv_obj_t *caution = lv_label_create(dialog);
    lv_obj_set_user_data(caution, &cautionTag);
    lv_obj_set_style_text_font(caution, &lv_font_montserrat_14, LV_PART_MAIN);
    lv_label_set_text_static(caution, "Drip tray in place, no portafilter");
    lv_obj_align(caution, LV_ALIGN_CENTER, 0, CAUTION_Y);
    return caution;
}

void setHidden(lv_obj_t *object, bool hidden) {
    if (hidden)
        lv_obj_add_flag(object, LV_OBJ_FLAG_HIDDEN);
    else
        lv_obj_clear_flag(object, LV_OBJ_FLAG_HIDDEN);
}

} // namespace

namespace flush_prompt {

void update(bool offered, lv_event_cb_t onPress) {
    lv_obj_t *dialog = objects.confirm_dialog;
    if (dialog == nullptr)
        return;
    pressHandler = onPress;
    lv_obj_t *button = findChild(dialog, &buttonTag);
    lv_obj_t *caution = findChild(dialog, &cautionTag);
    const bool shown = button != nullptr && !lv_obj_has_flag(button, LV_OBJ_FLAG_HIDDEN);
    if (shown == offered)
        return;
    if (button == nullptr)
        button = buildButton(dialog);
    if (caution == nullptr)
        caution = buildCaution(dialog);
    if (offered) {
        const lv_color_t text = lv_color_hex(theme_colors[eez_flow_get_selected_theme_index()][0]);
        lv_obj_set_style_border_color(button, text, LV_PART_MAIN);
        lv_obj_set_style_text_color(button, text, LV_PART_MAIN);
        lv_obj_set_style_text_color(caution, text, LV_PART_MAIN);
        shownAt = lv_tick_get();
    }
    setHidden(button, !offered);
    setHidden(caution, !offered);
    const lv_coord_t x = offered ? SPREAD_X : GENERATED_X;
    lv_obj_set_pos(objects.confirm_back_button, -x, ROW_Y);
    lv_obj_set_pos(objects.confirm_ignore_button, x, ROW_Y);
}

} // namespace flush_prompt
