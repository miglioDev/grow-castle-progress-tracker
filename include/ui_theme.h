#ifndef UI_THEME_H
#define UI_THEME_H

#include "imgui.h"
#include "settings_store.h"
#include "ui_theme_tokens.h"

namespace UiColors {
extern ImVec4 Success;
extern ImVec4 Danger;
extern ImVec4 Warning;
extern ImVec4 Info;
extern ImVec4 Muted;
extern ImVec4 Heading;
extern ImVec4 Subheading;
extern ImVec4 SectionSeparator;
extern ImVec4 Accent;
extern ImVec4 AccentHover;
extern ImVec4 TextOnAccent;
extern ImVec4 InfoAuthor;
extern ImVec4 InfoContributor;
extern ImVec4 PanelBg;
extern ImVec4 ElevatedBg;
extern ImVec4 Border;
extern ImVec4 BorderStrong;
extern ImVec4 Divider;
extern ImVec4 TableStripe;
extern ImVec4 TableHeaderBg;
extern ImVec4 TableHeaderText;
extern ImVec4 TableRowBg;
extern ImVec4 TableRowHover;
extern ImVec4 FocusRing;
extern ImVec4 AccentText;
extern ImVec4 AccentSoft;
extern ImVec4 TableHighlight;
extern ImVec4 TableGroupBg;
extern ImVec4 TabText;
extern ImVec4 TabTextSelected;
extern ImVec4 TabSelectedBg;
extern ImVec4 TabSheetBg;
extern ImVec4 AppBarBg;
extern ImVec4 DangerText;
}

namespace UiTheme {
struct AppearanceState {
    int mode;
    int palette_id;
    int text_size;
    bool high_contrast;
};

void ConfigureBaseStyle();
void Apply(const AppearanceState& state);
int PaletteCount();
const UiPaletteDefinition& PaletteAt(int index);
const UiPaletteVariant& VariantAt(int index, bool light);
const char* PaletteName(int index, bool light);
bool PaletteSupportsTheme(int index, bool light);
int DefaultPalette();
bool SystemPrefersLightTheme();
ImVec4 ColorFromHex(const char* hex);
ImVec4 AlternateRowColor();
ImVec4 RowHoverColor();
ImVec4 DangerButtonColor(int state);
ImVec4 SecondaryButtonColor(int state);
ImVec4 Mix(const ImVec4& from, const ImVec4& to, float amount);
bool IsLightMode();
ImVec4 DataSeriesColor(int index);
float ScaleDimension(float base);
}

#endif
