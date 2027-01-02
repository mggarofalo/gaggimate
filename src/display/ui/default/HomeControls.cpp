#include "HomeControls.h"

#include <display/ui/default/eez/images.h>
#include <display/ui/default/eez/screens.h>
#include <display/ui/default/eez/ui.h>
#include <display/ui/default/page_icons.h>

namespace home_controls {

namespace {

// A page's icon at its two sizes (page_icons.h, made by scripts/svg_icons.py from the SVG the menu's icon comes from).
struct PageIconImages {
    int mode;
    const lv_img_dsc_t *other;
    const lv_img_dsc_t *shown;
};

const PageIconImages PAGE_ICON_IMAGES[] = {
    {MODE_GRIND, &page_icon_grind, &page_icon_grind_shown},
    {MODE_WATER, &page_icon_water, &page_icon_water_shown},
    {MODE_BREW, &page_icon_brew, &page_icon_brew_shown},
    {MODE_STEAM, &page_icon_steam, &page_icon_steam_shown},
};

static_assert(PAGE_ICONS_SIZE == PAGE_ICON_SIZE && PAGE_ICONS_SIZE_SHOWN == PAGE_ICON_SIZE_SHOWN,
              "page_icons.h is not at the sizes HomeControlsModel.h lays out: run scripts/svg_icons.py");

const lv_img_dsc_t *pageIconImage(int mode, bool shown) {
    for (const PageIconImages &images : PAGE_ICON_IMAGES) {
        if (images.mode == mode)
            return shown ? images.shown : images.other;
    }
    return nullptr;
}

constexpr PageIcons NO_PAGE_ICONS{{{0, 0, 0, 0}, 0}, -1, false};

lv_obj_t *root = nullptr; // transparent, takes no touches; the icons are its children
lv_obj_t *pageIconObjects[mode_menu::MAX_MODES] = {};
int builtPageIcons = 0;
uint32_t builtTheme = 0;
PageIcons drawnPageIcons = NO_PAGE_ICONS; // what the image objects were last given

uint32_t themeColor(int index) { return theme_colors[eez_flow_get_selected_theme_index()][index]; }
lv_color_t textColor() { return lv_color_hex(themeColor(COLOR_ID_NICE_WHITE)); }
lv_color_t backgroundColor() { return lv_color_hex(themeColor(COLOR_ID_DARK)); }

void onRootDeleted(lv_event_t *) {
    root = nullptr;
    for (lv_obj_t *&icon : pageIconObjects)
        icon = nullptr;
    builtPageIcons = 0;
    drawnPageIcons = NO_PAGE_ICONS;
}

// An image that takes no touches: a press on it is a press on the screen, so a swipe can start there.
lv_obj_t *makePageIcon() {
    lv_obj_t *icon = lv_img_create(root);
    lv_obj_clear_flag(icon, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_img_recolor_opa(icon, LV_OPA_COVER, LV_PART_MAIN);
    return icon;
}

void build(lv_obj_t *screen, int pageIconCount) {
    if (root != nullptr)
        lv_obj_del(root); // onRootDeleted clears the pointers
    root = lv_obj_create(screen);
    lv_obj_remove_style_all(root);
    lv_obj_set_size(root, 2 * CENTRE, 2 * CENTRE);
    lv_obj_set_pos(root, 0, 0);
    lv_obj_clear_flag(root, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(root, onRootDeleted, LV_EVENT_DELETE, nullptr);
    for (int i = 0; i < pageIconCount; i++)
        pageIconObjects[i] = makePageIcon();
    builtPageIcons = pageIconCount;
    drawnPageIcons = NO_PAGE_ICONS;
    builtTheme = eez_flow_get_selected_theme_index();
}

// Gives each image object its page's icon, place and shade. Only called when `icons` is not what is drawn: setting a
// style invalidates the object whatever the value.
void applyPageIcons(const PageIcons &icons) {
    for (int i = 0; i < builtPageIcons; i++) {
        const bool shown = i == icons.shown;
        const lv_img_dsc_t *image = pageIconImage(icons.pages.mode[i], shown);
        if (image == nullptr) {
            lv_obj_add_flag(pageIconObjects[i], LV_OBJ_FLAG_HIDDEN);
            continue;
        }
        const Point at = pageIconCentre(i, builtPageIcons);
        const int size = pageIconSize(shown);
        lv_obj_clear_flag(pageIconObjects[i], LV_OBJ_FLAG_HIDDEN);
        lv_img_set_src(pageIconObjects[i], image);
        lv_obj_set_pos(pageIconObjects[i], at.x - size / 2, at.y - size / 2);
        // Shades of the text colour on the background, so every theme gets its own greys.
        const lv_color_t shade =
            lv_color_mix(textColor(), backgroundColor(), static_cast<uint8_t>(pageIconShare(shown, icons.dim)));
        lv_obj_set_style_img_recolor(pageIconObjects[i], shade, LV_PART_MAIN);
    }
    drawnPageIcons = icons;
}

// Whether `object`, or anything shown inside it, is a label or an image that lies under `area`. The controls' own
// objects are passed over.
bool drawsUnder(const lv_obj_t *object, const lv_area_t &area) {
    if (object == root || lv_obj_has_flag(object, LV_OBJ_FLAG_HIDDEN))
        return false;
    lv_area_t coords;
    lv_obj_get_coords(object, &coords);
    const bool draws = lv_obj_check_type(object, &lv_label_class) || lv_obj_check_type(object, &lv_img_class) ||
                       lv_obj_check_type(object, &lv_imgbtn_class);
    lv_area_t common;
    if (draws && _lv_area_intersect(&common, &coords, &area))
        return true;
    for (uint32_t i = 0; i < lv_obj_get_child_cnt(object); i++) {
        if (drawsUnder(lv_obj_get_child(object, i), area))
            return true;
    }
    return false;
}

// Whether the row of page icons has the glass to itself: the model does not repeat where the generated title and
// readouts are, so the simulator asks the screen.
bool pageIconsClear() {
    if (builtPageIcons == 0)
        return true;
    lv_obj_update_layout(lv_scr_act());
    lv_area_t row;
    lv_obj_get_coords(pageIconObjects[0], &row);
    for (int i = 1; i < builtPageIcons; i++) {
        lv_area_t coords;
        lv_obj_get_coords(pageIconObjects[i], &coords);
        _lv_area_join(&row, &row, &coords);
    }
    return !drawsUnder(lv_scr_act(), row);
}

} // namespace

void update(const State &state, const mode_menu::Modes &pages) {
    lv_obj_t *screen = lv_scr_act();
    const bool onScreen = root != nullptr && lv_obj_get_parent(root) == screen;
    if (!showsControls(state) || lv_disp_get_default()->scr_to_load != nullptr) {
        if (onScreen)
            lv_obj_add_flag(root, LV_OBJ_FLAG_HIDDEN);
        return;
    }
    const PageIcons icons = pageIcons(pages, state);
    if (!onScreen || builtPageIcons != icons.pages.count || builtTheme != eez_flow_get_selected_theme_index())
        build(screen, icons.pages.count);
    lv_obj_clear_flag(root, LV_OBJ_FLAG_HIDDEN);
    lv_obj_move_foreground(root);
    if (!(icons == drawnPageIcons))
        applyPageIcons(icons);
}

Snapshot snapshot() {
    Snapshot result{};
    result.built = root != nullptr && lv_obj_get_parent(root) == lv_scr_act() && !lv_obj_has_flag(root, LV_OBJ_FLAG_HIDDEN);
    result.pageIcons = result.built ? drawnPageIcons : NO_PAGE_ICONS;
    result.pageIconsClear = result.built && pageIconsClear();
    return result;
}

} // namespace home_controls
