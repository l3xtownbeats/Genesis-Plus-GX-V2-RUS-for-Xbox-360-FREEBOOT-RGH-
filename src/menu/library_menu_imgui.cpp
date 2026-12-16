#include "menu/library_menu_imgui.hpp"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>

#include "imgui.h"
#include "core/genesis_plus_gx_host.h"

namespace gx_imgui {
namespace {

constexpr ImGuiWindowFlags ROOT_FLAGS =
    ImGuiWindowFlags_NoDecoration |
    ImGuiWindowFlags_NoMove |
    ImGuiWindowFlags_NoSavedSettings |
    ImGuiWindowFlags_NoBringToFrontOnFocus |
    ImGuiWindowFlags_NoBackground;

const ImVec4 CYAN(0.56f, 0.89f, 1.00f, 1.00f);
const ImVec4 GOLD(1.00f, 0.72f, 0.00f, 1.00f);
const ImVec4 GREEN(0.08f, 0.98f, 0.48f, 1.00f);
const ImVec4 TEXT(0.91f, 0.94f, 1.00f, 1.00f);
const ImVec4 MUTED(0.64f, 0.73f, 0.88f, 1.00f);
const ImVec4 XBOX_GREEN(0.32f, 0.88f, 0.24f, 1.00f);

ImVec2 min_point(const gx_menu_rect& rect)
{
    return ImVec2(rect.x, rect.y);
}

ImVec2 max_point(const gx_menu_rect& rect)
{
    return ImVec2(rect.x + rect.width, rect.y + rect.height);
}

void draw_panel(ImDrawList* draw, const gx_menu_rect& rect, bool strong = false)
{
    const ImVec2 minimum = min_point(rect);
    const ImVec2 maximum = max_point(rect);
    const ImU32 fill = strong ? IM_COL32(8, 22, 60, 217) : IM_COL32(8, 22, 60, 195);
    draw->AddRectFilled(minimum, maximum, fill, 12.0f);
    draw->AddRectFilledMultiColor(
        ImVec2(minimum.x + 2.0f, minimum.y + 2.0f),
        ImVec2(maximum.x - 2.0f, minimum.y + 23.0f),
        IM_COL32(25, 125, 205, 58), IM_COL32(18, 86, 168, 30),
        IM_COL32(12, 46, 105, 12), IM_COL32(22, 96, 180, 24));
    draw->AddLine(ImVec2(minimum.x + 14.0f, minimum.y + 2.0f),
                  ImVec2(maximum.x - 14.0f, minimum.y + 2.0f),
                  IM_COL32(104, 211, 255, 150), 1.2f);
    draw->AddRect(minimum, maximum,
        strong ? IM_COL32(60, 200, 255, 245) : IM_COL32(60, 200, 255, 210),
        12.0f, 0, strong ? 2.4f : 1.6f);
}

void set_cursor(const gx_menu_rect& rect, float x = 0.0f, float y = 0.0f)
{
    ImGui::SetCursorScreenPos(ImVec2(rect.x + x, rect.y + y));
}

void apply_glass_theme()
{
    ImGuiStyle& style = ImGui::GetStyle();
    style.WindowRounding = 12.0f;
    style.ChildRounding = 8.0f;
    style.FrameRounding = 7.0f;
    style.GrabRounding = 7.0f;
    style.WindowPadding = ImVec2(12.0f, 10.0f);
    style.FramePadding = ImVec2(9.0f, 6.0f);
    style.ItemSpacing = ImVec2(6.0f, 4.0f);
    style.WindowBorderSize = 0.0f;
    ImVec4* colors = style.Colors;
    colors[ImGuiCol_WindowBg] = ImVec4(0.015f, 0.035f, 0.11f, 0.0f);
    colors[ImGuiCol_ChildBg] = ImVec4(0.02f, 0.05f, 0.14f, 0.36f);
    colors[ImGuiCol_Text] = TEXT;
    colors[ImGuiCol_TextDisabled] = MUTED;
    colors[ImGuiCol_Button] = ImVec4(0.01f, 0.21f, 0.46f, 0.68f);
    colors[ImGuiCol_ButtonHovered] = ImVec4(0.02f, 0.48f, 0.86f, 0.90f);
    colors[ImGuiCol_ButtonActive] = ImVec4(0.02f, 0.38f, 0.78f, 1.00f);
    colors[ImGuiCol_Header] = ImVec4(0.01f, 0.29f, 0.64f, 0.75f);
    colors[ImGuiCol_HeaderHovered] = ImVec4(0.02f, 0.50f, 0.90f, 0.90f);
    colors[ImGuiCol_HeaderActive] = ImVec4(0.02f, 0.41f, 0.82f, 1.00f);
    colors[ImGuiCol_CheckMark] = GREEN;
}

void draw_cosmic_fallback(ImDrawList* draw, const ImVec2& size)
{
    draw->AddRectFilledMultiColor(ImVec2(0.0f, 0.0f), size,
        IM_COL32(4, 9, 35, 255), IM_COL32(9, 20, 55, 255),
        IM_COL32(3, 6, 23, 255), IM_COL32(5, 9, 31, 255));
    for (int i = 0; i < 110; ++i) {
        const float x = static_cast<float>((i * 197 + 41) % 1280);
        const float y = static_cast<float>((i * 113 + 19) % 720);
        const float radius = (i % 9 == 0) ? 1.8f : 1.0f;
        draw->AddCircleFilled(ImVec2(x, y), radius,
            (i % 4 == 0) ? IM_COL32(91, 195, 255, 225) : IM_COL32(190, 215, 255, 155));
    }
    draw->AddCircleFilled(ImVec2(size.x * 0.53f, size.y * 0.42f),
        size.y * 0.20f, IM_COL32(78, 48, 158, 48), 48);
}

void draw_category(gx_library_menu* menu, gx_library_filter filter,
                   const gx_menu_rect& rect, const char* label)
{
    const bool selected = gx_library_menu_get_filter(menu) == filter;
    ImGui::SetCursorScreenPos(min_point(rect));
    if (selected)
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.02f, 0.45f, 0.88f, 0.98f));
    if (ImGui::Button(label, ImVec2(rect.width, rect.height)))
        gx_library_menu_set_filter(menu, filter);
    if (selected)
        ImGui::PopStyleColor();
}

bool draw_core_option_combo(const char* label, const char* key)
{
    for (size_t i = 0; i < gx_gpgx_core_option_count(); ++i) {
        const gx_core_option* option = gx_gpgx_core_option_at(i);
        if (option == nullptr || std::strcmp(option->key, key) != 0 ||
            option->value_count == 0U ||
            option->selected_index >= option->value_count)
            continue;

        bool changed = false;
        if (ImGui::BeginCombo(label, option->values[option->selected_index])) {
            for (size_t value = 0; value < option->value_count; ++value) {
                const bool selected = value == option->selected_index;
                if (ImGui::Selectable(option->values[value], selected))
                    changed = gx_gpgx_core_option_select(i, value);
                if (selected)
                    ImGui::SetItemDefaultFocus();
            }
            ImGui::EndCombo();
        }
        return changed;
    }
    ImGui::TextDisabled("%s: НЕ ПОДДЕРЖИВАЕТСЯ CORE", label);
    return false;
}

} // namespace

MenuAction draw_library_menu(gx_library_menu* menu,
                             const XsdkTexture* background,
                             const XsdkTexture* selected_cover,
                             MenuSettings* settings,
                             const char* status_text)
{
    if (menu == nullptr || settings == nullptr)
        return MenuAction::None;

    if (settings->library_sort < 0 ||
        settings->library_sort >= static_cast<int>(GX_LIBRARY_SORT_COUNT))
        settings->library_sort = static_cast<int>(GX_LIBRARY_SORT_TITLE);
    (void)gx_library_menu_set_sort(menu,
        static_cast<gx_library_sort>(settings->library_sort));
    (void)gx_library_menu_set_favorites_only(menu, settings->favorites_only);

    apply_glass_theme();

    const ImVec2 display = ImGui::GetIO().DisplaySize;
    gx_main_menu_layout layout{};
    if (!gx_main_menu_layout_compute(display.x, display.y, 0.0f, 0.0f,
                                     &layout))
        return MenuAction::None;

    ImGui::SetNextWindowPos(ImVec2(0.0f, 0.0f), ImGuiCond_Always);
    ImGui::SetNextWindowSize(display, ImGuiCond_Always);
    ImGui::Begin("##genesis_root", nullptr, ROOT_FLAGS);
    ImDrawList* draw = ImGui::GetWindowDrawList();

    if (background != nullptr)
        draw->AddImage((ImTextureID)(intptr_t)background, ImVec2(0.0f, 0.0f), display);
    else
        draw_cosmic_fallback(draw, display);
    draw->AddRectFilled(ImVec2(0.0f, 0.0f), display, IM_COL32(0, 5, 20, 62));

    draw_panel(draw, layout.library_panel, true);
    draw_panel(draw, layout.selected_game_panel, true);
    draw_panel(draw, layout.controller_hints, true);

    const float ui_scale = layout.canvas.height / 720.0f;
    const ImVec2 brand_origin(layout.brand.x, layout.brand.y);
    draw->AddText(nullptr, 32.0f * ui_scale,
        ImVec2(brand_origin.x, brand_origin.y + 17.0f * ui_scale),
        IM_COL32(243, 249, 255, 255), "GENESIS");
    draw->AddText(nullptr, 25.0f * ui_scale,
        ImVec2(brand_origin.x + 148.0f * ui_scale,
               brand_origin.y + 24.0f * ui_scale),
        IM_COL32(143, 227, 255, 255), "PLUS GX");
    draw->AddText(nullptr, 23.0f * ui_scale,
        ImVec2(brand_origin.x + 267.0f * ui_scale,
               brand_origin.y + 25.0f * ui_scale),
        IM_COL32(255, 184, 0, 255), "PRO");
    draw->AddLine(ImVec2(brand_origin.x, brand_origin.y + 66.0f * ui_scale),
                  ImVec2(brand_origin.x + 331.0f * ui_scale,
                         brand_origin.y + 66.0f * ui_scale),
                  IM_COL32(60, 200, 255, 115), 1.0f * ui_scale);

    const ImVec2 logos_origin(layout.platform_logos.x, layout.platform_logos.y);
    draw->AddText(nullptr, 30.0f * ui_scale,
        ImVec2(logos_origin.x, logos_origin.y + 2.0f * ui_scale),
        IM_COL32(46, 143, 231, 255), "SEGA");
    draw->AddLine(ImVec2(logos_origin.x + 137.0f * ui_scale,
                         logos_origin.y + 3.0f * ui_scale),
                  ImVec2(logos_origin.x + 137.0f * ui_scale,
                         logos_origin.y + 38.0f * ui_scale),
                  IM_COL32(158, 205, 235, 170), 1.0f * ui_scale);
    const ImVec2 xbox_center(logos_origin.x + 177.0f * ui_scale,
                             logos_origin.y + 20.0f * ui_scale);
    draw->AddCircle(xbox_center, 15.0f * ui_scale,
                    IM_COL32(120, 205, 117, 255), 32, 2.0f * ui_scale);
    draw->AddLine(ImVec2(xbox_center.x - 8.0f * ui_scale,
                         xbox_center.y - 7.0f * ui_scale),
                  ImVec2(xbox_center.x + 8.0f * ui_scale,
                         xbox_center.y + 7.0f * ui_scale),
                  IM_COL32(120, 205, 117, 255), 2.0f * ui_scale);
    draw->AddLine(ImVec2(xbox_center.x + 8.0f * ui_scale,
                         xbox_center.y - 7.0f * ui_scale),
                  ImVec2(xbox_center.x - 8.0f * ui_scale,
                         xbox_center.y + 7.0f * ui_scale),
                  IM_COL32(120, 205, 117, 255), 2.0f * ui_scale);
    draw->AddText(nullptr, 25.0f * ui_scale,
        ImVec2(logos_origin.x + 198.0f * ui_scale,
               logos_origin.y + 7.0f * ui_scale),
        IM_COL32(236, 245, 255, 255), "XBOX 360");

    draw->AddText(nullptr, 24.0f * ui_scale,
        ImVec2(layout.library_panel.x + 82.0f * ui_scale,
               layout.library_panel.y + 15.0f * ui_scale),
        IM_COL32(143, 227, 255, 255), "БИБЛИОТЕКА ИГР");
    set_cursor(layout.library_panel, 20.0f, 16.0f);
    const ImVec2 dpad_center(layout.library_panel.x + 38.0f,
                             layout.library_panel.y + 28.0f);
    draw->AddRect(ImVec2(dpad_center.x - 5.0f, dpad_center.y - 15.0f),
                  ImVec2(dpad_center.x + 5.0f, dpad_center.y + 15.0f),
                  IM_COL32(72, 198, 255, 235), 2.0f, 0, 1.5f);
    draw->AddRect(ImVec2(dpad_center.x - 15.0f, dpad_center.y - 5.0f),
                  ImVec2(dpad_center.x + 15.0f, dpad_center.y + 5.0f),
                  IM_COL32(72, 198, 255, 235), 2.0f, 0, 1.5f);
    ImGui::SetCursorScreenPos(ImVec2(layout.library_panel.x + 82.0f,
                                     layout.library_panel.y + 16.0f));
    ImGui::TextColored(CYAN, "БИБЛИОТЕКА ИГР");

    const gx_menu_rect categories[] = {
        { layout.library_categories.x, layout.library_categories.y,
          layout.library_categories.width * 0.18f, layout.library_categories.height },
        { layout.library_categories.x + layout.library_categories.width * 0.20f,
          layout.library_categories.y, layout.library_categories.width * 0.15f,
          layout.library_categories.height },
        { layout.library_categories.x + layout.library_categories.width * 0.37f,
          layout.library_categories.y, layout.library_categories.width * 0.15f,
          layout.library_categories.height },
        { layout.library_categories.x + layout.library_categories.width * 0.54f,
          layout.library_categories.y, layout.library_categories.width * 0.15f,
          layout.library_categories.height },
        { layout.library_categories.x + layout.library_categories.width * 0.71f,
          layout.library_categories.y, layout.library_categories.width * 0.25f,
          layout.library_categories.height }
    };
    draw_category(menu, GX_LIBRARY_FILTER_ALL, categories[0], "ВСЕ");
    draw_category(menu, GX_LIBRARY_FILTER_MEGA_DRIVE, categories[1], "MD");
    draw_category(menu, GX_LIBRARY_FILTER_MASTER_SYSTEM, categories[2], "SMS");
    draw_category(menu, GX_LIBRARY_FILTER_GAME_GEAR, categories[3], "GG");
    draw_category(menu, GX_LIBRARY_FILTER_SG1000, categories[4], "SG-1000");

    MenuAction action = MenuAction::None;
    ImGui::SetCursorScreenPos(min_point(layout.library_list));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
    ImGui::BeginChild("##genesis_rom_list",
        ImVec2(layout.library_list.width, layout.library_list.height), false);
    const size_t visible_count = gx_library_menu_visible_count(menu);
    for (size_t i = 0; i < visible_count; ++i) {
        const gx_library_game* game = gx_library_menu_get_visible_game(menu, i);
        if (game == nullptr)
            continue;
        const bool selected = i == menu->selected_visible_index;
        ImGui::PushID(static_cast<int>(i));
        if (selected)
            ImGui::PushStyleColor(ImGuiCol_Header, ImVec4(0.02f, 0.40f, 0.80f, 0.82f));
        const bool activated = ImGui::Selectable("##rom_row", selected,
            ImGuiSelectableFlags_SelectOnNav, ImVec2(layout.library_list.width, 43.0f));
        const ImVec2 row_min = ImGui::GetItemRectMin();
        const ImVec2 row_max = ImGui::GetItemRectMax();
        ImDrawList* row_draw = ImGui::GetWindowDrawList();
        const char* system_tag = "—";
        switch (game->system) {
        case GX_LIBRARY_SYSTEM_MEGA_DRIVE: system_tag = "MD"; break;
        case GX_LIBRARY_SYSTEM_MASTER_SYSTEM: system_tag = "SMS"; break;
        case GX_LIBRARY_SYSTEM_GAME_GEAR: system_tag = "GG"; break;
        case GX_LIBRARY_SYSTEM_SG1000: system_tag = "SG-1000"; break;
        case GX_LIBRARY_SYSTEM_UNKNOWN:
        default: system_tag = "?"; break;
        }
        if (selected) {
            const float pulse = 0.70f + 0.30f * static_cast<float>(
                0.5 + 0.5 * std::sin(ImGui::GetTime() * 2.8));
            row_draw->AddRect(row_min, row_max, IM_COL32(22, 192, 255,
                static_cast<int>(220.0f * pulse)), 7.0f, 0, 2.0f);
            row_draw->AddTriangleFilled(
                ImVec2(row_min.x + 14.0f, row_min.y + 13.0f),
                ImVec2(row_min.x + 14.0f, row_min.y + 29.0f),
                ImVec2(row_min.x + 28.0f, row_min.y + 21.0f),
                IM_COL32(255, 185, 35, 255));
        }
        row_draw->PushClipRect(ImVec2(row_min.x + 61.0f, row_min.y + 2.0f),
                               ImVec2(row_max.x - 54.0f, row_max.y - 2.0f), true);
        row_draw->AddText(nullptr, 21.0f * ui_scale,
            ImVec2(row_min.x + 63.0f * ui_scale, row_min.y + 10.0f * ui_scale),
            selected ? IM_COL32(255, 255, 255, 255) : IM_COL32(204, 216, 239, 235),
            game->title != nullptr ? game->title : "(untitled)");
        row_draw->PopClipRect();
        const ImVec2 tag_size = ImGui::CalcTextSize(system_tag);
        row_draw->AddText(ImVec2(row_max.x - tag_size.x - 12.0f, row_min.y + 8.0f),
                          IM_COL32(55, 190, 255, 255), system_tag);
        if (activated) {
            menu->selected_visible_index = i;
            action = MenuAction::LaunchRequested;
        }
        if (ImGui::IsItemFocused())
            menu->selected_visible_index = i;
        ImGui::PopID();
        if (selected)
            ImGui::PopStyleColor();
    }
    if (visible_count == 0U) {
        ImGui::TextColored(MUTED, "Нет игр в этой категории.");
        ImGui::TextWrapped("Поместите ROM-файлы в game:/roms.");
    }
    ImGui::EndChild();
    ImGui::PopStyleVar();

    set_cursor(layout.library_panel, 16.0f, layout.library_panel.height - 31.0f);
    ImGui::TextColored(CYAN, "ИГР: %u", static_cast<unsigned>(visible_count));
    ImGui::SameLine();
    if (ImGui::SmallButton(settings->favorites_only
            ? "★ ИЗБРАННОЕ" : "☆ ВСЕ ИГРЫ")) {
        settings->favorites_only = !settings->favorites_only;
        (void)gx_library_menu_set_favorites_only(menu, settings->favorites_only);
    }
    ImGui::SameLine();
    static const char* const sort_labels[] = { "НАЗВАНИЕ", "СИСТЕМА" };
    ImGui::SetNextItemWidth(106.0f);
    if (ImGui::BeginCombo("##genesis_library_sort",
                          gx_library_sort_label(gx_library_menu_get_sort(menu)))) {
        for (int sort = 0; sort < static_cast<int>(GX_LIBRARY_SORT_COUNT); ++sort) {
            const bool selected =
                settings->library_sort == sort;
            if (ImGui::Selectable(sort_labels[sort], selected)) {
                settings->library_sort = sort;
                (void)gx_library_menu_set_sort(menu,
                    static_cast<gx_library_sort>(sort));
            }
            if (selected)
                ImGui::SetItemDefaultFocus();
        }
        ImGui::EndCombo();
    }
    ImGui::SameLine();
    if (ImGui::SmallButton("СКАНИРОВАТЬ"))
        action = MenuAction::RescanRequested;

    const gx_library_game* selected_game = gx_library_menu_selected_game(menu);
    draw_panel(draw, layout.selected_game_cover);
    draw->AddText(nullptr, 24.0f * ui_scale,
        ImVec2(layout.selected_game_panel.x + 18.0f * ui_scale,
               layout.selected_game_panel.y + 14.0f * ui_scale),
        IM_COL32(143, 227, 255, 255), "ВЫБРАНО");
    if (selected_game != nullptr && selected_cover != nullptr) {
        const ImVec2 cover_min(layout.selected_game_cover.x + 4.0f,
                               layout.selected_game_cover.y + 4.0f);
        const ImVec2 cover_max(layout.selected_game_cover.x +
                               layout.selected_game_cover.width - 4.0f,
                               layout.selected_game_cover.y +
                               layout.selected_game_cover.height - 4.0f);
        draw->AddImage((ImTextureID)(intptr_t)selected_cover, cover_min, cover_max);
        draw->AddRect(min_point(layout.selected_game_cover),
                      max_point(layout.selected_game_cover),
                      IM_COL32(55, 180, 255, 235), 4.0f, 0, 1.5f);
    } else {
        set_cursor(layout.selected_game_cover, 10.0f, 10.0f);
        ImGui::TextDisabled(selected_game != nullptr
            ? "ОБЛОЖКА НЕ НАЙДЕНА"
            : "ОБЛОЖКА НЕ ВЫБРАНА");
        if (selected_game != nullptr)
            ImGui::TextDisabled("game:/covers/<CRC32>.dds");
    }

    if (selected_game != nullptr) {
        set_cursor(layout.selected_game_title, 0.0f, 0.0f);
        ImGui::Text("%s", gx_library_metadata_or_unknown(selected_game->title));
        set_cursor(layout.selected_game_metadata, 0.0f, 0.0f);
        ImGui::TextColored(MUTED, "СИСТЕМА");
        ImGui::SameLine(layout.selected_game_metadata.x + 118.0f);
        ImGui::Text("%s", gx_library_system_label(selected_game->system));
        ImGui::TextColored(MUTED, "РЕГИОН");
        ImGui::SameLine(layout.selected_game_metadata.x + 118.0f);
        ImGui::Text("%s", gx_library_metadata_or_unknown(selected_game->region));
        ImGui::TextColored(MUTED, "РЕВИЗИЯ");
        ImGui::SameLine(layout.selected_game_metadata.x + 118.0f);
        ImGui::Text("%s", gx_library_metadata_or_unknown(selected_game->revision));
        ImGui::TextColored(MUTED, "CRC32");
        ImGui::SameLine(layout.selected_game_metadata.x + 118.0f);
        ImGui::Text("%s", gx_library_metadata_or_unknown(selected_game->crc32));
        set_cursor(layout.launch_status, 0.0f, 0.0f);
        const char* launch = gx_library_launch_status_label(selected_game->launch_state);
        const bool ready = selected_game->launch_state == GX_LIBRARY_LAUNCH_READY;
        ImGui::TextColored(ready ? GREEN : GOLD, "●  %s", launch);
        ImGui::SameLine();
        if (ImGui::SmallButton(selected_game->favorite
                ? "★ ИЗБРАННОЕ" : "☆ В ИЗБРАННОЕ")) {
            if (gx_library_menu_toggle_selected_favorite(menu))
                action = MenuAction::FavoritesChanged;
        }
    }

    set_cursor(layout.quick_settings, 0.0f, 0.0f);
    ImGui::Separator();
    ImGui::TextColored(CYAN, "БЫСТРЫЕ НАСТРОЙКИ");
    static const char* const filters[] = { "NEAREST", "BILINEAR" };
    static const char* const scales[] = {
        "ORIGINAL", "INTEGER", "FIT", "STRETCH"
    };
    static const char* const aspects[] = { "4:3", "16:9" };
    settings->video_filter = settings->video_filter < 0 || settings->video_filter > 1
        ? 0 : settings->video_filter;
    settings->scaling = settings->scaling < 0 || settings->scaling > 3
        ? 0 : settings->scaling;
    settings->aspect = settings->aspect < 0 || settings->aspect > 1
        ? 0 : settings->aspect;
    if (settings->overscan_percent < 0 || settings->overscan_percent > 8)
        settings->overscan_percent = 0;
    ImGui::SetNextItemWidth(145.0f);
    ImGui::Combo("Фильтр", &settings->video_filter, filters, 2);
    ImGui::SameLine();
    ImGui::SetNextItemWidth(145.0f);
    ImGui::Combo("Масштаб", &settings->scaling, scales, 4);
    ImGui::SetNextItemWidth(100.0f);
    ImGui::Combo("Экран", &settings->aspect, aspects, 2);
    ImGui::SameLine();
    ImGui::SetNextItemWidth(180.0f);
    ImGui::SliderInt("Overscan %", &settings->overscan_percent, 0, 8);
    ImGui::SetNextItemWidth(205.0f);
    draw_core_option_combo("Регион", "genesis_plus_gx_region_detect");
    ImGui::SetNextItemWidth(205.0f);
    draw_core_option_combo("YM2612 / FM", "genesis_plus_gx_ym2612");
    ImGui::TextDisabled("CRT / SCANLINES: НЕТ ПОДКЛЮЧЁННОГО XENOS PASS.");

    /* Status details belong in diagnostics; the approved layout keeps
       this card free of debug prose and reserves the bottom strip for input hints. */
    (void)status_text;

    const float hint_cy = layout.controller_hints.y + layout.controller_hints.height * 0.5f;
    float hint_x = layout.controller_hints.x + 24.0f;
    const float badge_radius = 12.0f;
    auto draw_circle_hint = [&](const char* key, const char* label, ImU32 color) {
        const ImVec2 key_size = ImGui::CalcTextSize(key);
        const ImVec2 label_size = ImGui::CalcTextSize(label);
        const ImVec2 center(hint_x + badge_radius, hint_cy);
        draw->AddCircleFilled(center, badge_radius, color, 24);
        draw->AddCircle(center, badge_radius, IM_COL32(210, 235, 255, 185), 24, 1.0f);
        draw->AddText(ImVec2(center.x - key_size.x * 0.5f,
                             center.y - key_size.y * 0.5f),
                      IM_COL32(255, 255, 255, 255), key);
        hint_x += badge_radius * 2.0f + 8.0f;
        draw->AddText(ImVec2(hint_x, hint_cy - label_size.y * 0.5f),
                      IM_COL32(225, 235, 250, 245), label);
        hint_x += label_size.x + 34.0f;
    };
    auto draw_pill_hint = [&](const char* key, ImU32 color) {
        const ImVec2 text_size = ImGui::CalcTextSize(key);
        const float width = text_size.x + 16.0f;
        const ImVec2 minimum(hint_x, hint_cy - 11.0f);
        const ImVec2 maximum(hint_x + width, hint_cy + 11.0f);
        draw->AddRectFilled(minimum, maximum, color, 6.0f);
        draw->AddRect(minimum, maximum, IM_COL32(200, 225, 255, 155), 6.0f, 0, 1.0f);
        draw->AddText(ImVec2(minimum.x + 8.0f, hint_cy - text_size.y * 0.5f),
                      IM_COL32(255, 255, 255, 255), key);
        hint_x += width + 5.0f;
    };

    draw_circle_hint("A", "Запуск", IM_COL32(28, 166, 77, 255));
    draw_circle_hint("B", "Назад", IM_COL32(190, 46, 54, 255));
    draw_pill_hint("LS", IM_COL32(68, 92, 126, 255));
    const ImVec2 nav_size = ImGui::CalcTextSize("Навигация");
    draw->AddText(ImVec2(hint_x + 3.0f, hint_cy - nav_size.y * 0.5f),
                  IM_COL32(225, 235, 250, 245), "Навигация");
    hint_x += nav_size.x + 33.0f;

    draw_pill_hint("L3", IM_COL32(44, 74, 115, 255));
    draw_pill_hint("R3", IM_COL32(44, 74, 115, 255));
    const ImVec2 overlay_size = ImGui::CalcTextSize("Меню в игре");
    draw->AddText(ImVec2(hint_x + 3.0f, hint_cy - overlay_size.y * 0.5f),
                  IM_COL32(225, 235, 250, 245), "Меню в игре");
    hint_x += overlay_size.x + 32.0f;

    draw_pill_hint("LB", IM_COL32(44, 74, 115, 255));
    draw_pill_hint("RB", IM_COL32(44, 74, 115, 255));
    const ImVec2 filter_size = ImGui::CalcTextSize("Фильтр");
    draw->AddText(ImVec2(hint_x + 3.0f, hint_cy - filter_size.y * 0.5f),
                  IM_COL32(225, 235, 250, 245), "Фильтр");
    ImGui::End();
    return action;
}

} // namespace gx_imgui
