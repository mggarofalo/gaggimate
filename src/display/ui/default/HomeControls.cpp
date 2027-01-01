#include "HomeControls.h"

#include <display/core/Controller.h>
#include <display/main.h>
#include <display/ui/default/DefaultUI.h>
#include <display/ui/default/eez/actions.h>
#include <display/ui/default/eez/images.h>
#include <display/ui/default/eez/screens.h>
#include <display/ui/default/eez/ui.h>
#include <display/ui/default/page_icons.h>

namespace home_controls {

namespace {

// Flush asks first: the caution about the drip tray and the portafilter (openspec/specs/flush-from-confirm).
void askFlush(lv_event_t *) { controller.getUI()->askFlush(); }

// What a button shows and calls, and the caption under it, if any.
struct Spec {
    Control control;
    const lv_img_dsc_t *image;
    void (*action)(lv_event_t *);
    const char *caption;
};

const Spec SPECS[] = {
    {Control::Profile, &img_dropdown_bar_40x40, action_on_profile_select, nullptr},
    {Control::Adjust, &img_settings_40x40, action_on_profile_settings, nullptr},
    {Control::Standby, &img_power_40x40, action_on_standby, nullptr},
    {Control::Flush, &img_raindrops_filled_20x20, askFlush, "Flush"},
};

constexpr lv_opa_t OFF_OPA = LV_OPA_30;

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

lv_obj_t *root = nullptr; // transparent, takes no touches; everything else is its child
lv_obj_t *buttons[CONTROL_COUNT] = {};
lv_obj_t *captions[CONTROL_COUNT] = {};
lv_obj_t *pageIconObjects[mode_menu::MAX_MODES] = {};
int builtPageIcons = 0;
uint32_t builtTheme = 0;
Look looks[CONTROL_COUNT] = {};
PageIcons drawnPageIcons = NO_PAGE_ICONS; // what the image objects were last given

uint32_t themeColor(int index) { return theme_colors[eez_flow_get_selected_theme_index()][index]; }
lv_color_t textColor() { return lv_color_hex(themeColor(COLOR_ID_NICE_WHITE)); }
lv_color_t backgroundColor() { return lv_color_hex(themeColor(COLOR_ID_DARK)); }
lv_color_t amberColor() { return lv_color_hex(themeColor(COLOR_ID_WARNING)); }

void onRootDeleted(lv_event_t *) {
    root = nullptr;
    for (lv_obj_t *&button : buttons)
        button = nullptr;
    for (lv_obj_t *&caption : captions)
        caption = nullptr;
    for (lv_obj_t *&icon : pageIconObjects)
        icon = nullptr;
    builtPageIcons = 0;
    drawnPageIcons = NO_PAGE_ICONS;
}

void onButtonClicked(lv_event_t *e) {
    const Spec *spec = static_cast<const Spec *>(lv_event_get_user_data(e));
    spec->action(e);
}

lv_obj_t *makeDisc(lv_obj_t *parent, Point at, int radius) {
    lv_obj_t *disc = lv_obj_create(parent);
    lv_obj_remove_style_all(disc);
    lv_obj_set_size(disc, 2 * radius, 2 * radius);
    lv_obj_set_pos(disc, at.x - radius, at.y - radius);
    lv_obj_set_style_radius(disc, LV_RADIUS_CIRCLE, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(disc, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_clear_flag(disc, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    return disc;
}

void makeButton(const Spec &spec) {
    lv_obj_t *button = makeDisc(root, centre(spec.control), BUTTON_RADIUS);
    lv_obj_set_style_bg_color(button, lv_color_hex(themeColor(COLOR_ID_CARD_SHADE)), LV_PART_MAIN);
    lv_obj_set_style_border_width(button, 2, LV_PART_MAIN);
    lv_obj_set_style_bg_color(button, lv_color_hex(themeColor(COLOR_ID_BORDER_SHADE)), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_ext_click_area(button, TARGET_RADIUS - BUTTON_RADIUS);
    lv_obj_add_event_cb(button, onButtonClicked, LV_EVENT_CLICKED, const_cast<Spec *>(&spec));
    lv_obj_t *glyph = lv_img_create(button);
    lv_img_set_src(glyph, spec.image);
    lv_obj_set_style_img_recolor_opa(glyph, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_center(glyph);
    buttons[static_cast<int>(spec.control)] = button;
    if (spec.caption != nullptr) {
        lv_obj_t *caption = lv_label_create(root);
        lv_obj_set_style_text_font(caption, &lv_font_montserrat_14, LV_PART_MAIN);
        lv_label_set_text_static(caption, spec.caption);
        lv_obj_update_layout(caption);
        const Point at = captionCentre(spec.control);
        lv_obj_set_pos(caption, at.x - lv_obj_get_width(caption) / 2, at.y - lv_obj_get_height(caption) / 2);
        captions[static_cast<int>(spec.control)] = caption;
    }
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
    for (const Spec &spec : SPECS)
        makeButton(spec);
    for (int i = 0; i < pageIconCount; i++)
        pageIconObjects[i] = makePageIcon();
    builtPageIcons = pageIconCount;
    drawnPageIcons = NO_PAGE_ICONS;
    builtTheme = eez_flow_get_selected_theme_index();
}

void applyLook(lv_obj_t *button, lv_obj_t *caption, Look look) {
    if (caption != nullptr) {
        if (look == Look::Hidden)
            lv_obj_add_flag(caption, LV_OBJ_FLAG_HIDDEN);
        else
            lv_obj_clear_flag(caption, LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_style_text_color(caption, look == Look::Amber ? amberColor() : lv_color_hex(themeColor(COLOR_ID_SEMI_DARK)),
                                    LV_PART_MAIN);
        lv_obj_set_style_opa(caption, isLive(look) ? LV_OPA_COVER : OFF_OPA, LV_PART_MAIN);
    }
    if (look == Look::Hidden) {
        lv_obj_add_flag(button, LV_OBJ_FLAG_HIDDEN);
        return;
    }
    lv_obj_clear_flag(button, LV_OBJ_FLAG_HIDDEN);
    const lv_color_t ink = look == Look::Amber ? amberColor() : textColor();
    lv_obj_set_style_border_color(button, look == Look::Amber ? amberColor() : lv_color_hex(themeColor(COLOR_ID_BORDER_SHADE)),
                                  LV_PART_MAIN);
    lv_obj_set_style_img_recolor(lv_obj_get_child(button, 0), ink, LV_PART_MAIN);
    lv_obj_set_style_opa(button, isLive(look) ? LV_OPA_COVER : OFF_OPA, LV_PART_MAIN);
    if (isLive(look))
        lv_obj_add_flag(button, LV_OBJ_FLAG_CLICKABLE);
    else
        lv_obj_clear_flag(button, LV_OBJ_FLAG_CLICKABLE);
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

// The brew page's two image buttons beside the profile's name, which the profile and adjust buttons replace. The
// generated tick code drives their parents' hidden flag, not theirs.
void hideGeneratedIcons() {
    if (objects.profile_select_button == nullptr || objects.settings_button == nullptr || objects.profile_name == nullptr)
        return;
    lv_obj_add_flag(objects.profile_select_button, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(objects.settings_button, LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_style_text_align(objects.profile_name, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);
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
    for (const Spec &spec : SPECS) {
        const int index = static_cast<int>(spec.control);
        looks[index] = look(spec.control, state);
        if (buttons[index] != nullptr)
            applyLook(buttons[index], captions[index], looks[index]);
    }
    if (!(icons == drawnPageIcons))
        applyPageIcons(icons);
    if (state.page == MODE_BREW)
        hideGeneratedIcons();
}

Snapshot snapshot() {
    Snapshot result{};
    result.built = root != nullptr && lv_obj_get_parent(root) == lv_scr_act() && !lv_obj_has_flag(root, LV_OBJ_FLAG_HIDDEN);
    for (int i = 0; i < CONTROL_COUNT; i++) {
        result.shown[i] = result.built && buttons[i] != nullptr && !lv_obj_has_flag(buttons[i], LV_OBJ_FLAG_HIDDEN);
        result.live[i] = result.shown[i] && lv_obj_has_flag(buttons[i], LV_OBJ_FLAG_CLICKABLE);
        result.amber[i] = result.shown[i] && looks[i] == Look::Amber;
    }
    result.pageIcons = result.built ? drawnPageIcons : NO_PAGE_ICONS;
    result.pageIconsClear = result.built && pageIconsClear();
    result.generatedIconsHidden = objects.profile_select_button != nullptr && objects.settings_button != nullptr &&
                                  lv_obj_has_flag(objects.profile_select_button, LV_OBJ_FLAG_HIDDEN) &&
                                  lv_obj_has_flag(objects.settings_button, LV_OBJ_FLAG_HIDDEN);
    return result;
}

} // namespace home_controls
