#ifndef UI_THEME_TOKENS_H
#define UI_THEME_TOKENS_H

static constexpr float kUiBodyFontSize = 24.0f;
static constexpr float kUiHeadingFontSize = 29.0f;
static constexpr float kUiHeroFontSize = 38.0f;
static constexpr float kUiBaseScale = 1.35f;
// segoe ui digits look small next to letters.
static constexpr float kUiNumberScale = 1.10f;

struct UiPaletteVariant {
    struct BackgroundTokens {
        const char* app;
        const char* surface;
        const char* elevated;
        const char* hover;
        const char* selected;
    } background;

    struct TextTokens {
        const char* title;
        const char* primary;
        const char* secondary;
        const char* muted;
        const char* on_accent;
    } text;

    struct TableTokens {
        const char* header_bg;
        const char* header_text;
        const char* row_bg;
        const char* row_alt_bg;
        const char* row_hover;
        const char* border;
    } table;

    struct StatusTokens {
        const char* success;
        const char* warning;
        const char* danger;
        const char* info;
    } status;

    const char* accent;
    const char* accent_hover;
    const char* border;
    const char* border_strong;
    const char* divider;
    const char* focus_ring;
};

struct UiPaletteDefinition {
    const char* id;
    const char* name;
    const char* light_name;
    const char* dark_name;
    const UiPaletteVariant* light;
    const UiPaletteVariant* dark;
};

static const UiPaletteVariant kDefaultLightPalette = {
    {"#EDF2FA", "#FFFFFF", "#F5F8FD", "#E6EEFA", "#DBE7FD"},
    {"#0F1B33", "#172238", "#4A5872", "#5B6880", "#FFFFFF"},
    {"#F1F5FC", "#24324D", "#FFFFFF", "#F8FAFE", "#E8F0FE", "#D5DEEC"},
    {"#15803D", "#92400E", "#B91C1C", "#1D4ED8"},
    "#2563EB", "#1D4ED8", "#D3DCEB", "#A3B1C9", "#E3E9F3", "#2563EB"
};

static const UiPaletteVariant kDefaultDarkPalette = {
    {"#16233A", "#1D2C47", "#18263E", "#26395A", "#284677"},
    {"#F1F5FF", "#E3EAF7", "#A9B8D3", "#8E9DBA", "#FFFFFF"},
    {"#22344F", "#C9D6EE", "#1D2C47", "#203150", "#283C60", "#33476A"},
    {"#4ADE80", "#FBBF24", "#F87171", "#60A5FA"},
    "#2563EB", "#3B74F0", "#30446A", "#4A6088", "#2A3C5C", "#60A5FA"
};

static const UiPaletteVariant kStudioLightPalette = {
    {"#F6F8FA", "#FFFFFF", "#F6F8FA", "#EEF1F4", "#DDF4FF"},
    {"#1F2328", "#1F2328", "#59636E", "#656D76", "#FFFFFF"},
    {"#F6F8FA", "#1F2328", "#FFFFFF", "#FAFBFC", "#EAF5FF", "#D8DEE4"},
    {"#1A7F37", "#9A6700", "#CF222E", "#0969DA"},
    "#0969DA", "#0757B8", "#D1D9E0", "#AFB8C1", "#E6EAEF", "#0969DA"
};

static const UiPaletteVariant kStudioDarkPalette = {
    {"#0D1117", "#151B23", "#0D1117", "#212830", "#1C2D44"},
    {"#F0F6FC", "#E6EDF3", "#9EA7B3", "#8B949E", "#FFFFFF"},
    {"#1B222C", "#C9D1D9", "#151B23", "#181F28", "#1C2A3D", "#30363D"},
    {"#3FB950", "#D29922", "#F85149", "#58A6FF"},
    "#1F6FEB", "#2A7AEF", "#30363D", "#484F58", "#262C34", "#58A6FF"
};

static const UiPaletteVariant kGlacierPalette = {
    {"#2B303B", "#343A47", "#3B4252", "#434C5E", "#3E5468"},
    {"#ECEFF4", "#E5E9F0", "#C2CAD6", "#AEB7C4", "#2E3440"},
    {"#3B4252", "#E5E9F0", "#343A47", "#383F4C", "#3E4A5C", "#4C566A"},
    {"#A3BE8C", "#EBCB8B", "#E89AA0", "#88C0D0"},
    "#88C0D0", "#9FCFDC", "#4C566A", "#616E88", "#3F4757", "#88C0D0"
};

static const UiPaletteVariant kMochaPalette = {
    {"#181825", "#1E1E2E", "#313244", "#45475A", "#2F3350"},
    {"#CBA6F7", "#CDD6F4", "#BAC2DE", "#A6ADC8", "#1E1E2E"},
    {"#313244", "#CDD6F4", "#1E1E2E", "#232334", "#2E3148", "#45475A"},
    {"#A6E3A1", "#F9E2AF", "#F38BA8", "#89DCEB"},
    "#89B4FA", "#B4BEFE", "#45475A", "#585B70", "#313244", "#B4BEFE"
};

static const UiPaletteVariant kLattePalette = {
    {"#E3E6ED", "#EFF1F5", "#FFFFFF", "#DCE0E8", "#D5E2FB"},
    {"#8839EF", "#4C4F69", "#5C5F77", "#62657A", "#FFFFFF"},
    {"#E6E9EF", "#4C4F69", "#EFF1F5", "#E9ECF2", "#DCE6FB", "#BCC0CC"},
    {"#2E7D1F", "#9A5B00", "#D20F39", "#1A5CE0"},
    "#1E66F5", "#1757D6", "#BCC0CC", "#9CA0B0", "#CCD0DA", "#1E66F5"
};

static const UiPaletteVariant kSolsticeDawnPalette = {
    {"#EEE8D5", "#FDF6E3", "#FFFBF0", "#F3ECD8", "#DDE9EC"},
    {"#073642", "#33474D", "#4F6369", "#5A6C72", "#FFFFFF"},
    {"#EFE8D4", "#073642", "#FDF6E3", "#F8F1DD", "#E5ECE6", "#D3CBB3"},
    {"#5B6E00", "#8A6200", "#B8231F", "#1D6E9C"},
    "#1F73AE", "#1A659A", "#D3CBB3", "#93A1A1", "#E4DCC6", "#268BD2"
};

static const UiPaletteVariant kSolsticeDuskPalette = {
    {"#00212B", "#002B36", "#073642", "#0B4250", "#0E4A5E"},
    {"#EEE8D5", "#D3D7CF", "#A7B5B5", "#93A1A1", "#001C23"},
    {"#073642", "#EEE8D5", "#002B36", "#03303C", "#0B4054", "#1E4F5C"},
    {"#A4B83A", "#D4AE3C", "#F08A87", "#5CC0B8"},
    "#3A9DDB", "#5AB0E6", "#1E4F5C", "#3F6670", "#0D3C48", "#5AB0E6"
};

static const UiPaletteVariant kParchmentPalette = {
    {"#EFE6D4", "#FBF6EC", "#FFFDF8", "#F2E9D8", "#F3DFD2"},
    {"#2A2118", "#3B3228", "#5E5243", "#67594A", "#FFFFFF"},
    {"#F2EADB", "#2A2118", "#FBF6EC", "#F6F0E3", "#F4E3D6", "#DCCFB7"},
    {"#3F6A2C", "#7E5100", "#AF2A20", "#2D6888"},
    "#B04E26", "#93401E", "#DCCFB7", "#BBA988", "#E8DDC9", "#B04E26"
};

static const UiPaletteVariant kNightshadePalette = {
    {"#21222C", "#282A36", "#343746", "#3C3F52", "#44475A"},
    {"#BD93F9", "#F8F8F2", "#C5C8E0", "#AEB3D3", "#21222C"},
    {"#303241", "#F8F8F2", "#282A36", "#2C2E3B", "#3A3450", "#44475A"},
    {"#50FA7B", "#FFB86C", "#FF6E6E", "#8BE9FD"},
    "#FF79C6", "#FF92D0", "#44475A", "#6272A4", "#343746", "#BD93F9"
};

static const UiPaletteVariant kTerraPalette = {
    {"#1D2021", "#282828", "#32302F", "#3C3836", "#4A3C2E"},
    {"#FABD2F", "#EBDBB2", "#D5C4A1", "#BDAE93", "#1D2021"},
    {"#32302F", "#FABD2F", "#282828", "#2C2A29", "#3E3428", "#504945"},
    {"#B8BB26", "#FABD2F", "#FD6F5E", "#83A598"},
    "#FE8019", "#FF9A3D", "#504945", "#665C54", "#3C3836", "#FE8019"
};

static const UiPaletteVariant kNeonDuskPalette = {
    {"#1E2030", "#24283B", "#2D3249", "#343A52", "#33406A"},
    {"#7AA2F7", "#C0CAF5", "#A9B1D6", "#9099C0", "#16161E"},
    {"#2A2F45", "#C0CAF5", "#24283B", "#272C40", "#303755", "#454D70"},
    {"#9ECE6A", "#E0AF68", "#F7768E", "#7DCFFF"},
    "#BB9AF7", "#C9AEFA", "#3A405A", "#4C5578", "#2F3549", "#7DCFFF"
};

static const UiPaletteVariant kObsidianEmberPalette = {
    {"#080808", "#121212", "#1A1A1A", "#221818", "#2E1416"},
    {"#FF6B5E", "#EDE4DC", "#E0A46A", "#A8968A", "#FFFFFF"},
    {"#1E0F10", "#FF8A80", "#121212", "#161212", "#2A1516", "#3A2424"},
    {"#5BBE7A", "#E5A44C", "#FF4D6A", "#E8954A"},
    "#D9363E", "#E5484D", "#2E2020", "#4D3434", "#241818", "#FF6B5E"
};

static const UiPaletteVariant kForestLightPalette = {
    {"#EEF3EC", "#FFFFFF", "#F6F9F4", "#E7F0E5", "#D8EBDD"},
    {"#13261A", "#1D2F23", "#4B5E51", "#5A6B5F", "#FFFFFF"},
    {"#F0F5EE", "#22352A", "#FFFFFF", "#F8FBF7", "#E6F2E9", "#D3DED4"},
    {"#1B7A3E", "#8A5A00", "#B42318", "#1F6A8A"},
    "#237A4B", "#1B6B3F", "#D2DDD2", "#A2B3A5", "#E2EAE1", "#237A4B"
};

static const UiPaletteVariant kForestDarkPalette = {
    {"#18261E", "#1F3027", "#1A2A21", "#284033", "#2A4A36"},
    {"#ECF5EE", "#DCEBE0", "#A6BFAE", "#8DA898", "#FFFFFF"},
    {"#253A2D", "#CFE3D5", "#1F3027", "#22352A", "#2A4434", "#34503E"},
    {"#6FD08C", "#E3B341", "#F2867A", "#6CB4D9"},
    "#237A4B", "#2B8C58", "#304A39", "#46664F", "#2A4032", "#6FD08C"
};

static const UiPaletteDefinition kUiPaletteDefinitions[] = {
    {"default", "Blue", nullptr, nullptr,
        &kDefaultLightPalette, &kDefaultDarkPalette},
    {"studio", "Studio", nullptr, nullptr,
        &kStudioLightPalette, &kStudioDarkPalette},
    {"glacier", "Glacier", nullptr, nullptr,
        nullptr, &kGlacierPalette},
    {"mocha-latte", "Mocha / Latte", "Latte", "Mocha",
        &kLattePalette, &kMochaPalette},
    {"solstice", "Solstice", "Dawn (Solstice)", "Dusk (Solstice)",
        &kSolsticeDawnPalette, &kSolsticeDuskPalette},
    {"terra", "Terra", nullptr, nullptr,
        nullptr, &kTerraPalette},
    {"nightshade", "Nightshade", nullptr, nullptr,
        nullptr, &kNightshadePalette},
    {"neon-dusk", "Neon Dusk", nullptr, nullptr,
        nullptr, &kNeonDuskPalette},
    {"obsidian-ember", "Obsidian Ember", nullptr, nullptr,
        nullptr, &kObsidianEmberPalette},
    {"parchment", "Parchment", nullptr, nullptr,
        &kParchmentPalette, nullptr},
    {"forest", "Forest", nullptr, nullptr,
        &kForestLightPalette, &kForestDarkPalette}
};

static constexpr int kDefaultPaletteIndex = 0;

#endif
