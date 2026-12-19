#include "ui_theme.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

#ifdef _WIN32
#include <windows.h>
#endif

namespace UiColors {
ImVec4 Success;
ImVec4 Danger;
ImVec4 Warning;
ImVec4 Info;
ImVec4 Muted;
ImVec4 Heading;
ImVec4 Subheading;
ImVec4 SectionSeparator;
ImVec4 Accent;
ImVec4 AccentHover;
ImVec4 TextOnAccent;
ImVec4 InfoAuthor;
ImVec4 InfoContributor;
ImVec4 PanelBg;
ImVec4 ElevatedBg;
ImVec4 Border;
ImVec4 BorderStrong;
ImVec4 Divider;
ImVec4 TableStripe;
ImVec4 TableHeaderBg;
ImVec4 TableHeaderText;
ImVec4 TableRowBg;
ImVec4 TableRowHover;
ImVec4 FocusRing;
ImVec4 AccentText;
ImVec4 AccentSoft;
ImVec4 TableHighlight;
ImVec4 TableGroupBg;
ImVec4 TabText;
ImVec4 TabTextSelected;
ImVec4 TabSelectedBg;
ImVec4 TabSheetBg;
ImVec4 AppBarBg;
ImVec4 DangerText;
}

namespace {

const int kPaletteCount = static_cast<int>(
    sizeof(kUiPaletteDefinitions) / sizeof(kUiPaletteDefinitions[0]));
const float kTypographyScale[] = {0.90f, 1.0f, 1.12f};
float g_dimension_scale = 1.0f;
ImVec4 g_row_hover;
ImVec4 g_danger;
ImVec4 g_danger_bg[3];
ImVec4 g_secondary_bg[3];
bool g_light_mode = false;

float LinearChannel(float value)
{
    return value <= 0.04045f
        ? value / 12.92f
        : std::pow((value + 0.055f) / 1.055f, 2.4f);
}

float RelativeLuminance(const ImVec4& color)
{
    return 0.2126f * LinearChannel(color.x)
        + 0.7152f * LinearChannel(color.y)
        + 0.0722f * LinearChannel(color.z);
}

float ContrastRatio(const ImVec4& first, const ImVec4& second)
{
    const float first_luminance = RelativeLuminance(first);
    const float second_luminance = RelativeLuminance(second);
    const float lighter = std::max(first_luminance, second_luminance);
    const float darker = std::min(first_luminance, second_luminance);
    return (lighter + 0.05f) / (darker + 0.05f);
}

ImVec4 BestTextColor(const ImVec4& background)
{
    const ImVec4 black(0.0f, 0.0f, 0.0f, 1.0f);
    const ImVec4 white(1.0f, 1.0f, 1.0f, 1.0f);
    return ContrastRatio(black, background) >= ContrastRatio(white, background)
        ? black : white;
}

ImVec4 EnsureContrast(ImVec4 foreground, const ImVec4& background, float minimum)
{
    foreground.w = 1.0f;
    if (ContrastRatio(foreground, background) >= minimum) {
        return foreground;
    }

    const ImVec4 target = BestTextColor(background);
    float low = 0.0f;
    float high = 1.0f;
    for (int iteration = 0; iteration < 20; ++iteration) {
        const float amount = (low + high) * 0.5f;
        const ImVec4 candidate(
            foreground.x + (target.x - foreground.x) * amount,
            foreground.y + (target.y - foreground.y) * amount,
            foreground.z + (target.z - foreground.z) * amount,
            1.0f);
        if (ContrastRatio(candidate, background) >= minimum) {
            high = amount;
        } else {
            low = amount;
        }
    }
    foreground.x += (target.x - foreground.x) * high;
    foreground.y += (target.y - foreground.y) * high;
    foreground.z += (target.z - foreground.z) * high;
    return foreground;
}

ImVec4 ReadToken(const char* value)
{
    return UiTheme::ColorFromHex(value);
}

}

namespace UiTheme {

int PaletteCount()
{
    return kPaletteCount;
}

const UiPaletteDefinition& PaletteAt(int index)
{
    const int safe_index = std::max(0, std::min(index, kPaletteCount - 1));
    return kUiPaletteDefinitions[safe_index];
}

bool PaletteSupportsTheme(int index, bool light)
{
    const UiPaletteDefinition& palette = PaletteAt(index);
    return light ? palette.light != nullptr : palette.dark != nullptr;
}

const char* PaletteName(int index, bool light)
{
    const UiPaletteDefinition& palette = PaletteAt(index);
    const char* mode_name = light ? palette.light_name : palette.dark_name;
    return mode_name ? mode_name : palette.name;
}

int DefaultPalette()
{
    return kDefaultPaletteIndex;
}

const UiPaletteVariant& VariantAt(int index, bool light)
{
    const UiPaletteDefinition& palette = PaletteAt(index);
    if (light && palette.light) {
        return *palette.light;
    }
    if (!light && palette.dark) {
        return *palette.dark;
    }
    const UiPaletteDefinition& base = PaletteAt(DefaultPalette());
    return light ? *base.light : *base.dark;
}

bool SystemPrefersLightTheme()
{
#ifdef _WIN32
    static const bool prefers_light = []() {
        DWORD value = 1;
        DWORD size = sizeof(value);
        const LSTATUS status = RegGetValueA(
            HKEY_CURRENT_USER,
            "Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
            "AppsUseLightTheme",
            RRF_RT_REG_DWORD,
            nullptr,
            &value,
            &size);
        return status == ERROR_SUCCESS ? value != 0 : true;
    }();
    return prefers_light;
#else
    return true;
#endif
}

ImVec4 ColorFromHex(const char* hex)
{
    unsigned int red = 0;
    unsigned int green = 0;
    unsigned int blue = 0;
    if (!hex || std::strlen(hex) != 7 || hex[0] != '#'
        || std::sscanf(hex + 1, "%2x%2x%2x", &red, &green, &blue) != 3) {
        return ImVec4(0.0f, 0.0f, 0.0f, 1.0f);
    }
    return ImVec4(red / 255.0f, green / 255.0f, blue / 255.0f, 1.0f);
}

ImVec4 Mix(const ImVec4& from, const ImVec4& to, float amount)
{
    const float t = std::max(0.0f, std::min(amount, 1.0f));
    return ImVec4(
        from.x + (to.x - from.x) * t,
        from.y + (to.y - from.y) * t,
        from.z + (to.z - from.z) * t,
        1.0f);
}

bool IsLightMode()
{
    return g_light_mode;
}

static void ApplyMetrics(ImGuiStyle& style, float scale)
{
    style.WindowPadding = ImVec2(20.0f * scale, 16.0f * scale);
    style.FramePadding = ImVec2(10.0f * scale, 7.0f * scale);
    style.ItemSpacing = ImVec2(10.0f * scale, 9.0f * scale);
    style.ItemInnerSpacing = ImVec2(8.0f * scale, 6.0f * scale);
    style.CellPadding = ImVec2(10.0f * scale, 7.0f * scale);
    style.IndentSpacing = 22.0f * scale;
    style.ScrollbarSize = 14.0f * scale;
    style.GrabMinSize = 12.0f * scale;
}

void ConfigureBaseStyle()
{
    ImGuiStyle& style = ImGui::GetStyle();
    ApplyMetrics(style, 1.0f);
    style.WindowRounding = 0.0f;
    style.ChildRounding = 10.0f;
    style.FrameRounding = 6.0f;
    style.PopupRounding = 8.0f;
    style.GrabRounding = 6.0f;
    style.ScrollbarRounding = 8.0f;
    style.TabRounding = 6.0f;
    style.WindowBorderSize = 0.0f;
    style.ChildBorderSize = 1.0f;
    style.FrameBorderSize = 1.0f;
    style.PopupBorderSize = 1.0f;
    style.TabBorderSize = 0.0f;
    style.TabBarBorderSize = 0.0f;
    style.TabBarOverlineSize = 0.0f;
    style.SeparatorTextBorderSize = 1.0f;
    style.SelectableTextAlign = ImVec2(0.0f, 0.5f);
    style.WindowTitleAlign = ImVec2(0.0f, 0.5f);
}

void Apply(const AppearanceState& state)
{
    ImGuiStyle& style = ImGui::GetStyle();
    const int font_index = state.text_size >= 0 && state.text_size < 3
        ? state.text_size : 1;
    g_dimension_scale = kTypographyScale[font_index];
    style.FontScaleMain = g_dimension_scale;
    ApplyMetrics(style, g_dimension_scale);

    const bool light = state.mode == 1;
    g_light_mode = light;
    const UiPaletteVariant& palette = VariantAt(state.palette_id, light);
    const ImVec4 app_background = ReadToken(palette.background.app);
    const ImVec4 surface = ReadToken(palette.background.surface);
    const ImVec4 elevated = ReadToken(palette.background.elevated);
    const ImVec4 hover_bg = ReadToken(palette.background.hover);
    const ImVec4 selected_bg = ReadToken(palette.background.selected);
    ImVec4 title = ReadToken(palette.text.title);
    ImVec4 primary = ReadToken(palette.text.primary);
    ImVec4 secondary = ReadToken(palette.text.secondary);
    ImVec4 muted = ReadToken(palette.text.muted);
    ImVec4 text_on_accent = ReadToken(palette.text.on_accent);
    ImVec4 success = ReadToken(palette.status.success);
    ImVec4 warning = ReadToken(palette.status.warning);
    ImVec4 danger = ReadToken(palette.status.danger);
    ImVec4 info = ReadToken(palette.status.info);
    ImVec4 border = ReadToken(palette.border);
    ImVec4 border_strong = ReadToken(palette.border_strong);
    ImVec4 table_border = ReadToken(palette.table.border);
    ImVec4 divider = ReadToken(palette.divider);
    ImVec4 focus_ring = ReadToken(palette.focus_ring);
    const ImVec4 accent = ReadToken(palette.accent);
    const ImVec4 accent_hover = ReadToken(palette.accent_hover);
    const ImVec4 row_bg = ReadToken(palette.table.row_bg);
    const ImVec4 row_alt_bg = ReadToken(palette.table.row_alt_bg);
    const ImVec4 header_bg = ReadToken(palette.table.header_bg);

    const ImVec4 row_hover = Mix(row_bg, accent, light ? 0.10f : 0.16f);
    const ImVec4 tab_sheet_bg = Mix(app_background, surface, 0.5f);
    const ImVec4 tab_selected_bg = tab_sheet_bg;
    const ImVec4 accent_soft = Mix(surface, accent, light ? 0.10f : 0.16f);
    const float text_minimum = state.high_contrast ? 7.0f : 4.5f;
    const float status_minimum = state.high_contrast ? 7.0f : 4.5f;

    title = EnsureContrast(title, surface, text_minimum);
    primary = EnsureContrast(primary, surface, text_minimum);
    primary = EnsureContrast(primary, elevated, 4.5f);
    secondary = EnsureContrast(secondary, surface, text_minimum);
    muted = EnsureContrast(muted, surface, state.high_contrast ? 7.0f : 4.5f);
    text_on_accent = EnsureContrast(text_on_accent, accent, 4.5f);
    success = EnsureContrast(success, surface, status_minimum);
    warning = EnsureContrast(warning, surface, status_minimum);
    danger = EnsureContrast(danger, surface, status_minimum);
    info = EnsureContrast(info, surface, status_minimum);
    ImVec4 accent_text = EnsureContrast(accent, surface, 4.5f);
    accent_text = EnsureContrast(accent_text, app_background, 3.0f);
    ImVec4 tab_text = EnsureContrast(secondary, app_background, text_minimum);
    ImVec4 tab_text_selected = EnsureContrast(title, tab_selected_bg, text_minimum);

    if (state.high_contrast) {
        border = primary;
        border_strong = primary;
        table_border = primary;
        divider = secondary;
        focus_ring = primary;
    } else {
        border = EnsureContrast(border, app_background, 1.35f);
        border = EnsureContrast(border, surface, 1.35f);
        border_strong = EnsureContrast(border_strong, surface, 2.2f);
        table_border = EnsureContrast(table_border, row_bg, 1.45f);
        table_border = EnsureContrast(table_border, row_hover, 1.35f);
        divider = EnsureContrast(divider, surface, 1.2f);
        focus_ring = EnsureContrast(focus_ring, surface, 3.0f);
    }

    g_secondary_bg[0] = Mix(surface, primary, light ? 0.05f : 0.08f);
    g_secondary_bg[1] = Mix(surface, primary, light ? 0.10f : 0.14f);
    g_secondary_bg[2] = Mix(surface, primary, light ? 0.15f : 0.20f);
    g_danger_bg[0] = Mix(surface, danger, light ? 0.10f : 0.16f);
    g_danger_bg[1] = Mix(surface, danger, light ? 0.18f : 0.26f);
    g_danger_bg[2] = Mix(surface, danger, light ? 0.26f : 0.34f);
    const ImVec4 danger_text = EnsureContrast(danger, g_danger_bg[1], 4.5f);

    ImVec4* colors = style.Colors;
    colors[ImGuiCol_Text] = primary;
    colors[ImGuiCol_TextDisabled] = muted;
    colors[ImGuiCol_TextSelectedBg] = ImVec4(accent.x, accent.y, accent.z, 0.35f);
    colors[ImGuiCol_WindowBg] = app_background;
    colors[ImGuiCol_ChildBg] = ImVec4(0.0f, 0.0f, 0.0f, 0.0f);
    colors[ImGuiCol_PopupBg] = light ? surface : elevated;
    colors[ImGuiCol_Border] = border_strong;
    colors[ImGuiCol_BorderShadow] = ImVec4(0.0f, 0.0f, 0.0f, 0.0f);
    colors[ImGuiCol_FrameBg] = elevated;
    colors[ImGuiCol_FrameBgHovered] = Mix(elevated, accent, light ? 0.06f : 0.10f);
    colors[ImGuiCol_FrameBgActive] = Mix(elevated, accent, light ? 0.10f : 0.16f);
    colors[ImGuiCol_TitleBg] = surface;
    colors[ImGuiCol_TitleBgActive] = surface;
    colors[ImGuiCol_TitleBgCollapsed] = surface;
    colors[ImGuiCol_MenuBarBg] = surface;
    colors[ImGuiCol_ScrollbarBg] = ImVec4(0.0f, 0.0f, 0.0f, 0.0f);
    colors[ImGuiCol_ScrollbarGrab] = Mix(app_background, primary, light ? 0.22f : 0.25f);
    colors[ImGuiCol_ScrollbarGrabHovered] = Mix(app_background, primary, light ? 0.35f : 0.38f);
    colors[ImGuiCol_ScrollbarGrabActive] = accent;
    colors[ImGuiCol_CheckMark] = accent_text;
    colors[ImGuiCol_SliderGrab] = accent;
    colors[ImGuiCol_SliderGrabActive] = accent_hover;
    colors[ImGuiCol_InputTextCursor] = primary;
    colors[ImGuiCol_Button] = g_secondary_bg[0];
    colors[ImGuiCol_ButtonHovered] = g_secondary_bg[1];
    colors[ImGuiCol_ButtonActive] = g_secondary_bg[2];
    colors[ImGuiCol_Header] = Mix(light ? surface : elevated, accent, light ? 0.14f : 0.22f);
    colors[ImGuiCol_HeaderHovered] = Mix(light ? surface : elevated, accent, light ? 0.08f : 0.12f);
    colors[ImGuiCol_HeaderActive] = Mix(light ? surface : elevated, accent, light ? 0.18f : 0.26f);
    colors[ImGuiCol_Separator] = divider;
    colors[ImGuiCol_SeparatorHovered] = accent;
    colors[ImGuiCol_SeparatorActive] = accent_hover;
    colors[ImGuiCol_ResizeGrip] = ImVec4(0.0f, 0.0f, 0.0f, 0.0f);
    colors[ImGuiCol_ResizeGripHovered] = accent;
    colors[ImGuiCol_ResizeGripActive] = accent_hover;
    colors[ImGuiCol_Tab] = app_background;
    colors[ImGuiCol_TabHovered] = Mix(app_background, accent, light ? 0.08f : 0.14f);
    colors[ImGuiCol_TabSelected] = tab_selected_bg;
    colors[ImGuiCol_TabSelectedOverline] = accent;
    colors[ImGuiCol_TabDimmed] = app_background;
    colors[ImGuiCol_TabDimmedSelected] = tab_selected_bg;
    colors[ImGuiCol_TabDimmedSelectedOverline] = accent;
    colors[ImGuiCol_PlotLines] = info;
    colors[ImGuiCol_PlotLinesHovered] = accent_hover;
    colors[ImGuiCol_PlotHistogram] = accent;
    colors[ImGuiCol_PlotHistogramHovered] = accent_hover;
    colors[ImGuiCol_TableHeaderBg] = header_bg;
    colors[ImGuiCol_TableBorderStrong] = table_border;
    colors[ImGuiCol_TableBorderLight] = table_border;
    colors[ImGuiCol_TableRowBg] = row_bg;
    colors[ImGuiCol_TableRowBgAlt] = row_alt_bg;
    colors[ImGuiCol_TextLink] = accent_text;
    colors[ImGuiCol_TreeLines] = divider;
    colors[ImGuiCol_DragDropTarget] = focus_ring;
    colors[ImGuiCol_DragDropTargetBg] = selected_bg;
    colors[ImGuiCol_UnsavedMarker] = warning;
    colors[ImGuiCol_NavCursor] = focus_ring;
    colors[ImGuiCol_NavWindowingHighlight] = focus_ring;
    colors[ImGuiCol_NavWindowingDimBg] = ImVec4(0.0f, 0.0f, 0.0f, 0.45f);
    colors[ImGuiCol_ModalWindowDimBg] = ImVec4(0.0f, 0.0f, 0.0f, light ? 0.30f : 0.55f);
    (void)hover_bg;

    UiColors::Success = success;
    UiColors::Danger = danger;
    UiColors::Warning = warning;
    UiColors::Info = info;
    UiColors::Muted = muted;
    UiColors::Heading = title;
    UiColors::Subheading = secondary;
    UiColors::SectionSeparator = divider;
    UiColors::Accent = accent;
    UiColors::AccentHover = accent_hover;
    UiColors::TextOnAccent = text_on_accent;
    UiColors::InfoAuthor = warning;
    UiColors::InfoContributor = info;
    UiColors::PanelBg = surface;
    UiColors::ElevatedBg = elevated;
    UiColors::Border = border;
    UiColors::BorderStrong = border_strong;
    UiColors::Divider = divider;
    UiColors::TableStripe = row_alt_bg;
    UiColors::TableHeaderBg = header_bg;
    UiColors::TableHeaderText = EnsureContrast(
        ReadToken(palette.table.header_text), header_bg, text_minimum);
    UiColors::TableRowBg = row_bg;
    UiColors::TableRowHover = row_hover;
    UiColors::FocusRing = focus_ring;
    UiColors::AccentText = accent_text;
    UiColors::AccentSoft = accent_soft;
    UiColors::TableHighlight = Mix(row_bg, accent, light ? 0.07f : 0.11f);
    UiColors::TableGroupBg = Mix(header_bg, primary, light ? 0.03f : 0.04f);
    UiColors::TabText = tab_text;
    UiColors::TabTextSelected = tab_text_selected;
    UiColors::TabSelectedBg = tab_selected_bg;
    UiColors::TabSheetBg = tab_sheet_bg;
    UiColors::AppBarBg = surface;
    UiColors::DangerText = danger_text;
    g_row_hover = row_hover;
    g_danger = danger;
}

ImVec4 AlternateRowColor()
{
    return UiColors::TableStripe;
}

ImVec4 RowHoverColor()
{
    return g_row_hover;
}

ImVec4 DangerButtonColor(int state)
{
    return g_danger_bg[std::max(0, std::min(state, 2))];
}

ImVec4 SecondaryButtonColor(int state)
{
    return g_secondary_bg[std::max(0, std::min(state, 2))];
}

ImVec4 DataSeriesColor(int index)
{
    // later rounds alternate lighter and deeper shades.
    const ImVec4 series[] = {
        UiColors::Accent,
        UiColors::Warning,
        UiColors::Success,
        UiColors::Danger,
        UiColors::Info,
        UiColors::Subheading
    };
    const int count = static_cast<int>(sizeof(series) / sizeof(series[0]));
    const int safe_index = index < 0 ? 0 : index;
    const ImVec4 base = series[safe_index % count];
    const int round = safe_index / count;
    if (round == 0) {
        return base;
    }
    const float amount = std::min(0.55f, 0.22f * static_cast<float>((round + 1) / 2));
    return round % 2 == 1 ? Mix(base, UiColors::Heading, amount)
                          : Mix(base, UiColors::PanelBg, amount);
}

float ScaleDimension(float base)
{
    return base * g_dimension_scale;
}

}
