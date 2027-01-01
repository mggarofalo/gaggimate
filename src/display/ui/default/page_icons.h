// Made by scripts/svg_icons.py from the SVG files named below. Do not edit: change the script's table, or the
// size where it is defined, and run the script.
// The page icons above each mode page's title (openspec/specs/home-controls): the menu's mode icons, at the
// size of a page that is not shown and, `_shown`, of the one that is.
#ifndef PAGE_ICONS_H
#define PAGE_ICONS_H

#include <lvgl.h>

#ifdef __cplusplus
extern "C" {
#endif

#define PAGE_ICONS_SIZE 24 // pixels, both ways
#define PAGE_ICONS_SIZE_SHOWN 30 // pixels, both ways

extern const lv_img_dsc_t page_icon_grind; // eez-ui/icons/coffee-bean.svg, 24 px
extern const lv_img_dsc_t page_icon_grind_shown; // eez-ui/icons/coffee-bean.svg, 30 px
extern const lv_img_dsc_t page_icon_water; // eez-ui/icons/raindrops.svg, 24 px
extern const lv_img_dsc_t page_icon_water_shown; // eez-ui/icons/raindrops.svg, 30 px
extern const lv_img_dsc_t page_icon_brew; // eez-ui/icons/mug-hot-alt.svg, 24 px
extern const lv_img_dsc_t page_icon_brew_shown; // eez-ui/icons/mug-hot-alt.svg, 30 px
extern const lv_img_dsc_t page_icon_steam; // eez-ui/icons/wind.svg, turned, 24 px
extern const lv_img_dsc_t page_icon_steam_shown; // eez-ui/icons/wind.svg, turned, 30 px

#ifdef __cplusplus
}
#endif

#endif // PAGE_ICONS_H
