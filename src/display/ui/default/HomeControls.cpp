#include "HomeControls.h"

#include <display/core/Controller.h>
#include <display/main.h>
#include <display/ui/default/DefaultUI.h>
#include <display/ui/default/eez/actions.h>
#include <display/ui/default/eez/images.h>
#include <display/ui/default/eez/screens.h>
#include <display/ui/default/eez/ui.h>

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

lv_obj_t *root = nullptr; // transparent, takes no touches; everything else is its child
lv_obj_t *buttons[CONTROL_COUNT] = {};
lv_obj_t *captions[CONTROL_COUNT] = {};
lv_obj_t *dotObjects[mode_menu::MAX_MODES] = {};
int builtDots = 0;
uint32_t builtTheme = 0;
Look looks[CONTROL_COUNT] = {};
Dots drawnDots{0, -1, false};

uint32_t themeColor(int index) { return theme_colors[eez_flow_get_selected_theme_index()][index]; }
lv_color_t textColor() { return lv_color_hex(themeColor(0)); }
lv_color_t backgroundColor() { return lv_color_hex(themeColor(1)); }
lv_color_t amberColor() { return lv_color_hex(themeColor(8)); }

void onRootDeleted(lv_event_t *) {
    root = nullptr;
    for (lv_obj_t *&button : buttons)
        button = nullptr;
    for (lv_obj_t *&caption : captions)
        caption = nullptr;
    for (lv_obj_t *&dot : dotObjects)
        dot = nullptr;
    builtDots = 0;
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
    lv_obj_set_style_bg_color(button, lv_color_hex(themeColor(9)), LV_PART_MAIN);
    lv_obj_set_style_border_width(button, 2, LV_PART_MAIN);
    lv_obj_set_style_bg_color(button, lv_color_hex(themeColor(10)), LV_PART_MAIN | LV_STATE_PRESSED);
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

void build(lv_obj_t *screen, int dotCount) {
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
    for (int i = 0; i < dotCount; i++)
        dotObjects[i] = makeDisc(root, dotCentre(i, dotCount), DOT_RADIUS + 1);
    builtDots = dotCount;
    builtTheme = eez_flow_get_selected_theme_index();
}

void applyLook(lv_obj_t *button, lv_obj_t *caption, Look look) {
    if (caption != nullptr) {
        if (look == Look::Hidden)
            lv_obj_add_flag(caption, LV_OBJ_FLAG_HIDDEN);
        else
            lv_obj_clear_flag(caption, LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_style_text_color(caption, look == Look::Amber ? amberColor() : lv_color_hex(themeColor(3)), LV_PART_MAIN);
        lv_obj_set_style_opa(caption, isLive(look) ? LV_OPA_COVER : OFF_OPA, LV_PART_MAIN);
    }
    if (look == Look::Hidden) {
        lv_obj_add_flag(button, LV_OBJ_FLAG_HIDDEN);
        return;
    }
    lv_obj_clear_flag(button, LV_OBJ_FLAG_HIDDEN);
    const lv_color_t ink = look == Look::Amber ? amberColor() : textColor();
    lv_obj_set_style_border_color(button, look == Look::Amber ? amberColor() : lv_color_hex(themeColor(10)), LV_PART_MAIN);
    lv_obj_set_style_img_recolor(lv_obj_get_child(button, 0), ink, LV_PART_MAIN);
    lv_obj_set_style_opa(button, isLive(look) ? LV_OPA_COVER : OFF_OPA, LV_PART_MAIN);
    if (isLive(look))
        lv_obj_add_flag(button, LV_OBJ_FLAG_CLICKABLE);
    else
        lv_obj_clear_flag(button, LV_OBJ_FLAG_CLICKABLE);
}

void applyDots(const Dots &dots) {
    for (int i = 0; i < builtDots; i++) {
        const bool lit = i == dots.lit;
        const int radius = lit ? DOT_RADIUS + 1 : DOT_RADIUS;
        const Point at = dotCentre(i, builtDots);
        lv_obj_set_size(dotObjects[i], 2 * radius, 2 * radius);
        lv_obj_set_pos(dotObjects[i], at.x - radius, at.y - radius);
        // Shades of the text colour on the background, so every theme gets its own greys.
        const uint8_t share = lit ? (dots.dim ? 140 : 255) : (dots.dim ? 45 : 90);
        lv_obj_set_style_bg_color(dotObjects[i], lv_color_mix(textColor(), backgroundColor(), share), LV_PART_MAIN);
    }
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

} // namespace

void update(const State &state, const mode_menu::Modes &pages) {
    lv_obj_t *screen = lv_scr_act();
    const bool onScreen = root != nullptr && lv_obj_get_parent(root) == screen;
    if (!showsControls(state) || lv_disp_get_default()->scr_to_load != nullptr) {
        if (onScreen)
            lv_obj_add_flag(root, LV_OBJ_FLAG_HIDDEN);
        return;
    }
    const Dots dots = home_controls::dots(pages, state);
    if (!onScreen || builtDots != dots.count || builtTheme != eez_flow_get_selected_theme_index())
        build(screen, dots.count);
    lv_obj_clear_flag(root, LV_OBJ_FLAG_HIDDEN);
    lv_obj_move_foreground(root);
    for (const Spec &spec : SPECS) {
        const int index = static_cast<int>(spec.control);
        looks[index] = look(spec.control, state);
        if (buttons[index] != nullptr)
            applyLook(buttons[index], captions[index], looks[index]);
    }
    applyDots(dots);
    drawnDots = dots;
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
    result.dots = result.built ? drawnDots : Dots{0, -1, false};
    result.generatedIconsHidden = objects.profile_select_button != nullptr && objects.settings_button != nullptr &&
                                  lv_obj_has_flag(objects.profile_select_button, LV_OBJ_FLAG_HIDDEN) &&
                                  lv_obj_has_flag(objects.settings_button, LV_OBJ_FLAG_HIDDEN);
    return result;
}

} // namespace home_controls
