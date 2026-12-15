#ifndef GX_LIBRARY_MENU_IMGUI_HPP
#define GX_LIBRARY_MENU_IMGUI_HPP

#include "menu/library_menu.h"
#include "xsdk/texture.h"

namespace gx_imgui {

struct MenuSettings {
    int video_filter = 0;
    int scaling = 1;
    int region = 0;
    bool accurate_ym2612 = true;
};

enum class MenuAction {
    None,
    LaunchRequested,
    RescanRequested
};

MenuAction draw_library_menu(gx_library_menu* menu,
                             const XsdkTexture* background,
                             const XsdkTexture* selected_cover,
                             MenuSettings* settings,
                             const char* status_text);

} // namespace gx_imgui

#endif
