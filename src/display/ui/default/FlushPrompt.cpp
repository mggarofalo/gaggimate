#include "FlushPrompt.h"

#include <display/ui/default/eez/images.h>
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
char panelTag;
uint32_t shownAt = 0;
lv_event_cb_t pressHandler = nullptr;

// The standalone panel: the generated overlay's size and rows, so the two look alike.
constexpr lv_coord_t PANEL_SIZE = 380;
constexpr lv_coord_t TITLE_Y = -140;
constexpr lv_coord_t SENTENCE_WIDTH = 260;
constexpr lv_coord_t BACK_X = -75;
constexpr lv_coord_t FLUSH_X = 30;
uint32_t panelShownAt = 0;
lv_event_cb_t panelFlushHandler = nullptr;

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

void onPanelFlushPressed(lv_event_t *event) {
    if (lv_tick_elaps(panelShownAt) < ARM_MS || panelFlushHandler == nullptr)
        return;
    panelFlushHandler(event);
}

lv_color_t textColor() { return lv_color_hex(theme_colors[eez_flow_get_selected_theme_index()][COLOR_ID_NICE_WHITE]); }
lv_color_t backgroundColor() { return lv_color_hex(theme_colors[eez_flow_get_selected_theme_index()][COLOR_ID_DARK]); }

// The outlined "Flush" button, on the buttons' row at `x` from the centre; `onPress` gets `userData`.
lv_obj_t *buildButton(lv_obj_t *dialog, lv_coord_t x, lv_event_cb_t onPress, void *userData) {
    lv_obj_t *button = lv_btn_create(dialog);
    lv_obj_set_user_data(button, &buttonTag);
    lv_obj_set_size(button, BUTTON_WIDTH, BUTTON_HEIGHT);
    lv_obj_align(button, LV_ALIGN_CENTER, x, ROW_Y);
    lv_obj_set_style_radius(button, BUTTON_HEIGHT / 2, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(button, LV_OPA_TRANSP, LV_PART_MAIN);
    lv_obj_set_style_shadow_width(button, 0, LV_PART_MAIN);
    lv_obj_set_style_border_width(button, 2, LV_PART_MAIN);
    lv_obj_add_event_cb(button, onPress, LV_EVENT_PRESSED, userData);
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

void paintButton(lv_obj_t *button) {
    lv_obj_set_style_border_color(button, textColor(), LV_PART_MAIN);
    lv_obj_set_style_text_color(button, textColor(), LV_PART_MAIN);
}

lv_obj_t *makeLabel(lv_obj_t *parent, const char *text, const lv_font_t *font, lv_coord_t y) {
    lv_obj_t *label = lv_label_create(parent);
    lv_obj_set_style_text_font(label, font, LV_PART_MAIN);
    lv_obj_set_style_text_color(label, textColor(), LV_PART_MAIN);
    lv_label_set_text_static(label, text);
    lv_obj_align(label, LV_ALIGN_CENTER, 0, y);
    return label;
}

// Built each time it opens, so it always has the current theme's colours.
void buildPanel(lv_obj_t *screen, lv_event_cb_t onBack, void *userData) {
    lv_obj_t *panel = lv_obj_create(screen);
    lv_obj_set_user_data(panel, &panelTag);
    lv_obj_set_size(panel, PANEL_SIZE, PANEL_SIZE);
    lv_obj_center(panel);
    lv_obj_set_style_pad_all(panel, 0, LV_PART_MAIN);
    lv_obj_set_style_border_width(panel, 0, LV_PART_MAIN);
    lv_obj_set_style_radius(panel, PANEL_SIZE / 2, LV_PART_MAIN);
    lv_obj_set_style_bg_color(panel, backgroundColor(), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(panel, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_clear_flag(panel, LV_OBJ_FLAG_SCROLLABLE);

    makeLabel(panel, "Flush", &lv_font_montserrat_24, TITLE_Y);
    lv_obj_t *sentence = makeLabel(panel, "Make sure the drip tray is in place and no portafilter is locked in.",
                                   &lv_font_montserrat_18, 0);
    lv_obj_set_width(sentence, SENTENCE_WIDTH);
    lv_obj_set_style_text_align(sentence, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);

    lv_obj_t *back = lv_imgbtn_create(panel);
    lv_obj_set_size(back, LV_SIZE_CONTENT, 40);
    lv_imgbtn_set_src(back, LV_IMGBTN_STATE_RELEASED, nullptr, &img_angle_left_40x40, nullptr);
    lv_obj_align(back, LV_ALIGN_CENTER, BACK_X, ROW_Y);
    lv_obj_set_style_img_recolor(back, textColor(), LV_PART_MAIN);
    lv_obj_set_style_img_recolor_opa(back, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_add_event_cb(back, onBack, LV_EVENT_CLICKED, userData);

    paintButton(buildButton(panel, FLUSH_X, onPanelFlushPressed, userData));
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
        button = buildButton(dialog, 0, onPressed, nullptr);
    if (caution == nullptr)
        caution = buildCaution(dialog);
    if (offered) {
        paintButton(button);
        lv_obj_set_style_text_color(caution, textColor(), LV_PART_MAIN);
        shownAt = lv_tick_get();
    }
    setHidden(button, !offered);
    setHidden(caution, !offered);
    const lv_coord_t x = offered ? SPREAD_X : GENERATED_X;
    lv_obj_set_pos(objects.confirm_back_button, -x, ROW_Y);
    lv_obj_set_pos(objects.confirm_ignore_button, x, ROW_Y);
}

void updateStandalone(bool visible, lv_event_cb_t onFlush, lv_event_cb_t onBack, void *userData) {
    lv_obj_t *screen = objects.brew_screen;
    if (screen == nullptr)
        return;
    lv_obj_t *panel = findChild(screen, &panelTag);
    const bool shown = panel != nullptr && !lv_obj_has_flag(panel, LV_OBJ_FLAG_HIDDEN);
    if (shown == visible)
        return;
    if (!visible) {
        // Hidden, not deleted: this may run while its button is still pressed, and LVGL, on losing the pressed object,
        // gives the rest of the press to whatever lies underneath on the brew screen.
        lv_obj_add_flag(panel, LV_OBJ_FLAG_HIDDEN);
        return;
    }
    if (panel != nullptr)
        lv_obj_del(panel); // the hidden one from last time; a new one takes the current theme's colours
    panelFlushHandler = onFlush;
    panelShownAt = lv_tick_get();
    buildPanel(screen, onBack, userData);
}

} // namespace flush_prompt
