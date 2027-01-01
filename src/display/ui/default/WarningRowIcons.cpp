#include "WarningRowIcons.h"

#include "warning_icons.h"
#include <display/ui/default/eez/screens.h>
#include <display/ui/default/eez/ui.h>

namespace warning_row_icons {

namespace {

// A warning the generated row has no icon for, and its icon.
struct Extra {
    WarningType type;
    const lv_img_dsc_t *image;
};

const Extra EXTRAS[] = {
    {WARNING_STEAM_VALVE, &warning_icon_steam_valve},
};
constexpr int EXTRA_COUNT = sizeof(EXTRAS) / sizeof(EXTRAS[0]);

// One generated row, found through its first icon (null while its screen does not exist), and the icons added to it.
struct Row {
    lv_obj_t **first;
    lv_obj_t *icons[EXTRA_COUNT];
};

Row rows[] = {
    {&objects.obj0__steam_switch_on, {}}, // the brew page's
    {&objects.obj1__steam_switch_on, {}}, // the menu's
};

// Warn and error as the row's own icons are drawn (create_user_widget_warnings in eez/screens.c).
lv_color_t colour(warning_policy::Tone tone) {
    const int slot = tone == warning_policy::Tone::Error  ? COLOR_ID_TEMPERATURE
                     : tone == warning_policy::Tone::Warn ? COLOR_ID_WARNING
                                                          : COLOR_ID_NICE_WHITE;
    return lv_color_hex(theme_colors[eez_flow_get_selected_theme_index()][slot]);
}

// The screen, and the row with it, was deleted: the icon is gone.
void onDeleted(lv_event_t *event) { *static_cast<lv_obj_t **>(lv_event_get_user_data(event)) = nullptr; }

void build(lv_obj_t *row, const Extra &extra, lv_obj_t **icon) {
    *icon = lv_img_create(row);
    lv_img_set_src(*icon, extra.image);
    lv_obj_set_style_img_recolor_opa(*icon, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_add_flag(*icon, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_event_cb(*icon, onDeleted, LV_EVENT_DELETE, icon);
}

} // namespace

void update(const WarningManager &warnings) {
    for (Row &row : rows) {
        if (*row.first == nullptr)
            continue;
        for (int i = 0; i < EXTRA_COUNT; i++) {
            lv_obj_t *&icon = row.icons[i];
            if (icon == nullptr)
                build(lv_obj_get_parent(*row.first), EXTRAS[i], &icon);
            const warning_policy::Treatment treatment = warnings.treatment(EXTRAS[i].type);
            const bool shown = warning_policy::shown(treatment);
            // Only on a change: setting a style or a flag redraws.
            if (shown == lv_obj_has_flag(icon, LV_OBJ_FLAG_HIDDEN)) {
                if (shown)
                    lv_obj_clear_flag(icon, LV_OBJ_FLAG_HIDDEN);
                else
                    lv_obj_add_flag(icon, LV_OBJ_FLAG_HIDDEN);
            }
            const lv_color_t ink = colour(warning_policy::tone(treatment));
            if (shown && lv_obj_get_style_img_recolor(icon, LV_PART_MAIN).full != ink.full)
                lv_obj_set_style_img_recolor(icon, ink, LV_PART_MAIN);
        }
    }
}

State state(WarningType type, const lv_obj_t *screen) {
    for (const Row &row : rows) {
        for (int i = 0; i < EXTRA_COUNT; i++) {
            const lv_obj_t *icon = row.icons[i];
            if (EXTRAS[i].type != type || icon == nullptr || lv_obj_get_screen(icon) != screen)
                continue;
            return {true, !lv_obj_has_flag(icon, LV_OBJ_FLAG_HIDDEN),
                    lv_color_to32(lv_obj_get_style_img_recolor(icon, LV_PART_MAIN)) & 0xffffff};
        }
    }
    return {false, false, 0};
}

} // namespace warning_row_icons
