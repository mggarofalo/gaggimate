#include "RefillNotice.h"

#include <display/ui/default/eez/screens.h>
#include <display/ui/default/eez/ui.h>

namespace {

// From the centre of the 480 px screen. The panel covers the middle of the page (the brew page's profile name, the
// water page's temperature and its two buttons) and stays between the side buttons on the rim. The readings above
// it, the warning icons and the bottom button below it stay visible.
constexpr lv_coord_t PANEL_WIDTH = 296; // covers the grind page's clock icon at the left
constexpr lv_coord_t PANEL_HEIGHT = 176;
constexpr lv_coord_t PANEL_RADIUS = 30;
constexpr lv_coord_t PANEL_Y = -30;
constexpr lv_coord_t TITLE_Y = -52;
constexpr lv_coord_t VALVE_Y = -4;
constexpr lv_coord_t STANDBY_Y = 46;
constexpr lv_coord_t TEXT_WIDTH = PANEL_WIDTH;

// A screen is deleted and rebuilt by the flow, which deletes the notice with it. It is found again by tag
// under the current screen instead of being kept in a pointer that could dangle. Children are in build order.
char panelTag;
enum Child { TITLE, VALVE, STANDBY };

lv_obj_t *findPanel(lv_obj_t *screen) {
    const uint32_t count = lv_obj_get_child_cnt(screen);
    for (uint32_t i = 0; i < count; i++) {
        lv_obj_t *child = lv_obj_get_child(screen, i);
        if (lv_obj_get_user_data(child) == &panelTag)
            return child;
    }
    return nullptr;
}

void makeLine(lv_obj_t *panel, const char *text, const lv_font_t *font, lv_coord_t y) {
    lv_obj_t *label = lv_label_create(panel);
    lv_obj_set_style_text_font(label, font, LV_PART_MAIN);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);
    lv_obj_set_width(label, TEXT_WIDTH);
    lv_label_set_text_static(label, text);
    lv_obj_align(label, LV_ALIGN_CENTER, 0, y);
}

// Clickable on purpose: it takes the taps meant for what it covers while the pump runs.
lv_obj_t *buildPanel(lv_obj_t *screen) {
    lv_obj_t *panel = lv_obj_create(screen);
    lv_obj_set_user_data(panel, &panelTag);
    lv_obj_set_size(panel, PANEL_WIDTH, PANEL_HEIGHT);
    lv_obj_align(panel, LV_ALIGN_CENTER, 0, PANEL_Y);
    lv_obj_set_style_pad_all(panel, 0, LV_PART_MAIN);
    lv_obj_set_style_border_width(panel, 0, LV_PART_MAIN);
    lv_obj_set_style_radius(panel, PANEL_RADIUS, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(panel, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_clear_flag(panel, LV_OBJ_FLAG_SCROLLABLE);
    makeLine(panel, "Refilling boiler", &lv_font_montserrat_24, TITLE_Y);
    makeLine(panel, "Keep the steam valve closed", &lv_font_montserrat_18, VALVE_Y);
    makeLine(panel, "Standby follows", &lv_font_montserrat_18, STANDBY_Y);
    return panel;
}

void setHidden(lv_obj_t *object, bool hidden) {
    if (hidden == lv_obj_has_flag(object, LV_OBJ_FLAG_HIDDEN))
        return;
    if (hidden)
        lv_obj_add_flag(object, LV_OBJ_FLAG_HIDDEN);
    else
        lv_obj_clear_flag(object, LV_OBJ_FLAG_HIDDEN);
}

} // namespace

namespace refill_notice {

void update(lv_obj_t *screen, bool refilling, bool standbyFollows) {
    if (screen == nullptr)
        return;
    lv_obj_t *panel = findPanel(screen);
    if (panel == nullptr) {
        if (!refilling)
            return;
        panel = buildPanel(screen);
        lv_obj_add_flag(panel, LV_OBJ_FLAG_HIDDEN);
    }
    if (refilling && lv_obj_has_flag(panel, LV_OBJ_FLAG_HIDDEN)) {
        // The theme may have changed since it last showed.
        const int theme = eez_flow_get_selected_theme_index();
        lv_obj_set_style_bg_color(panel, lv_color_hex(theme_colors[theme][COLOR_ID_DARK]), LV_PART_MAIN);
        lv_obj_set_style_text_color(panel, lv_color_hex(theme_colors[theme][COLOR_ID_NICE_WHITE]), LV_PART_MAIN);
    }
    // Hidden, never deleted while its screen lives: deleting an object a finger rests on hands the rest of that press
    // to whatever lies underneath.
    setHidden(panel, !refilling);
    setHidden(lv_obj_get_child(panel, STANDBY), !standbyFollows);
}

bool isShown(lv_obj_t *screen) {
    if (screen == nullptr)
        return false;
    lv_obj_t *panel = findPanel(screen);
    return panel != nullptr && !lv_obj_has_flag(panel, LV_OBJ_FLAG_HIDDEN);
}

} // namespace refill_notice
