#ifndef GX_LIBRARY_MENU_IMGUI_HPP
#define GX_LIBRARY_MENU_IMGUI_HPP

#include "menu/library_menu.h"
#include "xsdk/texture.h"

namespace gx_imgui {

struct MenuSettings {
    int video_filter = 0;   // 0: Nearest, 1: Bilinear
    int scaling = 0;        // 0: Original, 1: Integer, 2: Fit, 3: Stretch
    int aspect = 0;         // 0: Original 4:3, 1: 16:9
    int overscan_percent = 0; // 0..8
    int audio_volume = 100; // 0..100
    bool audio_mute = false;
    int library_sort = 0; // 0: title, 1: system
    bool favorites_only = false;
};

enum class MenuAction {
    None,
    LaunchRequested,
    RescanRequested,
    FavoritesChanged
};

MenuAction draw_library_menu(gx_library_menu* menu,
                             const XsdkTexture* background,
                             const XsdkTexture* selected_cover,
                             MenuSettings* settings,
                             const char* status_text);

} // namespace gx_imgui

#endif
