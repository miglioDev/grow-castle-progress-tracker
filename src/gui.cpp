#include "gui.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <algorithm>
#include <cmath>
#include <cctype>
#include <limits>
#include <climits>
#include <time.h>
#include <vector>
#ifdef _WIN32
#include <windows.h>
#endif

#include "imgui.h"
#include "imgui_internal.h"
#include "file_operations.h"
#include "settings_store.h"
#include "player_data.h"
#include "player_stats.h"
#include "upgrading.h"
#include "investment.h"
#include "graph.h"
#include "pace_analysis.h"
#include "gpw.h"
#include "season_analysis.h"
#include "game_constants.h"
#include "ui_theme.h"
#include "ui_icons.h"
#include "app_version.h"
#include "wave_api.h"
#include "wave_api_client.h"
#include "number_format.h"
#include "app_paths.h"
#include "chart_scale.h"

static Player g_player = {0};
static ProgressData g_progress[300] = {0};
static int g_progress_count = 0;
static int g_progress_invalid_row_count = 0;
static bool g_data_loaded = false;
static char g_status_message[256] = "";

static int g_upgrade_type = 0;
static long long g_upgrade_from = 1;
static long long g_upgrade_to = 2;
static long double g_upgrade_cost = 0.0L;
static bool g_upgrade_ready = false;
static long long g_gpw_draft_samples[16] = {0};
static int g_gpw_draft_sample_count = 1;
static std::vector<GpwSample> g_gpw_saved_samples;
static bool g_gpw_storage_error = false;
static const double kGpwCostPerWave = (double)GAME_GAB_COST_PER_WAVE;
static GpwAnalysis g_gpw_analysis = {};
static GpwCalculationError g_gpw_error = GPW_CALCULATION_NO_SAMPLES;
static bool g_gpw_ready = false;

static float g_ratio_leader = 0.0f;
static float g_ratio_colony = 0.0f;
static float g_ratio_town_archer = 0.0f;
static float g_ratio_castle = 0.0f;
static long double g_colony_gold = 0.0L;
static long double g_gold_xp = 0.0L;
static EconomyInputs g_economy = {};
static EconomyInputs g_economy_saved = {};
static char g_custom_hero_name[64] = "";
static float g_custom_hero_target_ratio = 0.04f;
static long long g_custom_hero_level = 1;
static CustomHero g_custom_heroes[32] = {0};
static int g_custom_hero_count = 0;
static const int MAX_CUSTOM_HEROES = 32;
static WaveApiSettings g_api_settings = {};
static std::vector<WaveSample> g_wave_samples;
static bool g_wave_storage_error = false;
static CurrentWave g_current_wave = {};
static Player g_manual_record = {0};
static bool g_has_manual_record = false;
static WaveApiClient g_api_client;
static double g_api_last_request_time = -1.0e9;
static char g_api_nickname_draft[WAVE_API_NICKNAME_BYTES] = "";
static char g_api_notice[320] = "";
static bool g_api_notice_is_warning = false;
static const long long kInt64Step = 1;
static const long long kInt64StepFast = 100;
static constexpr double kMaximumSeasonInputHours = static_cast<double>(GAME_SEASON_HOURS);
static float SeasonValueInputWidth()
{
    return UiTheme::ScaleDimension(180.0f);
}

static void SetInlineItemWidth(const char* label)
{
    const float available_width = ImGui::GetContentRegionAvail().x;
    const float label_width = ImGui::CalcTextSize(label).x;
    const float spacing = ImGui::GetStyle().ItemSpacing.x;
    const float minimum_width = UiTheme::ScaleDimension(100.0f);
    ImGui::SetNextItemWidth(std::max(minimum_width,
        available_width - label_width - spacing));
}
static PaceInputs g_pace_inputs = {0};
static PaceStats g_pace_stats = {0};
static SeasonInputs g_season_inputs = {0};
static SeasonInputs g_season_inputs_saved = {0};
static SeasonAnalysis g_season_analysis = {0};
static int g_pace_history_period = HISTORICAL_PACE_LAST_SEASON;
static double g_save_confirmation_until = 0.0;
static char g_save_confirmation_target[64] = "";
static Player g_pending_player_deletion = {0};
static int g_selected_custom_hero_deletion = 0;
static Player g_player_saved_snapshot = {0};
static CustomHero g_custom_heroes_saved_snapshot[32] = {0};
static int g_custom_heroes_saved_snapshot_count = 0;
static AppSettings g_app_settings = {};
static AppSettings g_settings_draft = {};
static UiTheme::AppearanceState g_appearance_state = {0, 0, 1, false};
static bool g_settings_ready = false;

static bool InputNonNegativeDouble(const char* label, double* value, double step,
    double step_fast, const char* format)
{
    const bool changed = ImGui::InputDouble(label, value, step, step_fast, format);
    if (!std::isfinite(*value) || *value < 0.0) {
        *value = 0.0;
        return true;
    }
    return changed;
}

static bool InputNonNegativeInt(const char* label, int* value, int step, int step_fast)
{
    const bool changed = ImGui::InputInt(label, value, step, step_fast);
    if (*value < 0) {
        *value = 0;
        return true;
    }
    return changed;
}

static bool InputIntInRange(const char* label, int* value, int step, int step_fast,
    int minimum, int maximum)
{
    const bool changed = ImGui::InputInt(label, value, step, step_fast);
    if (*value < minimum) {
        *value = minimum;
        return true;
    }
    if (*value > maximum) {
        *value = maximum;
        return true;
    }
    return changed;
}

static bool InputNonNegativeInt64(const char* label, long long* value,
    const long long* step, const long long* step_fast)
{
    const bool changed = ImGui::InputScalar(label, ImGuiDataType_S64, value, step, step_fast);
    if (*value < 0) {
        *value = 0;
        return true;
    }
    return changed;
}

static bool InputInt64AtLeast(const char* label, long long* value, long long minimum,
    const long long* step, const long long* step_fast)
{
    const bool changed = ImGui::InputScalar(label, ImGuiDataType_S64, value, step, step_fast);
    if (*value < minimum) {
        *value = minimum;
        return true;
    }
    return changed;
}

static bool DrawHourQuickControls(const char* id, double* value)
{
    bool changed = false;
    ImGui::PushID(id);
    if (ImGui::SmallButton("-1h")) {
        const double adjusted = std::max(0.0, *value - 1.0);
        changed |= adjusted != *value;
        *value = adjusted;
    }
    ImGui::SameLine();
    ImGui::BeginDisabled(*value > kMaximumSeasonInputHours - 1.0);
    if (ImGui::SmallButton("+1h")) {
        *value += 1.0;
        changed = true;
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    if (ImGui::SmallButton("-1d")) {
        const double adjusted = std::max(0.0, *value - 24.0);
        changed |= adjusted != *value;
        *value = adjusted;
    }
    ImGui::SameLine();
    ImGui::BeginDisabled(*value > kMaximumSeasonInputHours - 24.0);
    if (ImGui::SmallButton("+1d")) {
        *value += 24.0;
        changed = true;
    }
    ImGui::EndDisabled();
    ImGui::PopID();
    return changed;
}

static bool DrawDurationInput(const char* label, const char* id, double* value)
{
    bool changed = false;
    if (!std::isfinite(*value) || *value < 0.0) {
        *value = 0.0;
        changed = true;
    } else if (*value > kMaximumSeasonInputHours) {
        *value = kMaximumSeasonInputHours;
        changed = true;
    }
    ImGui::TextUnformatted(label);
    const double safe_value = std::isfinite(*value) ? std::max(0.0, *value) : 0.0;
    const double max_days = static_cast<double>(std::numeric_limits<long long>::max());
    long long days = safe_value / 24.0 >= max_days
        ? std::numeric_limits<long long>::max()
        : static_cast<long long>(safe_value / 24.0);
    double hours = safe_value - static_cast<double>(days) * 24.0;
    if (days == std::numeric_limits<long long>::max()) {
        hours = 0.0;
    }

    ImGui::PushID(id);
    ImGui::SetNextItemWidth(SeasonValueInputWidth());
    bool fields_changed = ImGui::InputScalar("Days", ImGuiDataType_S64, &days);
    ImGui::SameLine();
    ImGui::SetNextItemWidth(SeasonValueInputWidth());
    fields_changed |= ImGui::InputDouble("Hours", &hours, 0.0, 0.0, "%.2f");

    if (days < 0) {
        days = 0;
        fields_changed = true;
    }
    if (!std::isfinite(hours) || hours < 0.0) {
        hours = 0.0;
        fields_changed = true;
    }
    const double entered_total_hours = static_cast<double>(days) * 24.0 + hours;
    if (!std::isfinite(entered_total_hours)
        || entered_total_hours > kMaximumSeasonInputHours) {
        days = static_cast<long long>(kMaximumSeasonInputHours / 24.0);
        hours = 0.0;
        fields_changed = true;
    } else if (hours >= 24.0) {
        days = static_cast<long long>(entered_total_hours / 24.0);
        hours = std::fmod(entered_total_hours, 24.0);
        fields_changed = true;
    }
    if (fields_changed) {
        *value = static_cast<double>(days) * 24.0 + hours;
    }
    changed |= fields_changed;
    changed |= DrawHourQuickControls("duration_steps", value);
    ImGui::PopID();
    return changed;
}

static void DrawLevelInput(const char* label, const char* id, long long* value)
{
    ImGui::TextUnformatted(label);
    const float available_width = ImGui::GetContentRegionAvail().x;
    ImGui::SetNextItemWidth(std::max(120.0f, available_width - 150.0f));
    ImGui::PushID(id);
    ImGui::InputScalar("##level", ImGuiDataType_S64, value, &kInt64Step, &kInt64StepFast);
    ImGui::PopID();
}

static const AppSettings& ActiveUiSettings()
{
    return g_app_settings;
}

static void ApplyUiSettings()
{
    UiTheme::Apply(g_appearance_state);
}

typedef struct {
    const char* name;
    InvestmentMetrics metrics;
    bool has_target;
} InvestmentRow;

// a target ratio of 0 means not set.
static bool IsTargetRatioSet(float ratio)
{
    return std::isfinite(ratio) && ratio > 0.0f;
}

static bool AllTargetRatiosSet()
{
    if (!IsTargetRatioSet(g_player.recommended_ratios.leader)
        || !IsTargetRatioSet(g_player.recommended_ratios.town_archer)
        || !IsTargetRatioSet(g_player.recommended_ratios.castle)) {
        return false;
    }
    for (int index = 0; index < g_custom_hero_count; ++index) {
        if (!IsTargetRatioSet(g_custom_heroes[index].target_ratio)) {
            return false;
        }
    }
    return true;
}

static const char* const kMissingTargetRatiosText =
    "Set every target ratio above 0 in the Ratios tab to see this result.";

static void SelectRatioIndicator(float current, float target, const ImVec4** color, const char** indicator)
{
    if (!IsTargetRatioSet(target)) {
        *color = &UiColors::Muted;
        *indicator = "";
    } else if (current < target) {
        *color = &UiColors::Danger;
        *indicator = ICON_CARET_DOWN;
    } else {
        *color = &UiColors::Success;
        *indicator = ICON_CARET_UP;
    }
}


static void MarkDataSaved(const char* target)
{
    snprintf(g_save_confirmation_target, sizeof(g_save_confirmation_target), "%s", target);
    g_save_confirmation_until = ImGui::GetTime() + 2.5;
}

static void DrawSaveConfirmation(const char* target)
{
    if (g_save_confirmation_until > ImGui::GetTime() && strcmp(g_save_confirmation_target, target) == 0) {
        ImGui::SameLine();
        ImGui::AlignTextToFramePadding();
        ImGui::TextColored(UiColors::Success, ICON_CIRCLE_CHECK " Data Saved");
    }
}

static bool CheckboxFlag(const char* label, int* flag)
{
    bool value = *flag != 0;
    const bool changed = ImGui::Checkbox(label, &value);
    if (changed) {
        *flag = value ? 1 : 0;
    }
    return changed;
}

// help marker
static void DrawHelpMarker(const char* text)
{
    ImGui::SameLine();
    const ImVec2 cursor = ImGui::GetCursorScreenPos();
    const ImVec2 icon_size = ImGui::CalcTextSize(ICON_CIRCLE_QUESTION);
    ImGui::PushID(text);
    ImGui::InvisibleButton("##help_marker", ImVec2(icon_size.x, ImGui::GetFrameHeight()));
    ImGui::PopID();
    const bool hovered = ImGui::IsItemHovered(ImGuiHoveredFlags_ForTooltip);
    const ImVec2 icon_position(cursor.x,
        cursor.y + (ImGui::GetFrameHeight() - icon_size.y) * 0.5f);
    ImGui::GetWindowDrawList()->AddText(icon_position,
        ImGui::GetColorU32(hovered ? UiColors::AccentText : UiColors::Muted),
        ICON_CIRCLE_QUESTION);
    if (hovered) {
        ImGui::BeginTooltip();
        ImGui::PushTextWrapPos(ImGui::GetFontSize() * 28.0f);
        ImGui::TextUnformatted(text);
        ImGui::PopTextWrapPos();
        ImGui::EndTooltip();
    }
}

// there is no gab switch: the model assumes gab is used.
static const char* const kGabModelHelpText =
    "There is no GAB option: the model assumes you use\n"
    "GAB (Gold Auto Battle) whenever you play waves.\n\n"
    "- Only GAB: leave TAB and FAB hours at 0.\n"
    "- TAB hours: waves without the 456 fee.\n"
    "- FAB hours: colony gold only, no GAB.\n\n"
    "GAB gold needs saved GPW samples (Investments tab).\n"
    "Without them, GAB and the season total are not shown.";

static void DrawSectionHeading(const char* icon, const char* text, const char* help_text = nullptr)
{
    ImGui::PushFont(GetUiHeaderFont());
    const float line_height = ImGui::GetTextLineHeight();
    if (icon) {
        ImGui::TextColored(UiColors::AccentText, "%s", icon);
        ImGui::SameLine(0.0f, UiTheme::ScaleDimension(12.0f));
    }
    ImGui::PushStyleColor(ImGuiCol_Text, UiColors::Heading);
    ImGui::TextUnformatted(text);
    ImGui::PopStyleColor();
    ImGui::PopFont();
    if (help_text) {
        const float heading_y = ImGui::GetItemRectMin().y;
        ImGui::SameLine();
        ImGui::SetCursorScreenPos(ImVec2(ImGui::GetCursorScreenPos().x,
            heading_y + (line_height - ImGui::GetFrameHeight()) * 0.5f));
        DrawHelpMarker(help_text);
    }
    ImGui::Dummy(ImVec2(0.0f, UiTheme::ScaleDimension(2.0f)));
    ImGui::PushStyleColor(ImGuiCol_Separator, UiColors::SectionSeparator);
    ImGui::Separator();
    ImGui::PopStyleColor();
    ImGui::Dummy(ImVec2(0.0f, UiTheme::ScaleDimension(4.0f)));
}

static void BeginPanel(const char* id, const ImVec2& size = ImVec2(0.0f, 0.0f))
{
    ImGui::PushStyleColor(ImGuiCol_Border, UiColors::Border);
    ImGui::PushStyleColor(ImGuiCol_ChildBg, UiColors::PanelBg);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,
        ImVec2(UiTheme::ScaleDimension(20.0f), UiTheme::ScaleDimension(16.0f)));
    ImGui::BeginChild(id, size, ImGuiChildFlags_Borders | ImGuiChildFlags_AutoResizeY);
    ImGui::PopStyleVar();
    ImGui::PopStyleColor(2);
    ImGui::Dummy(ImVec2(0.0f, UiTheme::ScaleDimension(2.0f)));
}

static void EndPanel()
{
    ImGui::Dummy(ImVec2(0.0f, UiTheme::ScaleDimension(2.0f)));
    ImGui::EndChild();
}

static void HighlightHoveredTableRow()
{
    if (ImGui::TableGetHoveredRow() == ImGui::TableGetRowIndex()) {
        ImGui::TableSetBgColor(ImGuiTableBgTarget_RowBg1,
            ImGui::GetColorU32(UiColors::TableRowHover));
    }
}

static float FittedTableHeight(int row_count, float max_height)
{
    // extra room for the outer borders, so no scrollbar appears.
    const float row_height = ImGui::GetTextLineHeight() + ImGui::GetStyle().CellPadding.y * 2.0f;
    return std::min(max_height, row_height * (float)(row_count + 1) + 3.0f);
}

static void BeginHoverRow(const char* row_id, float row_height)
{
    (void)row_id;
    ImGui::TableNextRow(ImGuiTableRowFlags_None, row_height);
    HighlightHoveredTableRow();
    ImGui::TableSetColumnIndex(0);
}

static void DrawHeroValue(const ImVec4& color, const char* text)
{
    ImGui::PushFont(GetUiHeroFont());
    ImGui::TextColored(color, "%s", text);
    ImGui::PopFont();
}

static void DrawSubsectionHeading(const char* text)
{
    ImGui::Dummy(ImVec2(0.0f, UiTheme::ScaleDimension(2.0f)));
    ImGui::PushFont(GetUiBoldFont());
    ImGui::PushStyleColor(ImGuiCol_Text, UiColors::Heading);
    ImGui::TextUnformatted(text);
    ImGui::PopStyleColor();
    ImGui::PopFont();
}

static void DrawEyebrowLabel(const char* text)
{
    ImGui::PushFont(GetUiBoldFont());
    ImGui::TextColored(UiColors::Muted, "%s", text);
    ImGui::PopFont();
}

static void DrawHeroMetric(const char* label, const ImVec4& color, const char* value)
{
    const float line_y = ImGui::GetCursorPosY();
    const float label_height = ImGui::GetTextLineHeight();
    ImGui::PushFont(GetUiHeroFont());
    const float value_height = ImGui::GetTextLineHeight();
    ImGui::PopFont();

    ImGui::SetCursorPosY(line_y + (value_height - label_height) * 0.5f);
    ImGui::TextColored(UiColors::Muted, "%s", label);
    ImGui::SameLine(0.0f, 12.0f);
    ImGui::SetCursorPosY(line_y);
    DrawHeroValue(color, value);
}

static void DrawSectionBreak()
{
    ImGui::Dummy(ImVec2(0.0f, UiTheme::ScaleDimension(4.0f)));
    ImGui::PushStyleColor(ImGuiCol_Separator, UiColors::SectionSeparator);
    ImGui::Separator();
    ImGui::PopStyleColor();
    ImGui::Dummy(ImVec2(0.0f, UiTheme::ScaleDimension(4.0f)));
}

static void DrawPanelGap()
{
    ImGui::Dummy(ImVec2(0.0f, UiTheme::ScaleDimension(8.0f)));
}

static void DrawTabIntro(const char* text)
{
    ImGui::PushStyleColor(ImGuiCol_Text, UiColors::Subheading);
    ImGui::TextWrapped("%s", text);
    ImGui::PopStyleColor();
    ImGui::Dummy(ImVec2(0.0f, UiTheme::ScaleDimension(4.0f)));
}

static void TableTextRightAligned(const char* text, const ImVec4* color = nullptr)
{
    const float text_width = ImGui::CalcTextSize(text).x;
    const float offset = std::max(0.0f, ImGui::GetContentRegionAvail().x - text_width);
    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + offset);
    if (color) {
        ImGui::TextColored(*color, "%s", text);
    } else {
        ImGui::TextUnformatted(text);
    }
}

static void DrawStatusMessage()
{
    if (g_status_message[0] == '\0') {
        return;
    }
    ImGui::Spacing();
    ImGui::PushStyleColor(ImGuiCol_ChildBg, UiColors::AccentSoft);
    ImGui::PushStyleColor(ImGuiCol_Border, UiColors::Border);
    const float fixed_height = ImGui::GetTextLineHeightWithSpacing() * 3.0f + ImGui::GetStyle().FramePadding.y * 2.0f;
    ImGui::BeginChild("status_message", ImVec2(0.0f, fixed_height), ImGuiChildFlags_Borders);
    ImGui::TextColored(UiColors::AccentText, ICON_CIRCLE_INFO);
    ImGui::SameLine();
    ImGui::TextWrapped("%s", g_status_message);
    ImGui::EndChild();
    ImGui::PopStyleColor(2);
}

static void PushDangerButtonStyle()
{
    ImGui::PushStyleColor(ImGuiCol_Button, UiTheme::DangerButtonColor(0));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, UiTheme::DangerButtonColor(1));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, UiTheme::DangerButtonColor(2));
    ImGui::PushStyleColor(ImGuiCol_Text, UiColors::DangerText);
    ImGui::PushStyleColor(ImGuiCol_Border,
        UiTheme::Mix(UiColors::PanelBg, UiColors::Danger, 0.45f));
}

static void PopDangerButtonStyle()
{
    ImGui::PopStyleColor(5);
}

static void PushPrimaryButtonStyle()
{
    ImGui::PushStyleColor(ImGuiCol_Text, UiColors::TextOnAccent);
    ImGui::PushStyleColor(ImGuiCol_Button, UiColors::Accent);
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, UiColors::AccentHover);
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, UiColors::AccentHover);
    ImGui::PushStyleColor(ImGuiCol_Border, UiColors::Accent);
}

static void PopPrimaryButtonStyle()
{
    ImGui::PopStyleColor(5);
}

static bool DrawSegmentButton(const char* label, bool selected, const ImVec2& size)
{
    ImGui::PushStyleColor(ImGuiCol_Button,
        selected ? UiColors::Accent : UiTheme::SecondaryButtonColor(0));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered,
        selected ? UiColors::AccentHover : UiTheme::SecondaryButtonColor(1));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive,
        selected ? UiColors::AccentHover : UiTheme::SecondaryButtonColor(2));
    ImGui::PushStyleColor(ImGuiCol_Text,
        selected ? UiColors::TextOnAccent : UiColors::Subheading);
    ImGui::PushStyleColor(ImGuiCol_Border,
        selected ? UiColors::Accent : UiColors::BorderStrong);
    const bool activated = ImGui::Button(label, size);
    ImGui::PopStyleColor(5);
    return activated;
}

static void DrawTableHeadersRow(unsigned int right_aligned_columns = 0u)
{
    ImGui::PushFont(GetUiBoldFont());
    ImGui::PushStyleColor(ImGuiCol_Text, UiColors::TableHeaderText);
    if (right_aligned_columns == 0u) {
        ImGui::TableHeadersRow();
    } else {
        ImGui::TableNextRow(ImGuiTableRowFlags_Headers);
        const int column_count = ImGui::TableGetColumnCount();
        for (int column = 0; column < column_count; ++column) {
            if (!ImGui::TableSetColumnIndex(column)) {
                continue;
            }
            const char* name = ImGui::TableGetColumnName(column);
            if (column < 32 && (right_aligned_columns & (1u << column)) != 0u) {
                ImGui::PushID(column);
                ImGui::TableHeader("");
                ImGui::PopID();
                const ImVec2 minimum = ImGui::GetItemRectMin();
                const ImVec2 maximum = ImGui::GetItemRectMax();
                const ImVec2 text_size = ImGui::CalcTextSize(name, nullptr, true);
                ImGui::GetWindowDrawList()->AddText(
                    ImVec2(std::max(minimum.x, maximum.x - text_size.x - ImGui::GetStyle().CellPadding.x),
                        minimum.y + (maximum.y - minimum.y - text_size.y) * 0.5f),
                    ImGui::GetColorU32(ImGuiCol_Text), name, ImGui::FindRenderedTextEnd(name));
            } else {
                ImGui::TableHeader(name);
            }
        }
    }
    ImGui::PopStyleColor();
    ImGui::PopFont();
}

static void DrawNumericTableHeadersRow()
{
    DrawTableHeadersRow(~1u);
}

static ImVec2 TabFramePadding()
{
    return ImVec2(UiTheme::ScaleDimension(14.0f), UiTheme::ScaleDimension(9.0f));
}

static ImVec2 g_open_tab_min;
static ImVec2 g_open_tab_max;

static bool BeginBoldTabItem(const char* icon, const char* label, const char* id)
{
    static ImGuiID s_selected_tab = 0;
    char tab_label[128];
    snprintf(tab_label, sizeof(tab_label), "%s  %s###%s", icon, label, id);
    const ImGuiID tab_id = ImGui::GetID(tab_label);
    const bool was_selected = s_selected_tab == tab_id;
    ImGui::PushFont(GetUiBoldFont());
    ImGui::PushStyleColor(ImGuiCol_Text,
        was_selected ? UiColors::TabTextSelected : UiColors::TabText);
    ImGui::PushStyleColor(ImGuiCol_Border, UiColors::Border);
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, TabFramePadding());
    ImGui::PushStyleVar(ImGuiStyleVar_TabBorderSize, 1.0f);
    const bool open = ImGui::BeginTabItem(tab_label);
    ImGui::PopStyleVar(2);
    ImGui::PopStyleColor(2);
    ImGui::PopFont();
    if (!open) {
        return false;
    }
    s_selected_tab = tab_id;
    g_open_tab_min = ImGui::GetItemRectMin();
    g_open_tab_max = ImGui::GetItemRectMax();
    ImDrawList* draw_list = ImGui::GetWindowDrawList();
    const float thickness = UiTheme::ScaleDimension(3.0f);
    draw_list->AddRectFilled(g_open_tab_min,
        ImVec2(g_open_tab_max.x, g_open_tab_min.y + thickness),
        ImGui::GetColorU32(UiColors::AccentText), ImGui::GetStyle().TabRounding,
        ImDrawFlags_RoundCornersTop);

    const ImVec2 sheet_min = ImGui::GetCursorScreenPos();
    const ImVec2 sheet_max(sheet_min.x + ImGui::GetContentRegionAvail().x,
        sheet_min.y + ImGui::GetContentRegionAvail().y);
    const float rounding = UiTheme::ScaleDimension(10.0f);
    const ImU32 sheet_color = ImGui::GetColorU32(UiColors::TabSheetBg);
    draw_list->AddRectFilled(sheet_min, sheet_max, sheet_color, rounding,
        ImDrawFlags_RoundCornersBottom | ImDrawFlags_RoundCornersTopRight);
    const float left = sheet_min.x + 0.5f;
    const float right = sheet_max.x - 0.5f;
    const float top = sheet_min.y + 0.5f;
    const float bottom = sheet_max.y - 0.5f;
    const float half_pi = 1.57079633f;
    draw_list->PathLineTo(ImVec2(std::min(g_open_tab_max.x - 0.5f, right - rounding), top));
    draw_list->PathArcTo(ImVec2(right - rounding, top + rounding), rounding, -half_pi, 0.0f);
    draw_list->PathArcTo(ImVec2(right - rounding, bottom - rounding), rounding, 0.0f, half_pi);
    draw_list->PathArcTo(ImVec2(left + rounding, bottom - rounding), rounding, half_pi, 2.0f * half_pi);
    draw_list->PathLineTo(ImVec2(left, top));
    draw_list->PathLineTo(ImVec2(std::max(left, g_open_tab_min.x + 0.5f), top));
    draw_list->PathStroke(ImGui::GetColorU32(UiColors::Border), ImDrawFlags_None, 1.0f);

    const float padding = UiTheme::ScaleDimension(18.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(padding, padding));
    ImGui::BeginChild("##tab_sheet", ImVec2(0.0f, 0.0f), ImGuiChildFlags_AlwaysUseWindowPadding);
    ImGui::PopStyleVar();
    return true;
}

static void EndBoldTabItem()
{
    ImGui::EndChild();
    ImGui::EndTabItem();
}

static void SnapshotPlayerSavedState() {
    g_player_saved_snapshot = g_player;
}

static void SnapshotCustomHeroesSavedState() {
    memcpy(g_custom_heroes_saved_snapshot, g_custom_heroes, sizeof(g_custom_heroes));
    g_custom_heroes_saved_snapshot_count = g_custom_hero_count;
}

static bool HasUnsavedCustomHeroChanges() {
    if (g_custom_hero_count != g_custom_heroes_saved_snapshot_count) {
        return true;
    }
    for (int i = 0; i < g_custom_hero_count; ++i) {
        if (g_custom_heroes[i].level != g_custom_heroes_saved_snapshot[i].level
            || g_custom_heroes[i].target_ratio != g_custom_heroes_saved_snapshot[i].target_ratio) {
            return true;
        }
    }
    return false;
}

static bool HasUnsavedPlayerDataChanges() {
    return g_player.wave != g_player_saved_snapshot.wave
        || g_player.infinity_castle_level != g_player_saved_snapshot.infinity_castle_level
        || g_player.leader_level != g_player_saved_snapshot.leader_level
        || g_player.town_archer_level != g_player_saved_snapshot.town_archer_level
        || g_player.castle_level != g_player_saved_snapshot.castle_level;
}

static bool HasUnsavedRatioChanges() {
    return g_player.recommended_ratios.leader != g_player_saved_snapshot.recommended_ratios.leader
        || g_player.recommended_ratios.town_archer != g_player_saved_snapshot.recommended_ratios.town_archer
        || g_player.recommended_ratios.castle != g_player_saved_snapshot.recommended_ratios.castle
        || HasUnsavedCustomHeroChanges();
}

static void DrawUnsavedChangesDot() {
    ImGui::SameLine();
    ImGui::AlignTextToFramePadding();
    ImGui::TextColored(UiColors::Warning, ICON_TRIANGLE_EXCLAMATION);
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_ForTooltip)) {
        ImGui::SetTooltip("Unsaved changes");
    }
}

static void ApplyCurrentWave();

static void RefreshPlayerData() {
    g_has_manual_record = false;
    if (load_last_player_data(&g_player)) {
        g_manual_record = g_player;
        g_has_manual_record = true;
        g_data_loaded = true;
        snprintf(g_status_message, sizeof(g_status_message), "Loaded last saved player data: %s, wave=%lld", g_player.last_update, g_player.wave);
    } else {
        g_data_loaded = true;
        g_player = {0};
        // minimum of the wave field, otherwise it looks typed by the user and blocks the api wave.
        g_player.wave = 1;
        g_player.recommended_ratios = (RecommendedRatios){
            DEFAULT_LEADER_RATIO,
            DEFAULT_TOWN_ARCHER_RATIO,
            DEFAULT_CASTLE_RATIO
        };
        snprintf(g_status_message, sizeof(g_status_message), "No previous saved player data found.");
    }
    SnapshotPlayerSavedState();
    ApplyCurrentWave();
}

static void RefreshProgressHistory() {
    char player_data_path[APP_PATH_MAX];
    g_progress_count = app_data_path("player_data.csv", player_data_path, sizeof(player_data_path))
        ? read_progress_history(player_data_path, g_progress, 300)
        : 0;
    if (g_progress_count <= 0) {
        g_progress_count = 0;
    }
    g_progress_invalid_row_count = get_progress_history_invalid_row_count();
}

static void RefreshCustomHeroes() {
    g_custom_hero_count = load_custom_heroes(g_custom_heroes, 32);
    SnapshotCustomHeroesSavedState();
}

static void RefreshPaceData() {
    resetPaceInputs(&g_pace_inputs);
    load_pace_data(&g_pace_inputs);
    if (g_pace_inputs.gameSpeed != 2.0 && g_pace_inputs.gameSpeed != 3.0) {
        g_pace_inputs.gameSpeed = g_pace_inputs.gameSpeed >= 2.5 ? 3.0 : 2.0;
    }
    calculatePaceStats(&g_pace_inputs, &g_pace_stats);
}

static void RefreshSeasonData() {
    reset_season_inputs(&g_season_inputs);
    load_season_inputs(&g_season_inputs);
    g_season_inputs_saved = g_season_inputs;
}

static void RefreshEconomyInputs() {
    reset_economy_inputs(&g_economy);
    load_economy_inputs(&g_economy);
    g_economy_saved = g_economy;
}

static void RecalculateGpwAnalysis() {
    if (g_gpw_saved_samples.empty()) {
        g_gpw_error = GPW_CALCULATION_NO_SAMPLES;
        g_gpw_ready = false;
        g_gpw_analysis = {};
        return;
    }
    g_gpw_error = calculate_gpw_sample_analysis(g_gpw_saved_samples.data(),
        (int)g_gpw_saved_samples.size(), kGpwCostPerWave, &g_gpw_analysis);
    g_gpw_ready = g_gpw_error == GPW_CALCULATION_OK;
}

static void RefreshGpwSamples() {
    GpwSample* samples = NULL;
    const int sample_count = load_gpw_samples(&samples);
    g_gpw_storage_error = sample_count < 0;
    g_gpw_saved_samples.clear();
    if (sample_count > 0) {
        g_gpw_saved_samples.assign(samples, samples + sample_count);
    }
    free(samples);
    RecalculateGpwAnalysis();
}

static void RecalculateSeasonAnalysis() {
    const long double band_skip = (g_pace_inputs.ob ? GAME_ORC_BAND_SKIP : 0.0L)
        + (g_pace_inputs.mbf ? GAME_FMB_BAND_SKIP : 0.0L);
    if (!g_gpw_ready) {
        calculate_season_analysis_without_gpw(&g_season_inputs, (long double)g_player.wave,
            (long double)g_player.infinity_castle_level, g_pace_inputs.dhLevel,
            (long double)g_pace_stats.rwphExact, band_skip, (long double)g_pace_inputs.gameSpeed,
            &g_season_analysis);
        return;
    }
    calculate_season_analysis(&g_season_inputs, (long double)g_player.wave,
        (long double)g_player.infinity_castle_level, g_pace_inputs.dhLevel,
        (long double)g_pace_stats.rwphExact, band_skip, (long double)g_pace_inputs.gameSpeed,
        g_gpw_analysis.gpw.avg, g_gpw_analysis.gpw.min, g_gpw_analysis.gpw.max, &g_season_analysis);
}

static void SavePaceDataFromGui() {
    calculatePaceStats(&g_pace_inputs, &g_pace_stats);
    if (!g_pace_stats.isValid) {
        snprintf(g_status_message, sizeof(g_status_message), "%s", g_pace_stats.validationMessage);
        return;
    }

    if (!save_pace_data(&g_pace_inputs)) {
        snprintf(g_status_message, sizeof(g_status_message), "Failed to save pace data.");
        return;
    }

    MarkDataSaved("pace_data");
    snprintf(g_status_message, sizeof(g_status_message), "Pace data saved successfully.");
}

static void AddCustomHeroFromGui() {
    if (g_custom_hero_name[0] == '\0') {
        snprintf(g_status_message, sizeof(g_status_message), "Please enter a hero name.");
        return;
    }

    if (!std::isfinite(g_custom_hero_target_ratio) || g_custom_hero_target_ratio <= 0.0f || g_custom_hero_target_ratio > PLAYER_TARGET_RATIO_MAX
        || g_custom_hero_level < 1) {
        snprintf(g_status_message, sizeof(g_status_message), "Custom hero ratio must be finite and between 0 and 10; level must be positive.");
        return;
    }

    if (strchr(g_custom_hero_name, ',') != NULL) {
        snprintf(g_status_message, sizeof(g_status_message), "Hero name cannot contain a comma.");
        return;
    }

    const char* trim_start = g_custom_hero_name;
    while (*trim_start != '\0' && std::isspace((unsigned char)*trim_start)) {
        trim_start++;
    }
    const char* trim_end = trim_start + strlen(trim_start);
    while (trim_end > trim_start && std::isspace((unsigned char)*(trim_end - 1))) {
        trim_end--;
    }
    const size_t trimmed_len = (size_t)(trim_end - trim_start);
    if (trimmed_len == 0) {
        snprintf(g_status_message, sizeof(g_status_message), "Please enter a non-empty hero name.");
        return;
    }
    memmove(g_custom_hero_name, trim_start, trimmed_len);
    g_custom_hero_name[trimmed_len] = '\0';

    for (int i = 0; i < g_custom_hero_count; i++) {
        const char* existing_name = g_custom_heroes[i].name;
        if (strlen(existing_name) != trimmed_len) {
            continue;
        }
        bool same_name = true;
        for (size_t j = 0; j < trimmed_len; j++) {
            if (std::tolower((unsigned char)existing_name[j]) != std::tolower((unsigned char)trim_start[j])) {
                same_name = false;
                break;
            }
        }
        if (same_name) {
            snprintf(g_status_message, sizeof(g_status_message), "A custom hero named '%s' already exists.", existing_name);
            return;
        }
    }

    if (g_custom_hero_count >= MAX_CUSTOM_HEROES) {
        snprintf(g_status_message, sizeof(g_status_message), "Maximum of %d custom heroes reached.", MAX_CUSTOM_HEROES);
        return;
    }

    CustomHero hero;
    memset(&hero, 0, sizeof(hero));
    snprintf(hero.name, sizeof(hero.name), "%s", g_custom_hero_name);
    hero.target_ratio = g_custom_hero_target_ratio;
    hero.level = g_custom_hero_level;

    if (!save_custom_hero(&hero)) {
        snprintf(g_status_message, sizeof(g_status_message), "Failed to save custom hero.");
        return;
    }

    RefreshCustomHeroes();
    g_custom_hero_name[0] = '\0';
    g_custom_hero_target_ratio = 0.04f;
    g_custom_hero_level = 1;
    MarkDataSaved("add_custom_hero");
    snprintf(g_status_message, sizeof(g_status_message), "Custom hero saved successfully.");
}

static void ComputeRatios() {
    analyze_player_data(&g_player, &g_ratio_leader, &g_ratio_colony, &g_ratio_town_archer, &g_ratio_castle);
    g_colony_gold = colony_stats_calculation(&g_player)
        + (g_season_inputs.world1_complete ? (long double)GAME_W1_GOLD_PER_CYCLE : 0.0L);
    g_gold_xp = g_colony_gold * (long double)GAME_IC_XP_SKILL_MULTIPLIER;
}

static bool ParseProgressTimestamp(const char* text, time_t* timestamp, bool* has_time) {
    int year = 0;
    int month = 0;
    int day = 0;
    int hour = 0;
    int minute = 0;
    int second = 0;
    int date_length = 0;
    if (!text || !timestamp || !has_time
        || sscanf(text, "%d-%d-%d%n", &year, &month, &day, &date_length) != 3
        || (text[date_length] != '\0' && text[date_length] != ' ')) {
        return false;
    }

    struct tm parsed_time = {};
    parsed_time.tm_year = year - 1900;
    parsed_time.tm_mon = month - 1;
    parsed_time.tm_mday = day;
    parsed_time.tm_hour = 12;
    parsed_time.tm_isdst = -1;

    *timestamp = mktime(&parsed_time);
    if (*timestamp == (time_t)-1 || parsed_time.tm_year != year - 1900
        || parsed_time.tm_mon != month - 1 || parsed_time.tm_mday != day) {
        return false;
    }

    *has_time = false;
    if (text[date_length] == '\0') {
        return true;
    }
    char trailing = '\0';
    if (sscanf(text + date_length + 1, "%d:%d:%d%c", &hour, &minute, &second, &trailing) != 3
        || hour < 0 || hour > 23 || minute < 0 || minute > 59 || second < 0 || second > 59) {
        return false;
    }
    parsed_time.tm_hour = hour;
    parsed_time.tm_min = minute;
    parsed_time.tm_sec = second;
    *timestamp = mktime(&parsed_time);
    if (*timestamp == (time_t)-1 || parsed_time.tm_year != year - 1900
        || parsed_time.tm_mon != month - 1 || parsed_time.tm_mday != day
        || parsed_time.tm_hour != hour || parsed_time.tm_min != minute || parsed_time.tm_sec != second) {
        return false;
    }
    *has_time = true;
    return true;
}

static HistoricalPaceStats CalculateHistoricalPaceStats(HistoricalPacePeriod period) {
    std::vector<HistoricalPacePoint> points;
    points.reserve((size_t)g_progress_count);
    for (int index = 0; index < g_progress_count; ++index) {
        time_t timestamp = 0;
        bool has_time = false;
        if (ParseProgressTimestamp(g_progress[index].date, &timestamp, &has_time)) {
            points.push_back({(long long)timestamp, g_progress[index].wave, has_time ? 1 : 0});
        }
    }
    HistoricalPaceStats stats = {};
    calculateHistoricalPaceStats(points.data(), (int)points.size(), period, (long long)time(NULL),
        g_pace_stats.wphNoBands, &stats);
    return stats;
}

static long long CurrentUtcSeconds() {
    return (long long)time(NULL);
}

static bool ManualRecordTime(long long* seconds) {
    time_t timestamp = 0;
    bool has_time = false;
    if (!g_has_manual_record || !ParseProgressTimestamp(g_manual_record.last_update, &timestamp, &has_time)) {
        return false;
    }
    *seconds = (long long)timestamp;
    return true;
}

static void RefreshWaveApiState() {
    reset_wave_api_settings(&g_api_settings);
    load_wave_api_settings(&g_api_settings);
    snprintf(g_api_nickname_draft, sizeof(g_api_nickname_draft), "%s", g_api_settings.nickname);
    WaveSample* samples = NULL;
    const int count = load_wave_samples(&samples);
    g_wave_storage_error = count < 0;
    g_wave_samples.clear();
    if (count > 0) {
        g_wave_samples.assign(samples, samples + count);
    }
    free(samples);
}

// levels come from the last record, the wave from the api when newer.
// typed values are never overwritten.
static void ApplyCurrentWave() {
    long long manual_time = 0;
    const bool has_manual = g_has_manual_record && ManualRecordTime(&manual_time);
    const bool form_untouched = g_player.wave == g_player_saved_snapshot.wave;
    resolve_current_wave(has_manual ? 1 : 0, g_manual_record.wave, manual_time,
        g_wave_samples.empty() ? NULL : g_wave_samples.data(), (int)g_wave_samples.size(), &g_current_wave);
    if (g_current_wave.source != CURRENT_WAVE_SOURCE_NONE && form_untouched) {
        g_player.wave = g_current_wave.wave;
        g_player_saved_snapshot.wave = g_player.wave;
    }
    ComputeRatios();
}

static long long LastKnownWave() {
    long long last = g_has_manual_record ? g_manual_record.wave : 0;
    for (const WaveSample& sample : g_wave_samples) {
        last = std::max(last, sample.wave);
    }
    return last;
}

static void StartWaveFetch() {
    if (!validate_wave_api_nickname(g_api_settings.nickname) || g_api_client.busy()) {
        return;
    }
    if (g_api_client.start(g_api_settings.nickname, CurrentUtcSeconds())) {
        g_api_last_request_time = ImGui::GetTime();
        snprintf(g_api_notice, sizeof(g_api_notice), "Updating wave from the game server...");
        g_api_notice_is_warning = false;
    }
}

static void ApplyWaveFetchResult(const WaveApiFetch& fetch) {
    WaveApiSettings api = g_api_settings;
    api.has_last_attempt = 1;
    api.last_attempt_at = CurrentUtcSeconds();
    api.last_status = fetch.status;
    snprintf(api.last_message, sizeof(api.last_message), "%s", fetch.message);
    const WaveSample* new_sample = NULL;
    if (fetch.status == WAVE_API_STATUS_OK) {
        if (fetch.has_season_window) {
            api.has_season_window = 1;
            api.season_start = fetch.season_start;
            api.season_end = fetch.season_end;
        }
        const bool duplicate = !g_wave_samples.empty()
            && g_wave_samples.back().server_time == fetch.sample.server_time;
        const long long last_known = LastKnownWave();
        if (!duplicate && check_wave_not_decreasing(fetch.sample.wave, last_known) == WAVE_API_STATUS_REJECTED) {
            api.last_status = WAVE_API_STATUS_REJECTED;
            snprintf(api.last_message, sizeof(api.last_message),
                "API wave lower than the last recorded one (%lld < %lld): check the nickname or the manual record.",
                fetch.sample.wave, last_known);
        } else if (!duplicate) {
            new_sample = &fetch.sample;
        }
    }
    int added = 0;
    if (!save_wave_api_state(&api, new_sample, &added)) {
        snprintf(g_api_notice, sizeof(g_api_notice), "Could not save the API result to data/settings.json.");
        g_api_notice_is_warning = true;
        return;
    }
    RefreshWaveApiState();
    ApplyCurrentWave();
    g_api_notice_is_warning = api.last_status != WAVE_API_STATUS_OK;
    switch (api.last_status) {
    case WAVE_API_STATUS_OK:
        snprintf(g_api_notice, sizeof(g_api_notice), added ? "Wave updated from the game server."
            : "No new waves since the last update.");
        break;
    case WAVE_API_STATUS_NOT_FOUND:
        snprintf(g_api_notice, sizeof(g_api_notice),
            "Nickname not found in the current season: it may be misspelled, or no waves were played this season yet.");
        break;
    case WAVE_API_STATUS_UNAVAILABLE:
        snprintf(g_api_notice, sizeof(g_api_notice), "API wave not updated (offline). %s", fetch.message);
        break;
    case WAVE_API_STATUS_REJECTED:
        snprintf(g_api_notice, sizeof(g_api_notice), "%s", api.last_message);
        break;
    default:
        snprintf(g_api_notice, sizeof(g_api_notice), "API wave not updated (%s). %s",
            wave_api_status_name(api.last_status), fetch.message);
        break;
    }
}

static void PollWaveFetch() {
    WaveApiFetch fetch = {};
    if (g_api_client.poll(&fetch)) {
        ApplyWaveFetchResult(fetch);
    }
}

static void FormatAge(long long seconds, char* out, size_t out_size) {
    if (seconds < 0) {
        seconds = 0;
    }
    if (seconds < 3600) {
        snprintf(out, out_size, "%lld min ago", seconds / 60);
    } else if (seconds < 48 * 3600) {
        snprintf(out, out_size, "%lld h ago", seconds / 3600);
    } else {
        snprintf(out, out_size, "%lld days ago", seconds / 86400);
    }
}

static bool SavePlayerData() {
    if (!std::isfinite(g_player.recommended_ratios.leader) || g_player.recommended_ratios.leader <= 0.0f || g_player.recommended_ratios.leader > PLAYER_TARGET_RATIO_MAX
        || !std::isfinite(g_player.recommended_ratios.town_archer) || g_player.recommended_ratios.town_archer <= 0.0f || g_player.recommended_ratios.town_archer > PLAYER_TARGET_RATIO_MAX
        || !std::isfinite(g_player.recommended_ratios.castle) || g_player.recommended_ratios.castle <= 0.0f || g_player.recommended_ratios.castle > PLAYER_TARGET_RATIO_MAX) {
        snprintf(g_status_message, sizeof(g_status_message), "Ratios must be finite, greater than 0 and no more than 10.");
        return false;
    }

    time_t now = time(NULL);
    struct tm *t = localtime(&now);
    if (!t || strftime(g_player.last_update, sizeof(g_player.last_update), "%Y-%m-%d %H:%M:%S", t) == 0) {
        snprintf(g_status_message, sizeof(g_status_message), "Failed to generate the current timestamp.");
        return false;
    }
    if (save_player_data(&g_player)) {
        snprintf(g_status_message, sizeof(g_status_message), "Player data saved successfully. Last update: %s", g_player.last_update);
        RefreshProgressHistory();
        g_data_loaded = true;
        g_manual_record = g_player;
        g_has_manual_record = true;
        SnapshotPlayerSavedState();
        ApplyCurrentWave();
        return true;
    } else {
        snprintf(g_status_message, sizeof(g_status_message), "Failed to save player data.");
        return false;
    }
}

static void SaveRecommendedRatios() {
    if (!std::isfinite(g_player.recommended_ratios.leader) || g_player.recommended_ratios.leader <= 0.0f || g_player.recommended_ratios.leader > PLAYER_TARGET_RATIO_MAX ||
        !std::isfinite(g_player.recommended_ratios.town_archer) || g_player.recommended_ratios.town_archer <= 0.0f || g_player.recommended_ratios.town_archer > PLAYER_TARGET_RATIO_MAX ||
        !std::isfinite(g_player.recommended_ratios.castle) || g_player.recommended_ratios.castle <= 0.0f || g_player.recommended_ratios.castle > PLAYER_TARGET_RATIO_MAX) {
        snprintf(g_status_message, sizeof(g_status_message), "Ratios must be finite, greater than 0 and no more than 10.");
        return;
    }

    if (g_player.wave <= 0 || g_player.infinity_castle_level <= 0 || g_player.leader_level <= 0 ||
        g_player.town_archer_level <= 0 || g_player.castle_level <= 0) {
        snprintf(g_status_message, sizeof(g_status_message), "Enter and save valid player data before saving ratios.");
        return;
    }

    // the api never changes csv records.
    const bool wave_from_api = g_current_wave.source == CURRENT_WAVE_SOURCE_API
        && g_has_manual_record && g_player.wave == g_current_wave.wave;
    Player record = g_player;
    if (wave_from_api) {
        record.wave = g_manual_record.wave;
        snprintf(record.last_update, sizeof(record.last_update), "%s", g_manual_record.last_update);
    } else {
        time_t now = time(NULL);
        struct tm *current_time = localtime(&now);
        if (!current_time || strftime(record.last_update, sizeof(record.last_update), "%Y-%m-%d %H:%M:%S", current_time) == 0) {
            snprintf(g_status_message, sizeof(g_status_message), "Failed to generate the current timestamp.");
            return;
        }
    }
    if (replace_last_player_data(&record)) {
        snprintf(g_player.last_update, sizeof(g_player.last_update), "%s", record.last_update);
        g_manual_record = record;
        g_has_manual_record = true;
        RefreshProgressHistory();
        MarkDataSaved("recommended_ratios");
        SnapshotPlayerSavedState();
        snprintf(g_status_message, sizeof(g_status_message), "Recommended ratios saved successfully.");
    } else {
        snprintf(g_status_message, sizeof(g_status_message), "Failed to save recommended ratios. Existing player data was preserved.");
    }
}

static void SaveCustomHeroesFromGui() {
    for (int i = 0; i < g_custom_hero_count; ++i) {
        if (!std::isfinite(g_custom_heroes[i].target_ratio) || g_custom_heroes[i].target_ratio <= 0.0f
            || g_custom_heroes[i].target_ratio > PLAYER_TARGET_RATIO_MAX || g_custom_heroes[i].level < 1) {
            snprintf(g_status_message, sizeof(g_status_message), "Custom hero ratios must be greater than 0 and no more than 10; levels must be positive.");
            return;
        }
    }

    if (!save_custom_heroes(g_custom_heroes, g_custom_hero_count)) {
        snprintf(g_status_message, sizeof(g_status_message), "Failed to save custom heroes.");
        return;
    }

    SnapshotCustomHeroesSavedState();
    MarkDataSaved("custom_heroes");
    snprintf(g_status_message, sizeof(g_status_message), "Custom heroes saved successfully.");
}

static char GetThousandsSeparator()
{
    switch (ActiveUiSettings().thousands_separator) {
    case 1: return ',';
    case 2: return '.';
    case 3: return ' ';
    default: return '\0';
    }
}

static const char* const kOutOfRangeText = NUMBER_FORMAT_OUT_OF_RANGE_TEXT;

static void FormatDisplayNumber(long double value, int decimal_places, char* out, size_t out_size)
{
    format_grouped_number(value, decimal_places, GetThousandsSeparator(),
        ActiveUiSettings().decimal_separator == 1 ? 1 : 0, out, out_size);
}

static void FormatGoldValue(long double amount, char* out, size_t out_size) {
    if (!std::isfinite(amount)) {
        snprintf(out, out_size, "%s", kOutOfRangeText);
        return;
    }
    const int decimals = ActiveUiSettings().decimal_places;
    if (amount >= 1000000000000.0) {
        char number[128];
        FormatDisplayNumber(amount / 1000000000000.0, decimals, number, sizeof(number));
        snprintf(out, out_size, "%s Trillion", number);
    } else if (amount >= 1000000000.0) {
        char number[128];
        FormatDisplayNumber(amount / 1000000000.0, decimals, number, sizeof(number));
        snprintf(out, out_size, "%s Billion", number);
    } else if (amount >= 1000000.0) {
        char number[128];
        FormatDisplayNumber(amount / 1000000.0, decimals, number, sizeof(number));
        snprintf(out, out_size, "%s Million", number);
    } else {
        FormatDisplayNumber(amount, decimals, out, out_size);
    }
}

static void FormatLevelValue(long long value, char* out, size_t out_size) {
    const std::string digits = std::to_string(value);
    const size_t first_digit = digits[0] == '-' ? 1 : 0;
    std::string formatted;
    formatted.reserve(digits.length() + (digits.length() - first_digit) / 3);
    const char thousands_separator = GetThousandsSeparator();
    if (first_digit != 0) {
        formatted.push_back('-');
    }
    for (size_t index = first_digit; index < digits.length(); ++index) {
        if (thousands_separator != '\0' && index > first_digit && (digits.length() - index) % 3 == 0) {
            formatted.push_back(thousands_separator);
        }
        formatted.push_back(digits[index]);
    }
    snprintf(out, out_size, "%s", formatted.c_str());
}

static void FormatGpwResultValue(long double amount, char* out, size_t out_size) {
    if (amount >= 1000000.0) {
        FormatGoldValue(amount, out, out_size);
    } else {
        FormatDisplayNumber(amount, ActiveUiSettings().decimal_places, out, out_size);
    }
}

static void FormatProfitValue(long double amount, char* out, size_t out_size) {
    if (!std::isfinite(amount)) {
        snprintf(out, out_size, "%s", kOutOfRangeText);
        return;
    }
    char number[128];
    const int decimals = ActiveUiSettings().decimal_places;
    if (amount >= 1000000000000.0) {
        FormatDisplayNumber(amount / 1000000000000.0, decimals, number, sizeof(number));
        snprintf(out, out_size, "%sT", number);
    } else if (amount >= 1000000000.0) {
        FormatDisplayNumber(amount / 1000000000.0, decimals, number, sizeof(number));
        snprintf(out, out_size, "%sB", number);
    } else if (amount >= 1000000.0) {
        FormatDisplayNumber(amount / 1000000.0, decimals, number, sizeof(number));
        snprintf(out, out_size, "%sM", number);
    } else if (amount >= 1000.0) {
        FormatDisplayNumber(amount / 1000.0, decimals, number, sizeof(number));
        snprintf(out, out_size, "%sK", number);
    } else {
        FormatDisplayNumber(amount, decimals, out, out_size);
    }
}

static void FormatCompactGoldValue(long double amount, char* out, size_t out_size)
{
    if (!std::isfinite(amount)) {
        snprintf(out, out_size, "%s", kOutOfRangeText);
        return;
    }
    const long double absolute_amount = amount < 0.0L ? -amount : amount;
    const char* sign = amount < 0.0L ? "-" : "";
    char number[128];
    const int decimals = ActiveUiSettings().decimal_places;
    if (absolute_amount >= 1000000000000.0) {
        FormatDisplayNumber(absolute_amount / 1000000000000.0, decimals, number, sizeof(number));
        snprintf(out, out_size, "%s%sT", sign, number);
    } else if (absolute_amount >= 1000000000.0) {
        FormatDisplayNumber(absolute_amount / 1000000000.0, decimals, number, sizeof(number));
        snprintf(out, out_size, "%s%sB", sign, number);
    } else if (absolute_amount >= 1000000.0) {
        FormatDisplayNumber(absolute_amount / 1000000.0, decimals, number, sizeof(number));
        snprintf(out, out_size, "%s%sM", sign, number);
    } else if (absolute_amount >= 1000.0) {
        FormatDisplayNumber(absolute_amount / 1000.0, decimals, number, sizeof(number));
        snprintf(out, out_size, "%s%sK", sign, number);
    } else {
        FormatDisplayNumber(amount, decimals, out, out_size);
    }
}

static const char* GetGoldPowerStatusMessage(GoldPowerStatus status)
{
    switch (status) {
    case GOLD_POWER_INVALID_WAVE: return "Wave must be a finite value greater than zero.";
    case GOLD_POWER_INVALID_PACE: return "The selected WPH source must be a finite value greater than zero.";
    case GOLD_POWER_INVALID_TOTAL_GOLD: return "Total invested gold must be a finite value greater than zero.";
    case GOLD_POWER_INVALID_SAVED_GOLD: return "Saved gold equivalent must be a finite value greater than or equal to zero.";
    case GOLD_POWER_INVALID_TARGET_GOLD: return "Desired gold target must be a finite value greater than or equal to zero.";
    case GOLD_POWER_INVALID_SAVED_TAB_HOURS: return "Saved TAB hours need a non-negative value and a valid pace (RWPH).";
    case GOLD_POWER_CALCULATION_OVERFLOW: return "Gold Power values are too large to calculate safely.";
    default: return "Unable to calculate Gold Power.";
    }
}

static RatioCostTotals CalculateCurrentRatioCostTotals(long double season_pace);

static void DrawGoldPowerSection(long double total_investment, const HistoricalPaceStats& historical_stats)
{
    const bool historical_pace_available = historical_stats.isValid != 0;
    const bool pace_results_available = g_pace_stats.isValid != 0;
    const bool use_calculated_season = g_economy.gp_use_calculated_income != 0;
    const bool selected_pace_available = use_calculated_season
        ? g_season_analysis.is_valid != 0
        : (g_economy.gp_pace_source == ECONOMY_PACE_HISTORICAL ? historical_pace_available : pace_results_available);
    const double selected_wph = g_economy.gp_pace_source == ECONOMY_PACE_HISTORICAL
        ? historical_stats.wavesPerHour
        : g_pace_stats.wph;
    const long double selected_season_pace = use_calculated_season
        ? g_season_analysis.pace
        : (long double)selected_wph * (long double)GAME_SEASON_HOURS;
    const long double selected_season_income = use_calculated_season
        ? g_season_analysis.income_per_season
        : (long double)g_economy.gp_season_income;
    char historical_pace_label[64];
    char pace_results_label[64];
    char historical_pace_text[32];
    char pace_results_text[32];
    FormatDisplayNumber(historical_stats.wavesPerHour, ActiveUiSettings().decimal_places,
        historical_pace_text, sizeof(historical_pace_text));
    FormatDisplayNumber(g_pace_stats.wph, ActiveUiSettings().decimal_places,
        pace_results_text, sizeof(pace_results_text));
    snprintf(historical_pace_label, sizeof(historical_pace_label), "Historical pace  %s WPH", historical_pace_text);
    snprintf(pace_results_label, sizeof(pace_results_label), "Pace results  %s WPH", pace_results_text);

    DrawPanelGap();
    BeginPanel("gold_power_panel");
    DrawSectionHeading(ICON_BOLT, "Gold Power", "GP measures how much gold you have invested in your build\n"
        "relative to your wave. It is a community-created metric.\n\n"
        "Income per season:\n"
        "- use the Season tab estimate, or\n"
        "- enter a manual seasonal income.");
    CheckboxFlag("Use calculated season income and pace", &g_economy.gp_use_calculated_income);
    if (g_economy.gp_use_calculated_income) {
        if (g_season_analysis.is_valid) {
            char income_text[64];
            char season_pace_text[64];
            FormatDisplayNumber(selected_season_income, ActiveUiSettings().decimal_places,
                income_text, sizeof(income_text));
            FormatDisplayNumber((double)g_season_analysis.pace, ActiveUiSettings().decimal_places,
                season_pace_text, sizeof(season_pace_text));
            if (g_season_analysis.has_gab) {
                ImGui::Text("Calculated season income: %s Gold | Pace: %s waves",
                    income_text, season_pace_text);
            } else {
                ImGui::TextColored(UiColors::Warning,
                    "Save GPW samples in Gold Per Wave below to see GP Gain and Max GP.");
            }
        } else {
            ImGui::TextColored(UiColors::Warning, "Complete valid Player Data and Season tab inputs to calculate Gold Power.");
        }
    } else {
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted("WPH source");
    ImGui::SameLine();
    ImGui::SetNextItemWidth(300.0f);
    const char* selected_pace_label = g_economy.gp_pace_source == ECONOMY_PACE_HISTORICAL ? historical_pace_label : pace_results_label;
    if (ImGui::BeginCombo("##gold_power_wph_source", selected_pace_label)) {
        ImGui::BeginDisabled(!historical_pace_available);
        if (ImGui::Selectable(historical_pace_label, g_economy.gp_pace_source == ECONOMY_PACE_HISTORICAL)) {
            g_economy.gp_pace_source = ECONOMY_PACE_HISTORICAL;
        }
        ImGui::EndDisabled();
        ImGui::BeginDisabled(!pace_results_available);
        if (ImGui::Selectable(pace_results_label, g_economy.gp_pace_source == ECONOMY_PACE_RESULTS)) {
            g_economy.gp_pace_source = ECONOMY_PACE_RESULTS;
        }
        ImGui::EndDisabled();
        ImGui::EndCombo();
    }
    ImGui::SetNextItemWidth(360.0f);
    InputNonNegativeInt64("Gold income per season", &g_economy.gp_season_income, nullptr, nullptr);
    }
    CheckboxFlag("Include saved gold equivalent", &g_economy.gp_include_saved_gold);
    if (g_economy.gp_include_saved_gold) {
        ImGui::SetNextItemWidth(360.0f);
        InputNonNegativeInt64("Saved gold equivalent", &g_economy.gp_saved_gold, nullptr, nullptr);
    }
    CheckboxFlag("Include saved TAB hours", &g_economy.gp_include_saved_tab_hours);
    ImGui::SameLine();
    DrawHelpMarker("Unused TAB hours are worth the GAB fee they save.\n\n"
        "Gold per hour = RWPH x 456 x wave");
    if (g_economy.gp_include_saved_tab_hours) {
        ImGui::SetNextItemWidth(360.0f);
        InputNonNegativeDouble("Saved TAB hours", &g_economy.gp_saved_tab_hours, 1.0, 10.0, "%.2f");
    }
    const bool desired_gold_auto_available = g_player.wave > 0 && AllTargetRatiosSet();
    const long double desired_gold_auto = desired_gold_auto_available
        ? CalculateCurrentRatioCostTotals(0.0L).desired_gold : 0.0L;
    {
        char auto_text[64];
        FormatGoldValue(desired_gold_auto, auto_text, sizeof(auto_text));
        if (desired_gold_auto_available) {
            ImGui::Text("Desired gold (from target ratios): %s Gold", auto_text);
        } else {
            ImGui::TextDisabled("Desired gold (from target ratios): %s", kMissingTargetRatiosText);
        }
        ImGui::TextColored(UiColors::Muted,
            "Calculated from your target ratios: you can enter a manual value that replaces it.");
        long long manual_value = g_economy.gp_use_manual_desired_gold ? g_economy.gp_manual_desired_gold
            : (desired_gold_auto >= (long double)LLONG_MAX ? LLONG_MAX : (long long)llroundl(desired_gold_auto));
        ImGui::SetNextItemWidth(360.0f);
        if (InputNonNegativeInt64("Desired gold (manual)", &manual_value, nullptr, nullptr)) {
            g_economy.gp_use_manual_desired_gold = 1;
            g_economy.gp_manual_desired_gold = manual_value;
        }
        ImGui::SameLine();
        ImGui::BeginDisabled(!g_economy.gp_use_manual_desired_gold);
        if (ImGui::Button(ICON_ROTATE_LEFT "  Use automatic")) {
            g_economy.gp_use_manual_desired_gold = 0;
        }
        ImGui::EndDisabled();
        if (g_economy.gp_use_manual_desired_gold) {
            ImGui::TextColored(UiColors::Warning, "Manual desired gold in use.");
        }
    }
    const long double desired_gold = g_economy.gp_use_manual_desired_gold
        ? (long double)g_economy.gp_manual_desired_gold : desired_gold_auto;
    const bool has_desired_gold = g_economy.gp_use_manual_desired_gold || desired_gold_auto > 0.0L;

    GoldPowerInput input = {(long double)g_player.wave, selected_season_pace, total_investment, selected_season_income,
        g_economy.gp_include_saved_gold, (long double)g_economy.gp_saved_gold,
        has_desired_gold ? 1 : 0, desired_gold,
        g_economy.gp_include_saved_tab_hours, g_economy.gp_saved_tab_hours,
        g_pace_stats.isValid ? g_pace_stats.rwphExact : 0.0};
    GoldPowerMetrics metrics = {};
    GoldPowerStatus status = GOLD_POWER_INVALID_PACE;
    if (selected_pace_available) {
        status = calculate_gold_power_metrics(&input, &metrics);
    }
    const bool missing_gpw_samples = use_calculated_season && !g_season_analysis.has_gab;
    const char* missing_income_text = missing_gpw_samples ? "Needs GPW samples" : "Needs season income";
    if (status != GOLD_POWER_OK) {
        ImGui::TextColored(UiColors::Warning, "%s", GetGoldPowerStatusMessage(status));
    } else if (!metrics.has_season_income && !missing_gpw_samples) {
        ImGui::TextColored(UiColors::Warning, "GP Gain and Max GP need a season income greater than zero.");
    }

    ImGui::Spacing();
    ImGui::BeginDisabled(status != GOLD_POWER_OK);
    if (ImGui::BeginTable("gold_power_metrics", 6,
        ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingStretchSame
            | ImGuiTableFlags_NoSavedSettings)) {
        ImGui::TableSetupColumn("GP");
        ImGui::TableSetupColumn("GP + Saved");
        ImGui::TableSetupColumn("GP Loss/Season");
        ImGui::TableSetupColumn("GP Gain");
        ImGui::TableSetupColumn("GP Desired");
        ImGui::TableSetupColumn("Max GP");
        DrawTableHeadersRow(~0u);
        BeginHoverRow("##gp_row_current", ImGui::GetTextLineHeight());
        ImGui::TableSetBgColor(ImGuiTableBgTarget_CellBg,
            ImGui::GetColorU32(UiColors::TableHighlight));
        ImGui::PushFont(GetUiBoldFont());
        char metric_text[64];
        FormatDisplayNumber(metrics.current_power, ActiveUiSettings().decimal_places, metric_text, sizeof(metric_text));
        TableTextRightAligned(metric_text, &UiColors::Info);
        ImGui::PopFont();
        ImGui::TableNextColumn();
        if (metrics.has_power_with_saved_gold) {
            FormatDisplayNumber(metrics.power_with_saved_gold, ActiveUiSettings().decimal_places, metric_text, sizeof(metric_text));
            TableTextRightAligned(metric_text);
        }
        else ImGui::TextDisabled("-");
        ImGui::TableNextColumn();
        FormatDisplayNumber(metrics.power_loss_per_season, ActiveUiSettings().decimal_places, metric_text, sizeof(metric_text));
        TableTextRightAligned(metric_text);
        ImGui::TableNextColumn();
        if (metrics.has_season_income) {
            FormatDisplayNumber(metrics.power_gain, ActiveUiSettings().decimal_places, metric_text, sizeof(metric_text));
            TableTextRightAligned(metric_text);
        } else TableTextRightAligned(missing_income_text, &UiColors::Muted);
        ImGui::TableNextColumn();
        if (metrics.has_target_power) {
            FormatDisplayNumber(metrics.target_power, ActiveUiSettings().decimal_places, metric_text, sizeof(metric_text));
            TableTextRightAligned(metric_text);
        } else ImGui::TextDisabled("-");
        ImGui::TableNextColumn();
        if (metrics.has_season_income) {
            FormatDisplayNumber(metrics.max_power, ActiveUiSettings().decimal_places, metric_text, sizeof(metric_text));
            TableTextRightAligned(metric_text);
        } else TableTextRightAligned(missing_income_text, &UiColors::Muted);

        BeginHoverRow("##gp_row_gap", ImGui::GetTextLineHeight());
        ImGui::TextDisabled("-");
        char gold_gap_text[64];
        ImGui::TableNextColumn();
        if (metrics.has_saved_gold_gap) {
            FormatCompactGoldValue(metrics.saved_gold_gap, gold_gap_text, sizeof(gold_gap_text));
            char gold_gap_display[80];
            snprintf(gold_gap_display, sizeof(gold_gap_display), "%s Gold", gold_gap_text);
            TableTextRightAligned(gold_gap_display);
        } else ImGui::TextDisabled("-");
        ImGui::TableNextColumn();
        FormatDisplayNumber(metrics.power_loss_percent * 100.0, ActiveUiSettings().decimal_places,
            metric_text, sizeof(metric_text));
        char loss_percent_text[72];
        snprintf(loss_percent_text, sizeof(loss_percent_text), "%s%%", metric_text);
        TableTextRightAligned(loss_percent_text);
        ImGui::TableNextColumn();
        if (metrics.has_season_income) {
            FormatDisplayNumber(metrics.power_gain_percent * 100.0, ActiveUiSettings().decimal_places,
                metric_text, sizeof(metric_text));
            char gain_percent_text[72];
            snprintf(gain_percent_text, sizeof(gain_percent_text), "%s%%", metric_text);
            TableTextRightAligned(gain_percent_text);
        } else ImGui::TextDisabled("-");
        ImGui::TableNextColumn();
        if (metrics.has_target_gold_gap) {
            FormatCompactGoldValue(metrics.target_gold_gap, gold_gap_text, sizeof(gold_gap_text));
            if (metrics.target_gold_gap < 0.0) {
                TableTextRightAligned("Target already exceeded", &UiColors::Success);
            } else {
                char target_gap_display[80];
                snprintf(target_gap_display, sizeof(target_gap_display), "%s Gold", gold_gap_text);
                TableTextRightAligned(target_gap_display);
            }
        } else ImGui::TextDisabled("-");
        ImGui::TableNextColumn();
        if (metrics.has_season_income) {
            FormatCompactGoldValue(metrics.max_power_gold_gap, gold_gap_text, sizeof(gold_gap_text));
            char max_gap_display[80];
            snprintf(max_gap_display, sizeof(max_gap_display), "%s Gold", gold_gap_text);
            TableTextRightAligned(max_gap_display);
        } else ImGui::TextDisabled("-");
        ImGui::EndTable();
    }
    ImGui::EndDisabled();
    EndPanel();
}

static void FormatShareText(double fraction, char* out, size_t out_size)
{
    char number[64];
    FormatDisplayNumber(fraction * 100.0, ActiveUiSettings().decimal_places, number, sizeof(number));
    snprintf(out, out_size, "%s%%", number);
}

static std::string FitTextToWidth(const char* text, float max_width)
{
    std::string fitted = text;
    if (ImGui::CalcTextSize(fitted.c_str()).x <= max_width) {
        return fitted;
    }
    while (!fitted.empty()) {
        fitted.pop_back();
        while (!fitted.empty() && (static_cast<unsigned char>(fitted.back()) & 0xC0) == 0x80) {
            fitted.pop_back();   // never split a utf-8 sequence
        }
        if (!fitted.empty() && (static_cast<unsigned char>(fitted.back()) & 0x80) != 0) {
            fitted.pop_back();
        }
        if (ImGui::CalcTextSize((fitted + "...").c_str()).x <= max_width) {
            return fitted + "...";
        }
    }
    return std::string();
}

static void DrawGoldDistributionTooltip(const InvestmentRow& row)
{
    char share[72];
    char gold[64];
    FormatShareText(row.metrics.investment_percent, share, sizeof(share));
    FormatGoldValue(row.metrics.investment_gold, gold, sizeof(gold));
    ImGui::BeginTooltip();
    ImGui::PushFont(GetUiBoldFont());
    ImGui::TextUnformatted(row.name);
    ImGui::PopFont();
    ImGui::TextColored(UiColors::Subheading, "Share: %s", share);
    ImGui::TextColored(UiColors::Subheading, "Investment: %s Gold", gold);
    ImGui::EndTooltip();
}

static void SelectGoldDistributionChart(int style)
{
    if (style == g_app_settings.gold_distribution_chart) {
        return;
    }
    AppSettings updated = g_app_settings;
    updated.gold_distribution_chart = style;
    if (!save_app_settings(&updated)) {
        snprintf(g_status_message, sizeof(g_status_message),
            "Could not save display settings to data/settings.json.");
        return;
    }
    g_app_settings.gold_distribution_chart = style;
    g_settings_draft.gold_distribution_chart = style;
}

static void DrawGoldDistributionBars(const InvestmentRow* rows, const int* order, int count)
{
    if (!ImGui::BeginTable("gold_distribution_bars", 3,
        ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_RowBg | ImGuiTableFlags_Borders)) {
        return;
    }
    ImGui::TableSetupColumn("Category", ImGuiTableColumnFlags_WidthFixed,
        UiTheme::ScaleDimension(150.0f));
    ImGui::TableSetupColumn("Investment", ImGuiTableColumnFlags_WidthStretch);
    ImGui::TableSetupColumn("Share", ImGuiTableColumnFlags_WidthFixed,
        UiTheme::ScaleDimension(80.0f));
    DrawTableHeadersRow(1u << 2);
    for (int rank = 0; rank < count; ++rank) {
        const int index = order[rank];
        const double distribution_percent = rows[index].metrics.investment_percent;
        ImGui::TableNextRow(ImGuiTableRowFlags_None, ImGui::GetFrameHeight());
        HighlightHoveredTableRow();
        ImGui::TableNextColumn();
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(rows[index].name);
        ImGui::TableNextColumn();
        const float bar_height = UiTheme::ScaleDimension(12.0f);
        ImGui::SetCursorPosY(ImGui::GetCursorPosY()
            + (ImGui::GetFrameHeight() - bar_height) * 0.5f);
        ImGui::PushStyleColor(ImGuiCol_PlotHistogram, UiTheme::DataSeriesColor(index));
        ImGui::PushStyleColor(ImGuiCol_FrameBg, UiTheme::SecondaryButtonColor(1));
        ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 0.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, bar_height * 0.5f);
        ImGui::ProgressBar((float)distribution_percent, ImVec2(-1.0f, bar_height), "");
        ImGui::PopStyleVar(2);
        ImGui::PopStyleColor(2);
        ImGui::TableNextColumn();
        ImGui::AlignTextToFramePadding();
        char share_display[72];
        FormatShareText(distribution_percent, share_display, sizeof(share_display));
        TableTextRightAligned(share_display);
    }
    ImGui::EndTable();
}

static void DrawGoldDistributionHistogram(const InvestmentRow* rows, const int* order, int count)
{
    double largest = 0.0;
    for (int rank = 0; rank < count; ++rank) {
        largest = std::max(largest, (double)rows[order[rank]].metrics.investment_percent);
    }
    const double axis_max = std::min(1.0, std::max(0.1, std::ceil(largest * 10.0 - 1e-9) / 10.0));
    const int grid_steps = 4;

    ImDrawList* draw_list = ImGui::GetWindowDrawList();
    const ImVec2 origin = ImGui::GetCursorScreenPos();
    const float width = ImGui::GetContentRegionAvail().x;
    const float line_height = ImGui::GetTextLineHeight();
    const float plot_height = UiTheme::ScaleDimension(230.0f);
    const float axis_width = ImGui::CalcTextSize("100%").x + UiTheme::ScaleDimension(10.0f);
    const float top = origin.y + line_height + UiTheme::ScaleDimension(8.0f);
    const float bottom = top + plot_height;
    const float left = origin.x + axis_width;
    const float right = origin.x + width;
    const float total_height = bottom - origin.y + line_height + UiTheme::ScaleDimension(12.0f);

    const ImU32 grid_color = ImGui::GetColorU32(UiColors::Divider);
    const ImU32 axis_text_color = ImGui::GetColorU32(UiColors::Muted);
    for (int step = 0; step <= grid_steps; ++step) {
        const float y = bottom - plot_height * static_cast<float>(step) / grid_steps;
        draw_list->AddLine(ImVec2(left, y), ImVec2(right, y),
            step == 0 ? ImGui::GetColorU32(UiColors::BorderStrong) : grid_color, 1.0f);
        char label[72];
        FormatShareText(axis_max * step / grid_steps, label, sizeof(label));
        const ImVec2 label_size = ImGui::CalcTextSize(label);
        draw_list->AddText(ImVec2(left - label_size.x - UiTheme::ScaleDimension(8.0f),
            y - label_size.y * 0.5f), axis_text_color, label);
    }

    const float slot = (right - left) / static_cast<float>(std::max(count, 1));
    const float bar_width = std::min(slot * 0.62f, UiTheme::ScaleDimension(76.0f));
    const ImVec2 mouse = ImGui::GetIO().MousePos;
    const bool window_hovered = ImGui::IsWindowHovered();
    for (int rank = 0; rank < count; ++rank) {
        const int index = order[rank];
        const double share = rows[index].metrics.investment_percent;
        const float slot_left = left + slot * rank;
        const float center = slot_left + slot * 0.5f;
        const bool hovered = window_hovered
            && ImGui::IsMouseHoveringRect(ImVec2(slot_left, top), ImVec2(slot_left + slot, bottom + line_height + UiTheme::ScaleDimension(8.0f)));
        if (hovered) {
            draw_list->AddRectFilled(ImVec2(slot_left + 1.0f, top), ImVec2(slot_left + slot - 1.0f, bottom),
                ImGui::GetColorU32(UiColors::TableRowHover), UiTheme::ScaleDimension(4.0f));
        }
        const float bar_top = bottom - plot_height * static_cast<float>(std::min(1.0, share / axis_max));
        if (bottom - bar_top >= 1.0f) {
            ImVec4 color = UiTheme::DataSeriesColor(index);
            if (hovered) {
                color = UiTheme::Mix(color, UiColors::Heading, 0.15f);
            }
            draw_list->AddRectFilled(ImVec2(center - bar_width * 0.5f, bar_top),
                ImVec2(center + bar_width * 0.5f, bottom), ImGui::GetColorU32(color),
                std::min(UiTheme::ScaleDimension(5.0f), bar_width * 0.5f), ImDrawFlags_RoundCornersTop);
        }
        char share_text[72];
        FormatShareText(share, share_text, sizeof(share_text));
        const ImVec2 share_size = ImGui::CalcTextSize(share_text);
        if (share_size.x <= slot - 2.0f) {
            draw_list->AddText(ImVec2(center - share_size.x * 0.5f,
                bar_top - share_size.y - UiTheme::ScaleDimension(4.0f)),
                ImGui::GetColorU32(UiColors::Heading), share_text);
        }
        const std::string name = FitTextToWidth(rows[index].name, slot - UiTheme::ScaleDimension(6.0f));
        const ImVec2 name_size = ImGui::CalcTextSize(name.c_str());
        draw_list->AddText(ImVec2(center - name_size.x * 0.5f, bottom + UiTheme::ScaleDimension(6.0f)),
            ImGui::GetColorU32(hovered ? UiColors::Heading : UiColors::Subheading), name.c_str());
        if (hovered && mouse.x >= 0.0f) {
            DrawGoldDistributionTooltip(rows[index]);
        }
    }
    ImGui::Dummy(ImVec2(width, total_height));
}

// returns the hovered slice or -1. inner_radius > 0 draws a donut.
static int DrawPieChart(const double* shares, const ImVec4* colors, int count, float radius, float area,
    int highlighted, float inner_radius = 0.0f)
{
    double total = 0.0;
    for (int index = 0; index < count; ++index) {
        total += std::max(0.0, shares[index]);
    }
    ImDrawList* draw_list = ImGui::GetWindowDrawList();
    const ImVec2 origin = ImGui::GetCursorScreenPos();
    const ImVec2 center(origin.x + area * 0.5f, origin.y + area * 0.5f);
    const float pi = 3.14159265358979f;
    const float start_angle = -pi * 0.5f;
    if (total <= 0.0) {
        ImGui::Dummy(ImVec2(area, area));
        return -1;
    }

    int hovered = -1;
    const ImVec2 mouse = ImGui::GetIO().MousePos;
    const float dx = mouse.x - center.x;
    const float dy = mouse.y - center.y;
    const float distance_squared = dx * dx + dy * dy;
    if (ImGui::IsWindowHovered() && distance_squared <= radius * radius
        && distance_squared >= inner_radius * inner_radius) {
        float angle = std::atan2(dy, dx) - start_angle;
        while (angle < 0.0f) angle += 2.0f * pi;
        const double fraction = angle / (2.0f * pi);
        double cumulative = 0.0;
        for (int index = 0; index < count; ++index) {
            cumulative += std::max(0.0, shares[index]) / total;
            if (fraction <= cumulative) {
                hovered = index;
                break;
            }
        }
    }
    const int highlighted_index = hovered >= 0 ? hovered : highlighted;

    double cumulative = 0.0;
    for (int index = 0; index < count; ++index) {
        const double share = std::max(0.0, shares[index]) / total;
        const float a0 = start_angle + static_cast<float>(cumulative) * 2.0f * pi;
        cumulative += share;
        const float a1 = start_angle + static_cast<float>(cumulative) * 2.0f * pi;
        if (a1 - a0 <= 0.0001f) {
            continue;
        }
        const float slice_radius = index == highlighted_index ? radius + UiTheme::ScaleDimension(6.0f) : radius;
        const ImU32 color = ImGui::GetColorU32(colors[index]);
        const int segments = std::max(4, static_cast<int>((a1 - a0) / (2.0f * pi) * 128.0f));
        if (a1 - a0 >= 2.0f * pi - 0.0001f) {
            draw_list->AddCircleFilled(center, slice_radius, color, 128);
            continue;
        }
        draw_list->PathLineTo(center);
        draw_list->PathArcTo(center, slice_radius, a0, a1, segments);
        if (a1 - a0 <= pi) {
            draw_list->PathFillConvex(color);
        } else {
            draw_list->PathFillConcave(color);
        }
    }
    if (count > 1) {
        cumulative = 0.0;
        const ImU32 separator = ImGui::GetColorU32(UiColors::PanelBg);
        for (int index = 0; index < count; ++index) {
            const double share = std::max(0.0, shares[index]) / total;
            if (share <= 0.0 || share >= 0.9999) {
                cumulative += share;
                continue;
            }
            const float angle = start_angle + static_cast<float>(cumulative) * 2.0f * pi;
            cumulative += share;
            const float edge = radius + UiTheme::ScaleDimension(7.0f);
            draw_list->AddLine(center, ImVec2(center.x + std::cos(angle) * edge,
                center.y + std::sin(angle) * edge), separator, UiTheme::ScaleDimension(2.0f));
        }
    }
    if (inner_radius > 0.0f) {
        draw_list->AddCircleFilled(center, inner_radius, ImGui::GetColorU32(UiColors::PanelBg), 96);
    }
    ImGui::Dummy(ImVec2(area, area));
    return hovered;
}

static void DrawGoldDistributionPie(const InvestmentRow* rows, const int* order, int count)
{
    static int s_legend_hovered = -1;
    double total = 0.0;
    for (int rank = 0; rank < count; ++rank) {
        total += std::max(0.0, (double)rows[order[rank]].metrics.investment_percent);
    }
    if (total <= 0.0) {
        ImGui::TextDisabled("No investment to display yet.");
        s_legend_hovered = -1;
        return;
    }

    const float radius = UiTheme::ScaleDimension(130.0f);
    const float pie_area = radius * 2.0f + UiTheme::ScaleDimension(24.0f);
    if (!ImGui::BeginTable("gold_distribution_pie_layout", 2, ImGuiTableFlags_SizingFixedFit)) {
        return;
    }
    ImGui::TableSetupColumn("##pie", ImGuiTableColumnFlags_WidthFixed, pie_area);
    ImGui::TableSetupColumn("##legend", ImGuiTableColumnFlags_WidthStretch);
    ImGui::TableNextRow();

    ImGui::TableNextColumn();
    double shares[36] = {};
    ImVec4 colors[36];
    for (int rank = 0; rank < count; ++rank) {
        shares[rank] = rows[order[rank]].metrics.investment_percent;
        colors[rank] = UiTheme::DataSeriesColor(order[rank]);
    }
    const int hovered_rank = DrawPieChart(shares, colors, count, radius, pie_area, s_legend_hovered);
    if (hovered_rank >= 0) {
        DrawGoldDistributionTooltip(rows[order[hovered_rank]]);
    }

    ImGui::TableNextColumn();
    s_legend_hovered = -1;
    if (ImGui::BeginTable("gold_distribution_legend", 2,
        ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerH)) {
        ImGui::TableSetupColumn("Category", ImGuiTableColumnFlags_WidthStretch, 1.0f);
        ImGui::TableSetupColumn("Share", ImGuiTableColumnFlags_WidthFixed,
            UiTheme::ScaleDimension(90.0f));
        DrawTableHeadersRow(1u << 1);
        for (int rank = 0; rank < count; ++rank) {
            const int index = order[rank];
            ImGui::TableNextRow(ImGuiTableRowFlags_None, ImGui::GetFrameHeight());
            HighlightHoveredTableRow();
            if (rank == hovered_rank) {
                ImGui::TableSetBgColor(ImGuiTableBgTarget_RowBg1,
                    ImGui::GetColorU32(UiColors::TableRowHover));
            }
            ImGui::TableNextColumn();
            ImGui::AlignTextToFramePadding();
            const ImVec2 cursor = ImGui::GetCursorScreenPos();
            const float swatch = UiTheme::ScaleDimension(12.0f);
            const float swatch_y = cursor.y + (ImGui::GetFrameHeight() - swatch) * 0.5f;
            ImGui::GetWindowDrawList()->AddRectFilled(ImVec2(cursor.x, swatch_y),
                ImVec2(cursor.x + swatch, swatch_y + swatch),
                ImGui::GetColorU32(UiTheme::DataSeriesColor(index)), UiTheme::ScaleDimension(3.0f));
            ImGui::SetCursorScreenPos(ImVec2(cursor.x + swatch + UiTheme::ScaleDimension(10.0f), cursor.y));
            ImGui::TextUnformatted(rows[index].name);
            ImGui::TableNextColumn();
            char share_text[72];
            FormatShareText(rows[index].metrics.investment_percent, share_text, sizeof(share_text));
            TableTextRightAligned(share_text);
            if (ImGui::TableGetHoveredRow() == ImGui::TableGetRowIndex()) {
                s_legend_hovered = rank;
            }
        }
        ImGui::EndTable();
    }
    ImGui::EndTable();
}

static void DrawGoldDistributionChart(const InvestmentRow* rows, int row_count)
{
    const ImVec2 heading_start = ImGui::GetCursorScreenPos();
    const float heading_right = heading_start.x + ImGui::GetContentRegionAvail().x;
    ImGui::PushFont(GetUiHeaderFont());
    const float heading_line = ImGui::GetTextLineHeight();
    ImGui::PopFont();
    DrawSectionHeading(ICON_CHART_PIE, "Gold Distribution");
    const ImVec2 after_heading = ImGui::GetCursorScreenPos();

    struct ChartStyleOption { int style; const char* icon; const char* label; };
    static const ChartStyleOption kOptions[] = {
        {GOLD_DISTRIBUTION_CHART_BARS, ICON_CHART_BAR, "Bars"},
        {GOLD_DISTRIBUTION_CHART_HISTOGRAM, ICON_CHART_COLUMN, "Histogram"},
        {GOLD_DISTRIBUTION_CHART_PIE, ICON_CHART_PIE, "Pie"},
    };
    const float gap = UiTheme::ScaleDimension(4.0f);
    const float padding = ImGui::GetStyle().FramePadding.x;
    char labels[3][64];
    float widths[3];
    float selector_width = 0.0f;
    for (int option = 0; option < 3; ++option) {
        snprintf(labels[option], sizeof(labels[option]), "%s  %s##gold_chart_%d",
            kOptions[option].icon, kOptions[option].label, option);
        widths[option] = ImGui::CalcTextSize(labels[option], nullptr, true).x + padding * 2.0f;
        selector_width += widths[option] + (option > 0 ? gap : 0.0f);
    }
    ImGui::SetCursorScreenPos(ImVec2(std::max(heading_start.x, heading_right - selector_width),
        heading_start.y + (heading_line - ImGui::GetFrameHeight()) * 0.5f));
    const int current = g_app_settings.gold_distribution_chart;
    for (int option = 0; option < 3; ++option) {
        if (option > 0) {
            ImGui::SameLine(0.0f, gap);
        }
        if (DrawSegmentButton(labels[option], current == kOptions[option].style,
                ImVec2(widths[option], 0.0f))) {
            SelectGoldDistributionChart(kOptions[option].style);
        }
    }
    ImGui::SetCursorScreenPos(after_heading);

    int order[36] = {};
    bool rendered[36] = {};
    const int count = std::min(row_count, 36);
    for (int rank = 0; rank < count; ++rank) {
        int index = -1;
        for (int candidate = 0; candidate < count; ++candidate) {
            if (!rendered[candidate] && (index < 0
                || rows[candidate].metrics.investment_percent > rows[index].metrics.investment_percent)) {
                index = candidate;
            }
        }
        rendered[index] = true;
        order[rank] = index;
    }

    switch (current) {
    case GOLD_DISTRIBUTION_CHART_HISTOGRAM:
        DrawGoldDistributionHistogram(rows, order, count);
        break;
    case GOLD_DISTRIBUTION_CHART_PIE:
        DrawGoldDistributionPie(rows, order, count);
        break;
    default:
        DrawGoldDistributionBars(rows, order, count);
        break;
    }
}

static void DrawInvestmentAndCostSection() {
    InvestmentRow rows[36] = {};
    int row_count = 0;
    HistoricalPaceStats historical_stats = CalculateHistoricalPaceStats(HISTORICAL_PACE_ALL_TIME);
    const bool historical_pace_available = historical_stats.isValid != 0;
    const bool pace_results_available = g_pace_stats.isValid != 0;
    const bool season_pace_available = g_season_analysis.is_valid != 0;
    const bool pace_available = g_economy.investment_pace_source == ECONOMY_PACE_HISTORICAL ? historical_pace_available
        : g_economy.investment_pace_source == ECONOMY_PACE_RESULTS ? pace_results_available
        : season_pace_available;
    const double season_pace_wph = (double)(g_season_analysis.pace / GAME_SEASON_HOURS);
    const double pace_wph = !pace_available ? 0.0
        : g_economy.investment_pace_source == ECONOMY_PACE_HISTORICAL ? historical_stats.wavesPerHour
        : g_economy.investment_pace_source == ECONOMY_PACE_RESULTS ? g_pace_stats.wph
        : season_pace_wph;
    BeginPanel("investment_cost_panel");
    DrawSectionHeading(ICON_SACK_DOLLAR, "Investment & Cost", "Investment (Gold)\n"
        "Total gold already spent on this unit.\n\n"
        "Investment %\n"
        "This unit's share of the total gold spent.\n\n"
        "Cost to Target (now)\n"
        "Gold needed to reach your target ratio right now.\n\n"
        "Cost to Target (next period)\n"
        "Gold needed to stay on target after the projection window,\n"
        "based on the selected WPH source.");
    ImGui::Spacing();
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted("WPH source");
    ImGui::SameLine();
    ImGui::SetNextItemWidth(300.0f);
    char historical_pace_label[64];
    char pace_results_label[64];
    char season_pace_label[64];
    char historical_pace_text[32];
    char pace_results_text[32];
    char season_pace_text[32];
    FormatDisplayNumber(historical_stats.wavesPerHour, ActiveUiSettings().decimal_places,
        historical_pace_text, sizeof(historical_pace_text));
    FormatDisplayNumber(g_pace_stats.wph, ActiveUiSettings().decimal_places,
        pace_results_text, sizeof(pace_results_text));
    FormatDisplayNumber(season_pace_wph, ActiveUiSettings().decimal_places,
        season_pace_text, sizeof(season_pace_text));
    snprintf(historical_pace_label, sizeof(historical_pace_label), "Historical pace  %s WPH", historical_pace_text);
    snprintf(pace_results_label, sizeof(pace_results_label), "Pace results  %s WPH", pace_results_text);
    snprintf(season_pace_label, sizeof(season_pace_label), "Season model pace  %s WPH", season_pace_text);
    const char* selected_pace_label = g_economy.investment_pace_source == ECONOMY_PACE_HISTORICAL ? historical_pace_label
        : g_economy.investment_pace_source == ECONOMY_PACE_RESULTS ? pace_results_label : season_pace_label;
    if (ImGui::BeginCombo("##investment_wph_source", selected_pace_label)) {
        ImGui::BeginDisabled(!season_pace_available);
        if (ImGui::Selectable(season_pace_label, g_economy.investment_pace_source == ECONOMY_PACE_SEASON_MODEL)) {
            g_economy.investment_pace_source = ECONOMY_PACE_SEASON_MODEL;
        }
        ImGui::EndDisabled();
        ImGui::BeginDisabled(!historical_pace_available);
        if (ImGui::Selectable(historical_pace_label, g_economy.investment_pace_source == ECONOMY_PACE_HISTORICAL)) {
            g_economy.investment_pace_source = ECONOMY_PACE_HISTORICAL;
        }
        ImGui::EndDisabled();
        ImGui::BeginDisabled(!pace_results_available);
        if (ImGui::Selectable(pace_results_label, g_economy.investment_pace_source == ECONOMY_PACE_RESULTS)) {
            g_economy.investment_pace_source = ECONOMY_PACE_RESULTS;
        }
        ImGui::EndDisabled();
        ImGui::EndCombo();
    }
    DrawHelpMarker("Season model pace\n"
        "The season pace from the Season tab model (closed hours,\n"
        "Dragon/HM, IC kills, skips, bands only during TAB).\n"
        "With 5 projection days the projected wave is wave + pace.\n\n"
        "Historical pace\n"
        "The actual WPH from your saved Player Data history.\n\n"
        "Pace results\n"
        "The displayed WPH (bands included): it overestimates a whole season.\n\n"
        "The selected value is used only for Cost to Target (next period).");
    ImGui::SameLine(0.0f, UiTheme::ScaleDimension(24.0f));
    ImGui::SetNextItemWidth(220.0f);
    ImGui::InputInt("Projection Days", &g_economy.projection_days, 1, 1);
    if (g_economy.projection_days < 1) {
        g_economy.projection_days = 1;
    }
    const double projection_hours = g_economy.projection_days * 24.0;

    rows[row_count++] = {"Leader", calculate_investment_metrics(UNIT_TYPE_LEADER, g_player.leader_level,
        g_player.recommended_ratios.leader, g_player.wave, pace_wph, projection_hours),
        IsTargetRatioSet(g_player.recommended_ratios.leader)};
    rows[row_count++] = {"Town Archer", calculate_investment_metrics(UNIT_TYPE_TOWN_ARCHERS,
        g_player.town_archer_level, g_player.recommended_ratios.town_archer, g_player.wave, pace_wph, projection_hours),
        IsTargetRatioSet(g_player.recommended_ratios.town_archer)};
    rows[row_count++] = {"Castle", calculate_investment_metrics(UNIT_TYPE_CASTLE, g_player.castle_level,
        g_player.recommended_ratios.castle, g_player.wave, pace_wph, projection_hours),
        IsTargetRatioSet(g_player.recommended_ratios.castle)};
    for (int index = 0; index < g_custom_hero_count; ++index) {
        rows[row_count].name = g_custom_heroes[index].name;
        rows[row_count].metrics = calculate_investment_metrics(UNIT_TYPE_CUSTOM_HERO, g_custom_heroes[index].level,
            g_custom_heroes[index].target_ratio, g_player.wave, pace_wph, projection_hours);
        rows[row_count].has_target = IsTargetRatioSet(g_custom_heroes[index].target_ratio);
        row_count++;
    }
    const bool all_targets_set = AllTargetRatiosSet();

    InvestmentMetrics metrics[36] = {};
    for (int index = 0; index < row_count; ++index) {
        metrics[index] = rows[index].metrics;
    }
    calculate_investment_percentages(metrics, row_count);
    for (int index = 0; index < row_count; ++index) {
        rows[index].metrics.investment_percent = metrics[index].investment_percent;
    }

    long double total_investment = 0.0L;
    long double total_now = 0.0L;
    long double total_next_period = 0.0L;
    for (int index = 0; index < row_count; ++index) {
        total_investment += rows[index].metrics.investment_gold;
        total_now += rows[index].metrics.cost_to_target_now;
        total_next_period += rows[index].metrics.cost_to_target_next_period;
    }

    if (!pace_available) {
        ImGui::TextColored(UiColors::Muted,
            "The selected WPH source is unavailable. Configure Pace Results or save enough Player Data history.");
    } else {
        char pace_text[64];
        FormatDisplayNumber(pace_wph, ActiveUiSettings().decimal_places, pace_text, sizeof(pace_text));
        ImGui::Text("Selected pace: %s WPH", pace_text);
    }

    ImGui::PushStyleColor(ImGuiCol_TableRowBgAlt, UiTheme::AlternateRowColor());
    // right-aligned text must not feed back into the column widths.
    if (ImGui::BeginTable("investment_cost_table", 5,
        ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingStretchSame
            | ImGuiTableFlags_NoSavedSettings | ImGuiTableFlags_ScrollY,
        ImVec2(0.0f, FittedTableHeight(row_count, UiTheme::ScaleDimension(320.0f))))) {
        ImGui::TableSetupScrollFreeze(0, 1);
        ImGui::TableSetupColumn("Unit");
        ImGui::TableSetupColumn("Investment (Gold)");
        ImGui::TableSetupColumn("Investment %");
        ImGui::TableSetupColumn("Cost to Target (now)");
        ImGui::TableSetupColumn("Cost to Target (next period)");
        DrawNumericTableHeadersRow();
        for (int index = 0; index < row_count; ++index) {
            char investment[64];
            char cost_now[64];
            char cost_next[64];
            FormatGoldValue(rows[index].metrics.investment_gold, investment, sizeof(investment));
            FormatGoldValue(rows[index].metrics.cost_to_target_now, cost_now, sizeof(cost_now));
            FormatGoldValue(rows[index].metrics.cost_to_target_next_period, cost_next, sizeof(cost_next));
            BeginHoverRow(("##investment_row_" + std::to_string(index)).c_str(), ImGui::GetTextLineHeight());
            ImGui::Text("%s", rows[index].name);
            ImGui::TableNextColumn(); TableTextRightAligned(investment);
            char share_text[64];
            FormatDisplayNumber(rows[index].metrics.investment_percent * 100.0,
                ActiveUiSettings().decimal_places, share_text, sizeof(share_text));
            char share_display[72];
            snprintf(share_display, sizeof(share_display), "%s %%", share_text);
            ImGui::TableNextColumn(); TableTextRightAligned(share_display);
            ImGui::TableNextColumn();
            if (rows[index].has_target) {
                TableTextRightAligned(cost_now);
            } else {
                TableTextRightAligned("Set ratio", &UiColors::Muted);
            }
            ImGui::TableNextColumn();
            if (!rows[index].has_target) {
                TableTextRightAligned("Set ratio", &UiColors::Muted);
            } else if (pace_available) {
                TableTextRightAligned(cost_next);
            } else {
                TableTextRightAligned("N/A", &UiColors::Muted);
            }
        }
        ImGui::EndTable();
    }
    ImGui::PopStyleColor();
    EndPanel();

    DrawPanelGap();
    BeginPanel("gold_distribution_panel");
    DrawGoldDistributionChart(rows, row_count);
    {
        char investment_total[64];
        char now_total[64];
        char next_total[64];
        FormatGoldValue(total_investment, investment_total, sizeof(investment_total));
        FormatGoldValue(total_now, now_total, sizeof(now_total));
        FormatGoldValue(total_next_period, next_total, sizeof(next_total));
        ImGui::Spacing();
        ImGui::Text("Total invested: %s Gold", investment_total);
        if (!all_targets_set) {
            ImGui::TextDisabled("Total cost to target: %s", kMissingTargetRatiosText);
        } else {
            ImGui::Text("Total cost to target now: %s Gold", now_total);
            if (pace_available) {
                ImGui::Text("Total cost to target next period: %s Gold", next_total);
            } else {
                ImGui::TextDisabled("Total cost to target next period: N/A");
            }
        }
    }
    EndPanel();

    DrawGoldPowerSection(total_investment, historical_stats);
}

static void DrawCurrentWaveSource() {
    if (g_data_loaded && !player_values_follow_save_rules(&g_player_saved_snapshot)) {
        ImGui::TextColored(UiColors::Warning,
            "The saved record has values the app would not save (a wave or level of 0, or a ratio above 10). Check them and save again.");
    }
    if (g_current_wave.source == CURRENT_WAVE_SOURCE_NONE) {
        return;
    }
    char wave_text[32];
    FormatLevelValue(g_current_wave.wave, wave_text, sizeof(wave_text));
    if (g_current_wave.source == CURRENT_WAVE_SOURCE_API) {
        char age_text[32];
        FormatAge(CurrentUtcSeconds() - g_current_wave.time, age_text, sizeof(age_text));
        ImGui::TextColored(UiColors::Info, "Wave %s \xC2\xB7 API \xC2\xB7 recorded %s", wave_text, age_text);
    } else {
        ImGui::TextColored(UiColors::Muted, "Wave %s \xC2\xB7 manual", wave_text);
    }
    if (g_current_wave.levels_older_than_wave) {
        ImGui::TextColored(UiColors::Warning, "Levels from %s", g_manual_record.last_update);
        ImGui::SameLine();
        DrawHelpMarker("Ratios use these levels with the newer API wave.\n\n"
            "They can look lower than they really are\n"
            "until you save your current levels.");
    }
}

static void DrawWaveApiPanel() {
    BeginPanel("wave_api_panel");
    DrawSectionHeading(ICON_LINK, "In-game name",
        "Optional.\n\n"
        "With your in-game name, the app reads your current wave\n"
        "from the official Grow Castle API once at launch, in the background.\n\n"
        "Only the wave is read: your levels and player_data.csv\n"
        "are never changed.\n\n"
        "If the game server cannot be reached,\n"
        "the app keeps using your saved data.");

    const ImGuiStyle& style = ImGui::GetStyle();
    const float row_start_x = ImGui::GetCursorPosX();
    const float row_width = ImGui::GetContentRegionAvail().x;

    ImGui::SetNextItemWidth(UiTheme::ScaleDimension(260.0f));
    ImGui::InputTextWithHint("##in_game_name", "Your in-game name", g_api_nickname_draft,
        sizeof(g_api_nickname_draft));
    const bool nickname_changed = strcmp(g_api_nickname_draft, g_api_settings.nickname) != 0;
    const bool nickname_valid = g_api_nickname_draft[0] == '\0' || validate_wave_api_nickname(g_api_nickname_draft);
    ImGui::SameLine();
    ImGui::BeginDisabled(!nickname_changed || !nickname_valid || g_api_nickname_draft[0] == '\0');
    if (ImGui::Button(ICON_FLOPPY_DISK "  Save")) {
        WaveApiSettings api = g_api_settings;
        snprintf(api.nickname, sizeof(api.nickname), "%s", g_api_nickname_draft);
        if (save_wave_api_state(&api, NULL, NULL)) {
            RefreshWaveApiState();
            StartWaveFetch();
        } else {
            snprintf(g_status_message, sizeof(g_status_message), "Could not save the in-game name.");
        }
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::BeginDisabled(g_api_settings.nickname[0] == '\0');
    if (ImGui::Button(ICON_XMARK "  Clear")) {
        WaveApiSettings api = g_api_settings;
        api.nickname[0] = '\0';
        if (save_wave_api_state(&api, NULL, NULL)) {
            RefreshWaveApiState();
            g_api_notice[0] = '\0';
        }
    }
    ImGui::EndDisabled();

    if (g_api_settings.nickname[0] != '\0') {
        const double since_last = ImGui::GetTime() - g_api_last_request_time;
        const bool cooling_down = since_last < (double)WAVE_API_REFRESH_COOLDOWN_S;
        char button_label[64];
        if (cooling_down && !g_api_client.busy()) {
            snprintf(button_label, sizeof(button_label), ICON_ROTATE_LEFT "  Update Wave (%ds)###update_wave",
                (int)std::ceil((double)WAVE_API_REFRESH_COOLDOWN_S - since_last));
        } else {
            snprintf(button_label, sizeof(button_label), ICON_ROTATE_LEFT "  Update Wave###update_wave");
        }
        const char* checkbox_label = "Update at launch";
        const float checkbox_width = ImGui::GetFrameHeight() + style.ItemInnerSpacing.x
            + ImGui::CalcTextSize(checkbox_label).x;
        const float button_width = ImGui::CalcTextSize(ICON_ROTATE_LEFT "  Update Wave (10s)").x
            + style.FramePadding.x * 2.0f;
        const float right_width = checkbox_width + style.ItemSpacing.x + button_width;
        const float right_x = row_start_x + row_width - right_width;
        ImGui::SameLine();
        if (ImGui::GetCursorPosX() < right_x) {
            ImGui::SetCursorPosX(right_x);
        }
        bool fetch_on_launch = g_api_settings.fetch_on_launch != 0;
        if (ImGui::Checkbox(checkbox_label, &fetch_on_launch)) {
            WaveApiSettings api = g_api_settings;
            api.fetch_on_launch = fetch_on_launch ? 1 : 0;
            if (save_wave_api_state(&api, NULL, NULL)) {
                RefreshWaveApiState();
            }
        }
        ImGui::SameLine();
        ImGui::BeginDisabled(g_api_client.busy() || cooling_down);
        if (ImGui::Button(button_label, ImVec2(button_width, 0.0f))) {
            StartWaveFetch();
        }
        ImGui::EndDisabled();
    }

    if (!wave_api_http_available()) {
        ImGui::TextColored(UiColors::Muted, "Not available in this build: no HTTP client on this platform.");
    }
    if (!nickname_valid) {
        ImGui::TextColored(UiColors::Warning, "The in-game name must be 2-40 characters, without control characters.");
    }
    if (g_api_notice[0]) {
        ImGui::TextColored(g_api_notice_is_warning ? UiColors::Warning : UiColors::Muted, "%s", g_api_notice);
    }
    if (g_wave_storage_error) {
        ImGui::TextColored(UiColors::Danger, "Saved wave samples could not be loaded; check data/settings.json.");
    }
    EndPanel();
}

static void DrawPlayerDataTab() {
    DrawWaveApiPanel();
    DrawPanelGap();
    if (ImGui::BeginTable("player_data_layout", 2, ImGuiTableFlags_SizingStretchProp)) {
        ImGui::TableSetupColumn("Input", ImGuiTableColumnFlags_WidthStretch, 0.55f);
        ImGui::TableSetupColumn("Display", ImGuiTableColumnFlags_WidthStretch, 0.45f);
        ImGui::TableNextRow();

        ImGui::TableSetColumnIndex(0);
    BeginPanel("player_input_panel");
        DrawSectionHeading(ICON_PEN_TO_SQUARE, "Update Progress");
        ImGui::Spacing();

        DrawLevelInput("Wave", "player_wave", &g_player.wave);
        if (g_player.wave < 1) g_player.wave = 1;
        DrawLevelInput("Infinity Castle Level", "player_ic_level", &g_player.infinity_castle_level);
        if (g_player.infinity_castle_level < 0) g_player.infinity_castle_level = 0;
        DrawLevelInput("Leader Level", "player_leader_level", &g_player.leader_level);
        if (g_player.leader_level < 0) g_player.leader_level = 0;
        DrawLevelInput("Town Archer Level", "player_archer_level", &g_player.town_archer_level);
        if (g_player.town_archer_level < 0) g_player.town_archer_level = 0;
        DrawLevelInput("Castle Level", "player_castle_level", &g_player.castle_level);
        if (g_player.castle_level < 0) g_player.castle_level = 0;

        PushPrimaryButtonStyle();
        if (ImGui::Button(ICON_FLOPPY_DISK "  Save Player Data")) {
            if (g_player.wave > 0 && g_player.infinity_castle_level > 0 && g_player.leader_level > 0 && g_player.town_archer_level > 0 && g_player.castle_level > 0) {
                if (SavePlayerData()) {
                    MarkDataSaved("player_data");
                }
                ComputeRatios();
            } else {
                snprintf(g_status_message, sizeof(g_status_message), "Please enter positive values for all fields.");
            }
        }
        PopPrimaryButtonStyle();
        DrawSaveConfirmation("player_data");
        if (HasUnsavedPlayerDataChanges()) {
            DrawUnsavedChangesDot();
        }
        ImGui::SameLine();
        PushDangerButtonStyle();
        if (ImGui::Button(ICON_TRASH_CAN "  Delete Last Saved Data")) {
            if (load_last_player_data(&g_pending_player_deletion)) {
                ImGui::OpenPopup("Delete Last Saved Player Data");
            } else {
                snprintf(g_status_message, sizeof(g_status_message), "No saved player data is available to delete.");
            }
        }
        PopDangerButtonStyle();

        if (ImGui::BeginPopupModal("Delete Last Saved Player Data", NULL, ImGuiWindowFlags_AlwaysAutoResize)) {
            ImGui::Text("The following saved data will be permanently deleted:");
            ImGui::Separator();
            ImGui::Text("Date / Time: %s", g_pending_player_deletion.last_update);
            char wave_text[32];
            char infinity_castle_text[32];
            char leader_text[32];
            char town_archer_text[32];
            char castle_text[32];
            FormatLevelValue(g_pending_player_deletion.wave, wave_text, sizeof(wave_text));
            FormatLevelValue(g_pending_player_deletion.infinity_castle_level, infinity_castle_text, sizeof(infinity_castle_text));
            FormatLevelValue(g_pending_player_deletion.leader_level, leader_text, sizeof(leader_text));
            FormatLevelValue(g_pending_player_deletion.town_archer_level, town_archer_text, sizeof(town_archer_text));
            FormatLevelValue(g_pending_player_deletion.castle_level, castle_text, sizeof(castle_text));
            ImGui::Text("Wave: %s", wave_text);
            ImGui::Text("Infinity Castle: %s", infinity_castle_text);
            ImGui::Text("Leader: %s", leader_text);
            ImGui::Text("Town Archers: %s", town_archer_text);
            ImGui::Text("Castle: %s", castle_text);
            ImGui::Spacing();
            ImGui::Text("Do you want to delete this saved data?");
            PushDangerButtonStyle();
            if (ImGui::Button(ICON_TRASH_CAN "  Delete", ImVec2(UiTheme::ScaleDimension(140.0f), 0.0f))) {
                if (delete_last_player_record()) {
                    RefreshPlayerData();
                    RefreshProgressHistory();
                    ComputeRatios();
                    snprintf(g_status_message, sizeof(g_status_message), "Last saved player data deleted successfully.");
                } else {
                    snprintf(g_status_message, sizeof(g_status_message), "Failed to delete the last saved player data.");
                }
                ImGui::CloseCurrentPopup();
            }
            PopDangerButtonStyle();
            ImGui::SameLine();
            if (ImGui::Button("Cancel", ImVec2(UiTheme::ScaleDimension(140.0f), 0.0f))) {
                ImGui::CloseCurrentPopup();
            }
            ImGui::EndPopup();
        }
        EndPanel();

        ImGui::TableSetColumnIndex(1);
        BeginPanel("player_display_panel"); 
              DrawSectionHeading(ICON_TABLE_LIST, "Current Progress");
                ImGui::Spacing();
                ImGui::PushStyleColor(ImGuiCol_TableRowBgAlt, UiTheme::AlternateRowColor());
                if (ImGui::BeginTable("player_display_table", 2, ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerH)) {
                    ImGui::TableSetupColumn("Metric", ImGuiTableColumnFlags_WidthStretch, 0.55f);
                    ImGui::TableSetupColumn("Value", ImGuiTableColumnFlags_WidthStretch, 0.45f);
                    DrawTableHeadersRow();
                    const char* labels[] = {"Wave", "Infinity Castle", "Leader", "Town Archer", "Castle"};
                    char values[5][32];
                    FormatLevelValue(g_player.wave, values[0], sizeof(values[0]));
                    FormatLevelValue(g_player.infinity_castle_level, values[1], sizeof(values[1]));
                    FormatLevelValue(g_player.leader_level, values[2], sizeof(values[2]));
                    FormatLevelValue(g_player.town_archer_level, values[3], sizeof(values[3]));
                    FormatLevelValue(g_player.castle_level, values[4], sizeof(values[4]));
                    for (int index = 0; index < 5; ++index) {
                        ImGui::TableNextRow();
                        HighlightHoveredTableRow();
                        ImGui::TableNextColumn(); ImGui::TextUnformatted(labels[index]);
                        ImGui::TableNextColumn();
                        if (index == 0) {
                            ImGui::TextUnformatted(values[index]);
                        } else {
                            char display_value[40];
                            snprintf(display_value, sizeof(display_value), "Lv. %s", values[index]);
                            ImGui::TextUnformatted(display_value);
                        }
                    }
                    for (int index = 0; index < g_custom_hero_count; ++index) {
                        ImGui::TableNextRow();
                        HighlightHoveredTableRow();
                        ImGui::TableNextColumn(); ImGui::TextUnformatted(g_custom_heroes[index].name);
                        char level_text[32];
                        FormatLevelValue(g_custom_heroes[index].level, level_text, sizeof(level_text));
                        char display_value[40];
                        snprintf(display_value, sizeof(display_value), "Lv. %s", level_text);
                        ImGui::TableNextColumn(); ImGui::TextUnformatted(display_value);
                    }
                    ImGui::TableNextRow();
                    HighlightHoveredTableRow();
                    ImGui::TableNextColumn(); ImGui::TextUnformatted("Last Update");
                    ImGui::TableNextColumn(); ImGui::TextUnformatted(g_player.last_update[0] ? g_player.last_update : "N/A");
                    ImGui::EndTable();
                }
                ImGui::PopStyleColor();
                DrawCurrentWaveSource();
        EndPanel();
        ImGui::EndTable();
    }

    DrawPanelGap();
    if (ImGui::BeginTable("custom_hero_layout", 2, ImGuiTableFlags_SizingStretchProp)) {
        ImGui::TableSetupColumn("Add Custom", ImGuiTableColumnFlags_WidthStretch, 0.5f);
        ImGui::TableSetupColumn("Your Custom Unit", ImGuiTableColumnFlags_WidthStretch, 0.5f);
        ImGui::TableNextRow();

        ImGui::TableSetColumnIndex(0);
    BeginPanel("add_custom_panel");
    DrawSectionHeading(ICON_USER_PLUS, "Add Custom Unit");
    ImGui::SetNextItemWidth(UiTheme::ScaleDimension(360.0f));
    ImGui::InputText("Hero / Tower Name", g_custom_hero_name, IM_ARRAYSIZE(g_custom_hero_name));
    ImGui::SetNextItemWidth(UiTheme::ScaleDimension(360.0f));
    ImGui::InputFloat("Target Ratio", &g_custom_hero_target_ratio, 0.001f, 0.01f, "%.4f");
    if (g_custom_hero_target_ratio < 0.0f) g_custom_hero_target_ratio = 0.0f;
    DrawHelpMarker("All ratios, including this one,\n"
        "can be edited later in the Ratios tab.");
    ImGui::SetNextItemWidth(UiTheme::ScaleDimension(360.0f));
    InputInt64AtLeast("Current Level", &g_custom_hero_level, 1, &kInt64Step, &kInt64StepFast);
    PushPrimaryButtonStyle();
    if (ImGui::Button(ICON_PLUS "  Save New Custom Hero")) {
        AddCustomHeroFromGui();
    }
    PopPrimaryButtonStyle();
    DrawSaveConfirmation("add_custom_hero");
    EndPanel();

        ImGui::TableSetColumnIndex(1);
    if (g_custom_hero_count > 0) {
        BeginPanel("custom_units_panel");
        DrawSectionHeading(ICON_USERS, "Your Custom Units");
        for (int i = 0; i < g_custom_hero_count; ++i) {
            CustomHero& hero = g_custom_heroes[i];
            std::string level_label = std::string(hero.name) + " Level##custom_player_level_" + std::to_string(i);
            ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x * 0.5f);
            InputInt64AtLeast(level_label.c_str(), &hero.level, 1, &kInt64Step, &kInt64StepFast);
        }
        PushPrimaryButtonStyle();
        if (ImGui::Button(ICON_FLOPPY_DISK "  Save Level##Save Custom Heroes")) {
            SaveCustomHeroesFromGui();
        }
        PopPrimaryButtonStyle();
        DrawSaveConfirmation("custom_heroes");
        if (HasUnsavedCustomHeroChanges()) {
            DrawUnsavedChangesDot();
        }
        if (g_selected_custom_hero_deletion >= g_custom_hero_count) {
            g_selected_custom_hero_deletion = g_custom_hero_count - 1;
        }
        ImGui::SameLine();
        PushDangerButtonStyle();
        if (ImGui::Button(ICON_TRASH_CAN "  Delete Custom Hero")) {
            ImGui::OpenPopup("Delete Custom Hero");
        }
        PopDangerButtonStyle();

        if (ImGui::BeginPopupModal("Delete Custom Hero", NULL, ImGuiWindowFlags_AlwaysAutoResize)) {
            ImGui::Text("Select the custom hero to delete:");
            ImGui::SetNextItemWidth(240.0f);
            if (ImGui::BeginCombo("Custom Hero", g_custom_heroes[g_selected_custom_hero_deletion].name)) {
                for (int index = 0; index < g_custom_hero_count; ++index) {
                    bool selected = g_selected_custom_hero_deletion == index;
                    if (ImGui::Selectable(g_custom_heroes[index].name, selected)) {
                        g_selected_custom_hero_deletion = index;
                    }
                    if (selected) {
                        ImGui::SetItemDefaultFocus();
                    }
                }
                ImGui::EndCombo();
            }
            ImGui::Spacing();
            ImGui::Text("Hero: %s", g_custom_heroes[g_selected_custom_hero_deletion].name);
            ImGui::TextWrapped("All saved data associated with this hero will be permanently lost. Do you want to continue?");
            ImGui::Spacing();
            PushDangerButtonStyle();
            if (ImGui::Button(ICON_TRASH_CAN "  Confirm Delete", ImVec2(UiTheme::ScaleDimension(190.0f), 0.0f))) {
                if (delete_custom_hero(g_selected_custom_hero_deletion)) {
                    RefreshCustomHeroes();
                    g_selected_custom_hero_deletion = 0;
                    snprintf(g_status_message, sizeof(g_status_message), "Custom hero deleted successfully.");
                } else {
                    snprintf(g_status_message, sizeof(g_status_message), "Failed to delete custom hero.");
                }
                ImGui::CloseCurrentPopup();
            }
            PopDangerButtonStyle();
            ImGui::SameLine();
            if (ImGui::Button("Cancel", ImVec2(UiTheme::ScaleDimension(190.0f), 0.0f))) {
                ImGui::CloseCurrentPopup();
            }
            ImGui::EndPopup();
        }
        EndPanel();
    }
        ImGui::EndTable();
    }

    DrawStatusMessage();
}

static const ImGuiTableFlags kRatioTableFlags =
    ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingStretchSame;
static constexpr int kRatioDisplayMinimumDecimalPlaces = 4;
// the ic ratio is shown x1000, calculations keep level / wave.
static constexpr double kIcRatioDisplayScale = 1000.0;
static constexpr int kIcRatioDisplayMinimumDecimalPlaces = 2;

static int IcRatioDisplayDecimals()
{
    return std::max(kIcRatioDisplayMinimumDecimalPlaces, ActiveUiSettings().decimal_places);
}

static void DrawCurrentRatioValue(float ratio, const ImVec4& color, const char* indicator)
{
    ImGui::AlignTextToFramePadding();
    char ratio_text[64];
    FormatDisplayNumber(ratio,
        std::max(kRatioDisplayMinimumDecimalPlaces, ActiveUiSettings().decimal_places),
        ratio_text, sizeof(ratio_text));
    const ImVec2 start = ImGui::GetCursorScreenPos();
    const float available = ImGui::GetContentRegionAvail().x;
    const float line_height = ImGui::GetTextLineHeight();
    const float badge_size = line_height;
    const float gap = UiTheme::ScaleDimension(8.0f);
    const float ratio_width = ImGui::CalcTextSize(ratio_text).x;
    const float offset = std::max(0.0f, available - badge_size - gap - ratio_width);
    ImGui::SetCursorScreenPos(ImVec2(start.x + offset, start.y));
    ImGui::TextColored(color, "%s", ratio_text);

    ImDrawList* draw_list = ImGui::GetWindowDrawList();
    const ImVec2 center(start.x + std::max(available, ratio_width + gap + badge_size) - badge_size * 0.5f,
        (ImGui::GetItemRectMin().y + ImGui::GetItemRectMax().y) * 0.5f);
    ImFont* font = ImGui::GetFont();
    const float icon_size = ImGui::GetFontSize() * 1.15f;
    const ImVec2 icon_extent = font->CalcTextSizeA(icon_size, FLT_MAX, 0.0f, indicator);
    draw_list->AddText(font, icon_size,
        ImVec2(center.x - icon_extent.x * 0.5f, center.y - icon_extent.y * 0.5f),
        ImGui::GetColorU32(color), indicator);
}

static void DrawRatioSuggestionTab() {
    ComputeRatios();
    char wave_text[32];
    FormatLevelValue(g_player.wave, wave_text, sizeof(wave_text));
    ImGui::AlignTextToFramePadding();
    ImGui::TextColored(UiColors::Subheading, "Ratio analysis based on current player data. Investment & Cost, Gold Distribution and Gold Power are in the Investments tab.");
    ImGui::SameLine(0.0f, 12.0f);
    ImGui::PushFont(GetUiBoldFont());
    const float wave_line_width = ImGui::CalcTextSize("Current Wave  ").x + ImGui::CalcTextSize(wave_text).x;
    ImGui::PopFont();
    ImGui::SetCursorPosX(ImGui::GetContentRegionMax().x - wave_line_width);
    ImGui::AlignTextToFramePadding();
    ImGui::TextColored(UiColors::Muted, "Current Wave");
    ImGui::SameLine(0.0f, 6.0f);
    ImGui::PushFont(GetUiBoldFont());
    ImGui::TextColored(UiColors::Info, "%s", wave_text);
    ImGui::PopFont();
    ImGui::Spacing();

    BeginPanel("ratio_overview_panel");
    DrawSectionHeading(ICON_SCALE, "Ratios");
    std::string ratio_clipboard_text;
    char ratio_clipboard_line[96];
    ImGui::PushStyleColor(ImGuiCol_TableRowBgAlt, UiTheme::AlternateRowColor());
    if (ImGui::BeginTable("ratio_table", 5, kRatioTableFlags)) {
        ImGui::TableSetupColumn("Subject", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableSetupColumn("Level", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableSetupColumn("Target Ratio", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableSetupColumn("Current Ratio", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableSetupColumn("Level Difference", ImGuiTableColumnFlags_WidthStretch);
        ImGui::PushFont(GetUiBoldFont());
        DrawTableHeadersRow((1u << 1) | (1u << 3) | (1u << 4));
        ImGui::PopFont();

        BeginHoverRow("##ratio_row_leader", ImGui::GetFrameHeight());
        ImGui::AlignTextToFramePadding();
        ImGui::Text("Leader");
    char level_text[32];
    FormatLevelValue(g_player.leader_level, level_text, sizeof(level_text));
    ImGui::TableNextColumn(); ImGui::AlignTextToFramePadding(); TableTextRightAligned(level_text);
        ImGui::TableNextColumn();
        ImGui::SetNextItemWidth(-1.0f);
        ImGui::InputFloat("##leader_ratio", &g_player.recommended_ratios.leader, 0.001f, 0.01f, "%.4f");
        if (g_player.recommended_ratios.leader < 0.0f) g_player.recommended_ratios.leader = 0.0f;
        ImGui::TableNextColumn();
        float leader_current_ratio = (g_player.wave > 0) ? (float)((double)g_player.leader_level / (double)g_player.wave) : 0.0f;
        const ImVec4* leader_ratio_color;
        const char* leader_ratio_indicator;
        SelectRatioIndicator(leader_current_ratio, g_player.recommended_ratios.leader, &leader_ratio_color, &leader_ratio_indicator);
        DrawCurrentRatioValue(leader_current_ratio, *leader_ratio_color, leader_ratio_indicator);
        snprintf(ratio_clipboard_line, sizeof(ratio_clipboard_line), "Leader: %.4f\n", leader_current_ratio);
        ratio_clipboard_text += ratio_clipboard_line;
        ImGui::TableNextColumn();
        long long leader_gap = (long long)((double)g_player.leader_level - (double)g_player.wave * (double)g_player.recommended_ratios.leader);
        char gap_text[32];
        FormatLevelValue(leader_gap < 0 ? -leader_gap : leader_gap, gap_text, sizeof(gap_text));
        char leader_gap_display[48];
        snprintf(leader_gap_display, sizeof(leader_gap_display), "%s%s",
            leader_gap < 0 ? "-" : "", gap_text);
        ImGui::AlignTextToFramePadding();
        if (IsTargetRatioSet(g_player.recommended_ratios.leader)) {
            TableTextRightAligned(leader_gap_display,
                leader_gap < 0 ? &UiColors::Danger : &UiColors::Success);
        } else {
            TableTextRightAligned("-", &UiColors::Muted);
        }

        BeginHoverRow("##ratio_row_ic", ImGui::GetFrameHeight());
        ImGui::AlignTextToFramePadding();
        ImGui::Text("Infinity Castle");
        FormatLevelValue(g_player.infinity_castle_level, level_text, sizeof(level_text));
        ImGui::TableNextColumn(); ImGui::AlignTextToFramePadding(); TableTextRightAligned(level_text);
        ImGui::TableNextColumn(); ImGui::AlignTextToFramePadding(); ImGui::TextColored(UiColors::Muted, "As high as possible");
        ImGui::TableNextColumn();
        const double colony_ratio_display = (g_player.wave > 0)
            ? (double)g_player.infinity_castle_level / (double)g_player.wave * kIcRatioDisplayScale : 0.0;
        char colony_ratio_text[64];
        FormatDisplayNumber(colony_ratio_display, IcRatioDisplayDecimals(),
            colony_ratio_text, sizeof(colony_ratio_text));
        ImGui::AlignTextToFramePadding();
        TableTextRightAligned(colony_ratio_text, &UiColors::Info);
        snprintf(ratio_clipboard_line, sizeof(ratio_clipboard_line), "IC (x1000): %.2f\n", colony_ratio_display);
        ratio_clipboard_text += ratio_clipboard_line;
        ImGui::TableNextColumn();
        ImGui::AlignTextToFramePadding();
        TableTextRightAligned("-", &UiColors::Muted);

        BeginHoverRow("##ratio_row_ta", ImGui::GetFrameHeight());
        ImGui::AlignTextToFramePadding();
        ImGui::Text("Town Archer");
        FormatLevelValue(g_player.town_archer_level, level_text, sizeof(level_text));
        ImGui::TableNextColumn(); ImGui::AlignTextToFramePadding(); TableTextRightAligned(level_text);
        ImGui::TableNextColumn();
        ImGui::SetNextItemWidth(-1.0f);
        ImGui::InputFloat("##town_archer_ratio", &g_player.recommended_ratios.town_archer, 0.001f, 0.01f, "%.4f");
        if (g_player.recommended_ratios.town_archer < 0.0f) g_player.recommended_ratios.town_archer = 0.0f;
        ImGui::TableNextColumn();
        float town_archer_current_ratio = (g_player.wave > 0) ? (float)((double)g_player.town_archer_level / (double)g_player.wave) : 0.0f;
        const ImVec4* town_archer_ratio_color;
        const char* town_archer_ratio_indicator;
        SelectRatioIndicator(town_archer_current_ratio, g_player.recommended_ratios.town_archer, &town_archer_ratio_color, &town_archer_ratio_indicator);
        DrawCurrentRatioValue(town_archer_current_ratio, *town_archer_ratio_color, town_archer_ratio_indicator);
        snprintf(ratio_clipboard_line, sizeof(ratio_clipboard_line), "TA: %.4f\n", town_archer_current_ratio);
        ratio_clipboard_text += ratio_clipboard_line;
        ImGui::TableNextColumn();
        long long archer_gap = (long long)((double)g_player.town_archer_level - (double)g_player.wave * (double)g_player.recommended_ratios.town_archer);
        FormatLevelValue(archer_gap < 0 ? -archer_gap : archer_gap, gap_text, sizeof(gap_text));
        char archer_gap_display[48];
        snprintf(archer_gap_display, sizeof(archer_gap_display), "%s%s",
            archer_gap < 0 ? "-" : "", gap_text);
        ImGui::AlignTextToFramePadding();
        if (IsTargetRatioSet(g_player.recommended_ratios.town_archer)) {
            TableTextRightAligned(archer_gap_display,
                archer_gap < 0 ? &UiColors::Danger : &UiColors::Success);
        } else {
            TableTextRightAligned("-", &UiColors::Muted);
        }

        BeginHoverRow("##ratio_row_castle", ImGui::GetFrameHeight());
        ImGui::AlignTextToFramePadding();
        ImGui::Text("Castle");
        FormatLevelValue(g_player.castle_level, level_text, sizeof(level_text));
        ImGui::TableNextColumn(); ImGui::AlignTextToFramePadding(); TableTextRightAligned(level_text);
        ImGui::TableNextColumn();
        ImGui::SetNextItemWidth(-1.0f);
        ImGui::InputFloat("##castle_ratio", &g_player.recommended_ratios.castle, 0.001f, 0.01f, "%.4f");
        if (g_player.recommended_ratios.castle < 0.0f) g_player.recommended_ratios.castle = 0.0f;
        ImGui::TableNextColumn();
        float castle_current_ratio = (g_player.wave > 0) ? (float)((double)g_player.castle_level / (double)g_player.wave) : 0.0f;
        const ImVec4* castle_ratio_color;
        const char* castle_ratio_indicator;
        SelectRatioIndicator(castle_current_ratio, g_player.recommended_ratios.castle, &castle_ratio_color, &castle_ratio_indicator);
        DrawCurrentRatioValue(castle_current_ratio, *castle_ratio_color, castle_ratio_indicator);
        snprintf(ratio_clipboard_line, sizeof(ratio_clipboard_line), "Castle: %.4f\n", castle_current_ratio);
        ratio_clipboard_text += ratio_clipboard_line;
        ImGui::TableNextColumn();
        long long castle_gap = (long long)((double)g_player.castle_level - (double)g_player.wave * (double)g_player.recommended_ratios.castle);
        FormatLevelValue(castle_gap < 0 ? -castle_gap : castle_gap, gap_text, sizeof(gap_text));
        char castle_gap_display[48];
        snprintf(castle_gap_display, sizeof(castle_gap_display), "%s%s",
            castle_gap < 0 ? "-" : "", gap_text);
        ImGui::AlignTextToFramePadding();
        if (IsTargetRatioSet(g_player.recommended_ratios.castle)) {
            TableTextRightAligned(castle_gap_display,
                castle_gap < 0 ? &UiColors::Danger : &UiColors::Success);
        } else {
            TableTextRightAligned("-", &UiColors::Muted);
        }

        if (g_custom_hero_count > 0) {
            // Separator row for custom units
            ImGui::TableNextRow();
            ImGui::TableSetBgColor(ImGuiTableBgTarget_RowBg0,
                ImGui::GetColorU32(UiColors::TableGroupBg));
            ImGui::TableSetColumnIndex(0);
            DrawEyebrowLabel("CUSTOM UNITS");

            for (int i = 0; i < g_custom_hero_count; ++i) {
                CustomHero& hero = g_custom_heroes[i];
                BeginHoverRow(("##ratio_row_custom_" + std::to_string(i)).c_str(), ImGui::GetFrameHeight());
                ImGui::AlignTextToFramePadding();
                ImGui::Text("%s", hero.name);
                char hero_level_text[32];
                FormatLevelValue(hero.level, hero_level_text, sizeof(hero_level_text));
                ImGui::TableNextColumn(); ImGui::AlignTextToFramePadding(); TableTextRightAligned(hero_level_text);
                ImGui::TableNextColumn();
                float current_ratio = (g_player.wave > 0) ? (float)((double)hero.level / (double)g_player.wave) : 0.0f;
                ImGui::SetNextItemWidth(-1.0f);
                ImGui::InputFloat(("##custom_ratio_" + std::to_string(i)).c_str(), &hero.target_ratio, 0.001f, 0.01f, "%.4f");
                if (hero.target_ratio < 0.0f) hero.target_ratio = 0.0f;
                ImGui::TableNextColumn();
                const ImVec4* custom_ratio_color;
                const char* custom_ratio_indicator;
                SelectRatioIndicator(current_ratio, hero.target_ratio, &custom_ratio_color, &custom_ratio_indicator);
                DrawCurrentRatioValue(current_ratio, *custom_ratio_color, custom_ratio_indicator);
                snprintf(ratio_clipboard_line, sizeof(ratio_clipboard_line), "%s: %.4f\n", hero.name, current_ratio);
                ratio_clipboard_text += ratio_clipboard_line;
                ImGui::TableNextColumn();
                long long custom_gap = (long long)((double)hero.level - (double)g_player.wave * (double)hero.target_ratio);
                char custom_gap_text[32];
                FormatLevelValue(custom_gap < 0 ? -custom_gap : custom_gap, custom_gap_text, sizeof(custom_gap_text));
                char custom_gap_display[48];
                snprintf(custom_gap_display, sizeof(custom_gap_display), "%s%s",
                    custom_gap < 0 ? "-" : "", custom_gap_text);
                ImGui::AlignTextToFramePadding();
                if (IsTargetRatioSet(hero.target_ratio)) {
                    TableTextRightAligned(custom_gap_display,
                        custom_gap < 0 ? &UiColors::Danger : &UiColors::Success);
                } else {
                    TableTextRightAligned("-", &UiColors::Muted);
                }
            }
        }

        ImGui::EndTable();
    }
    ImGui::PopStyleColor();

    if (g_custom_hero_count == 0) {
        ImGui::TextDisabled("No custom heroes saved yet.");
    }
    ImGui::Dummy(ImVec2(0.0f, UiTheme::ScaleDimension(4.0f)));

    PushPrimaryButtonStyle();
    if (ImGui::Button(ICON_FLOPPY_DISK "  Save Ratios", ImVec2(UiTheme::ScaleDimension(200.0f), 0.0f))) {
        SaveRecommendedRatios();
        SaveCustomHeroesFromGui();
    }
    PopPrimaryButtonStyle();
    if (HasUnsavedRatioChanges()) {
        DrawUnsavedChangesDot();
    }
    if (g_save_confirmation_until > ImGui::GetTime()
        && (strcmp(g_save_confirmation_target, "recommended_ratios") == 0
            || strcmp(g_save_confirmation_target, "custom_heroes") == 0)) {
        ImGui::SameLine();
        ImGui::TextColored(UiColors::Success, ICON_CIRCLE_CHECK " Ratios saved");
    }

    const char* copy_ratios_label = ICON_COPY "  Copy to Clipboard";
    const ImVec2 copy_ratios_button_size(ImGui::CalcTextSize(copy_ratios_label).x
        + ImGui::GetStyle().FramePadding.x * 2.0f, 0.0f);
    const float copy_ratios_help_marker_width = ImGui::CalcTextSize(ICON_CIRCLE_QUESTION).x;
    const float copy_ratios_row_width = copy_ratios_button_size.x + ImGui::GetStyle().ItemSpacing.x + copy_ratios_help_marker_width;
    ImGui::SameLine();
    const bool show_copied_confirmation = g_save_confirmation_until > ImGui::GetTime()
        && strcmp(g_save_confirmation_target, "ratio_clipboard") == 0;
    if (show_copied_confirmation) {
        const float copied_text_width = ImGui::CalcTextSize("Copied!").x;
        ImGui::SetCursorPosX(ImGui::GetContentRegionMax().x - copy_ratios_row_width - ImGui::GetStyle().ItemSpacing.x - copied_text_width);
        ImGui::AlignTextToFramePadding();
        ImGui::TextColored(UiColors::Success, "Copied!");
        ImGui::SameLine();
    }
    ImGui::SetCursorPosX(ImGui::GetContentRegionMax().x - copy_ratios_row_width);
    if (ImGui::Button(copy_ratios_label, copy_ratios_button_size)) {
        ImGui::SetClipboardText(ratio_clipboard_text.c_str());
        MarkDataSaved("ratio_clipboard");
    }
    DrawHelpMarker(
        "Copies the Subject and Current Ratio of every row in the table\n"
        "(fixed units and custom units), in the order shown, one per line:\n"
        "Subject: CurrentRatio");
    EndPanel();

}

static void DrawCoreMetricCell(const char* label, const char* value, const ImVec4* color)
{
    ImGui::TableNextColumn();
    ImGui::TextColored(UiColors::Muted, "%s", label);
    ImGui::TableNextColumn();
    ImGui::PushFont(GetUiBoldFont());
    TableTextRightAligned(value, color);
    ImGui::PopFont();
}

static void DrawColonyStatsTab() {
    BeginPanel("colony_stats_panel");
    DrawSectionHeading(ICON_CHESS_ROOK, "Core Metrics");
    char infinity_castle_text[32];
    char ratio_text[48];
    char base_gold_text[64];
    char xp_gold_text[64];
    FormatLevelValue(g_player.infinity_castle_level, infinity_castle_text, sizeof(infinity_castle_text));
    FormatDisplayNumber((double)g_ratio_colony * kIcRatioDisplayScale, IcRatioDisplayDecimals(),
        ratio_text, sizeof(ratio_text));
    FormatProfitValue(g_colony_gold, base_gold_text, sizeof(base_gold_text));
    FormatProfitValue(g_gold_xp, xp_gold_text, sizeof(xp_gold_text));

    const float label_width = ImGui::CalcTextSize("Infinity Castle level").x;
    const float value_width = UiTheme::ScaleDimension(130.0f);
    if (ImGui::BeginTable("colony_stats_layout", 4,
            ImGuiTableFlags_SizingFixedFit | ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_PadOuterX)) {
        ImGui::TableSetupColumn("ic_label", ImGuiTableColumnFlags_WidthFixed, label_width);
        ImGui::TableSetupColumn("ic_value", ImGuiTableColumnFlags_WidthFixed, value_width);
        ImGui::TableSetupColumn("gold_label", ImGuiTableColumnFlags_WidthFixed, label_width);
        ImGui::TableSetupColumn("gold_value", ImGuiTableColumnFlags_WidthFixed, value_width);
        ImGui::TableNextRow();
        DrawCoreMetricCell("Infinity Castle level", infinity_castle_text, nullptr);
        DrawCoreMetricCell("Base gold", base_gold_text, nullptr);
        ImGui::TableNextRow();
        DrawCoreMetricCell("IC ratio", ratio_text, &UiColors::Info);
        DrawCoreMetricCell("Gold with XP skill", xp_gold_text, &UiColors::Success);
        ImGui::EndTable();
    }
    EndPanel();
}

enum HistorySeries {
    HISTORY_SERIES_IC = 0,
    HISTORY_SERIES_LEADER,
    HISTORY_SERIES_TOWN_ARCHER,
    HISTORY_SERIES_CASTLE,
    HISTORY_SERIES_COUNT
};

enum HistoryMarker {
    HISTORY_MARKER_CIRCLE,
    HISTORY_MARKER_SQUARE,
    HISTORY_MARKER_TRIANGLE,
    HISTORY_MARKER_DIAMOND
};

struct HistorySeriesInfo {
    const char* name;
    int color_index;
    HistoryMarker marker;
};

static const HistorySeriesInfo kHistorySeries[HISTORY_SERIES_COUNT] = {
    {"IC", 3, HISTORY_MARKER_CIRCLE},
    {"Leader", 0, HISTORY_MARKER_SQUARE},
    {"Town Archer", 1, HISTORY_MARKER_TRIANGLE},
    {"Castle", 2, HISTORY_MARKER_DIAMOND},
};

static constexpr double kHistoryEqualTargetTolerance = 1e-6;
static constexpr double kHistoryLogHintSpread = 10.0;
static constexpr int kHistoryAxisTargetTicks = 5;
static constexpr int kHistoryMaxAxisTicks = 16;
static constexpr int kHistoryMaxWaveTicks = 8;
static constexpr int kHistoryMaxEntries = 50;

static bool g_history_series_visible[HISTORY_SERIES_COUNT] = {true, false, false, false};
static bool g_history_show_targets = true;
static bool g_history_log_scale = false;

static ImVec4 HistorySeriesColor(int series)
{
    return UiTheme::DataSeriesColor(kHistorySeries[series].color_index);
}

static bool IsHistoryUnitSeries(int series)
{
    return series != HISTORY_SERIES_IC;
}

static long long HistorySeriesLevel(const ProgressData& entry, int series)
{
    switch (series) {
    case HISTORY_SERIES_LEADER: return entry.leader_level;
    case HISTORY_SERIES_TOWN_ARCHER: return entry.town_archer_level;
    case HISTORY_SERIES_CASTLE: return entry.castle_level;
    default: return entry.infinity_castle_level;
    }
}

static bool HistorySeriesValue(const ProgressData& entry, int series, double* value)
{
    if (entry.wave <= 0 || (IsHistoryUnitSeries(series) && !entry.has_unit_levels)) {
        return false;
    }
    const double ratio = (double)HistorySeriesLevel(entry, series) / (double)entry.wave;
    *value = series == HISTORY_SERIES_IC ? ratio * kIcRatioDisplayScale : ratio;
    return std::isfinite(*value);
}

static double HistorySeriesTarget(const ProgressData& entry, int series)
{
    switch (series) {
    case HISTORY_SERIES_LEADER: return entry.leader_target_ratio;
    case HISTORY_SERIES_TOWN_ARCHER: return entry.town_archer_target_ratio;
    case HISTORY_SERIES_CASTLE: return entry.castle_target_ratio;
    default: return 0.0;
    }
}

static int HistoryUnitRatioDecimals()
{
    return std::max(kRatioDisplayMinimumDecimalPlaces, ActiveUiSettings().decimal_places);
}

static void DrawHistoryMarker(ImDrawList* draw_list, const ImVec2& center, float radius,
    HistoryMarker marker, ImU32 color, bool filled, float thickness = 1.5f)
{
    switch (marker) {
    case HISTORY_MARKER_SQUARE: {
        const float half = radius * 0.85f;
        const ImVec2 a(center.x - half, center.y - half);
        const ImVec2 b(center.x + half, center.y + half);
        if (filled) {
            draw_list->AddRectFilled(a, b, color);
        } else {
            draw_list->AddRect(a, b, color, 0.0f, 0, thickness);
        }
        break;
    }
    case HISTORY_MARKER_TRIANGLE: {
        const ImVec2 a(center.x, center.y - radius * 1.1f);
        const ImVec2 b(center.x + radius, center.y + radius * 0.75f);
        const ImVec2 c(center.x - radius, center.y + radius * 0.75f);
        if (filled) {
            draw_list->AddTriangleFilled(a, b, c, color);
        } else {
            draw_list->AddTriangle(a, b, c, color, thickness);
        }
        break;
    }
    case HISTORY_MARKER_DIAMOND: {
        const float extent = radius * 1.15f;
        const ImVec2 a(center.x, center.y - extent);
        const ImVec2 b(center.x + extent, center.y);
        const ImVec2 c(center.x, center.y + extent);
        const ImVec2 d(center.x - extent, center.y);
        if (filled) {
            draw_list->AddQuadFilled(a, b, c, d, color);
        } else {
            draw_list->AddQuad(a, b, c, d, color, thickness);
        }
        break;
    }
    default:
        if (filled) {
            draw_list->AddCircleFilled(center, radius, color);
        } else {
            draw_list->AddCircle(center, radius, color, 0, thickness);
        }
        break;
    }
}

// slots > 1: lines on the same value take turns on the dashes.
static void DrawHistoryDashedLine(ImDrawList* draw_list, float x0, float x1, float y, float origin_x,
    float dash, int slot, int slots, ImU32 color, float thickness)
{
    if (x1 <= x0 || dash <= 0.0f || slots < 1) {
        return;
    }
    int index = (int)std::floor((x0 - origin_x) / dash);
    for (float start = origin_x + index * dash; start < x1; start += dash, ++index) {
        if (index < 0 || index % 2 != 0 || (index / 2) % slots != slot) {
            continue;
        }
        const float a = std::max(start, x0);
        const float b = std::min(start + dash, x1);
        if (b > a) {
            draw_list->AddLine(ImVec2(a, y), ImVec2(b, y), color, thickness);
        }
    }
}

static void FormatHistoryShortDate(const char* date, bool with_year, char* out, size_t out_size)
{
    static const char* kMonths[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun",
        "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
    int year = 0;
    int month = 0;
    int day = 0;
    if (sscanf(date, "%d-%d-%d", &year, &month, &day) != 3 || month < 1 || month > 12) {
        snprintf(out, out_size, "%s", date);
        return;
    }
    if (with_year) {
        snprintf(out, out_size, "%d %s %02d", day, kMonths[month - 1], year % 100);
    } else {
        snprintf(out, out_size, "%d %s", day, kMonths[month - 1]);
    }
}

static bool DrawHistorySeriesToggle(int series, bool on)
{
    const ImVec4 color = HistorySeriesColor(series);
    ImGui::PushStyleColor(ImGuiCol_Button,
        on ? UiTheme::Mix(UiColors::PanelBg, color, 0.20f) : UiTheme::SecondaryButtonColor(0));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered,
        on ? UiTheme::Mix(UiColors::PanelBg, color, 0.30f) : UiTheme::SecondaryButtonColor(1));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive,
        on ? UiTheme::Mix(UiColors::PanelBg, color, 0.38f) : UiTheme::SecondaryButtonColor(2));
    ImGui::PushStyleColor(ImGuiCol_Text, on ? UiColors::Heading : UiColors::Muted);
    ImGui::PushStyleColor(ImGuiCol_Border, on ? color : UiColors::BorderStrong);
    ImGui::PushStyleVar(ImGuiStyleVar_ButtonTextAlign, ImVec2(1.0f, 0.5f));

    const char* name = series == HISTORY_SERIES_IC ? "IC" : kHistorySeries[series].name;
    char label[64];
    snprintf(label, sizeof(label), "%s##history_series_%d", name, series);
    const float marker_space = ImGui::GetFontSize() * 1.2f;
    const float padding = ImGui::GetStyle().FramePadding.x;
    const ImVec2 size(ImGui::CalcTextSize(name).x + marker_space + padding * 2.0f, 0.0f);
    const bool clicked = ImGui::Button(label, size);
    const ImVec2 item_min = ImGui::GetItemRectMin();
    const ImVec2 item_max = ImGui::GetItemRectMax();
    const ImVec2 center(item_min.x + padding + marker_space * 0.4f, (item_min.y + item_max.y) * 0.5f);
    DrawHistoryMarker(ImGui::GetWindowDrawList(), center, ImGui::GetFontSize() * 0.26f,
        kHistorySeries[series].marker, ImGui::GetColorU32(on ? color : UiColors::Muted), on);

    ImGui::PopStyleVar();
    ImGui::PopStyleColor(5);
    return clicked;
}

static bool BuildHistoryAxis(double low, double high, bool has_values, ChartAxis* axis)
{
    if (!has_values) {
        return false;
    }
    return g_history_log_scale
        ? chart_log_axis(low, high, axis) != 0
        : chart_linear_axis(low, high, kHistoryAxisTargetTicks, axis) != 0;
}

static void FormatHistoryAxisTick(const ChartAxis& axis, double tick, char* out, size_t out_size)
{
    FormatDisplayNumber(tick, chart_tick_decimals(&axis, tick), out, out_size);
}

static float HistoryAxisLabelWidth(const ChartAxis& axis)
{
    double ticks[kHistoryMaxAxisTicks];
    const int count = chart_axis_ticks(&axis, ticks, kHistoryMaxAxisTicks);
    float width = 0.0f;
    for (int index = 0; index < count; ++index) {
        char label[32];
        FormatHistoryAxisTick(axis, ticks[index], label, sizeof(label));
        width = std::max(width, ImGui::CalcTextSize(label).x);
    }
    return width;
}

static bool HistoryValueY(const ChartAxis& axis, double value, const ImVec2& plot_min, const ImVec2& plot_max,
    float* y)
{
    if (!std::isfinite(value) || (axis.logarithmic && value <= 0.0)) {
        return false;
    }
    const double position = chart_axis_position(&axis, value);
    *y = plot_max.y - (float)position * (plot_max.y - plot_min.y);
    return true;
}

static void DrawHistoryControls(const bool* series_available)
{
    for (int series = 0; series < HISTORY_SERIES_COUNT; ++series) {
        if (series > 0) {
            ImGui::SameLine(0.0f, UiTheme::ScaleDimension(6.0f));
        }
        ImGui::BeginDisabled(!series_available[series]);
        if (DrawHistorySeriesToggle(series, g_history_series_visible[series] && series_available[series])) {
            g_history_series_visible[series] = !g_history_series_visible[series];
        }
        ImGui::EndDisabled();
        if (!series_available[series] && ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) {
            ImGui::SetTooltip("No saved %s level in the entries shown.", kHistorySeries[series].name);
        }
    }

    bool any_unit_visible = false;
    bool any_unit_available = false;
    for (int series = HISTORY_SERIES_LEADER; series < HISTORY_SERIES_COUNT; ++series) {
        any_unit_visible = any_unit_visible || (g_history_series_visible[series] && series_available[series]);
        any_unit_available = any_unit_available || series_available[series];
    }

    ImGui::BeginDisabled(!any_unit_available);
    if (DrawSegmentButton(any_unit_visible ? ICON_USERS "  Hide units##history_units"
                                           : ICON_USERS "  Show units##history_units",
            false, ImVec2(0.0f, 0.0f))) {
        for (int series = HISTORY_SERIES_LEADER; series < HISTORY_SERIES_COUNT; ++series) {
            g_history_series_visible[series] = !any_unit_visible;
        }
    }
    ImGui::EndDisabled();
    ImGui::SameLine(0.0f, UiTheme::ScaleDimension(6.0f));
    ImGui::BeginDisabled(!any_unit_visible);
    if (DrawSegmentButton(ICON_FLAG "  Target ratios##history_targets",
            g_history_show_targets && any_unit_visible, ImVec2(0.0f, 0.0f))) {
        g_history_show_targets = !g_history_show_targets;
    }
    ImGui::EndDisabled();
    ImGui::SameLine(0.0f, UiTheme::ScaleDimension(14.0f));
    ImGui::Checkbox("Log scale##history_log", &g_history_log_scale);
    DrawHelpMarker(
        "Log scale: each x10 step takes the same height.\n"
        "Use it when units have very different ratios,\n"
        "so the small ones do not look flat.\n\n"
        "A ratio of 0 cannot be drawn on a log scale.");
}

static void DrawHistoryTargetLegend(const ProgressData& latest, const bool* visible)
{
    double targets[HISTORY_SERIES_COUNT] = {};
    int present[HISTORY_SERIES_COUNT] = {};
    int group_of[HISTORY_SERIES_COUNT] = {};
    bool any_target = false;
    for (int series = HISTORY_SERIES_LEADER; series < HISTORY_SERIES_COUNT; ++series) {
        targets[series] = HistorySeriesTarget(latest, series);
        present[series] = visible[series] && targets[series] > 0.0 ? 1 : 0;
        any_target = any_target || present[series];
    }
    if (!any_target) {
        return;
    }
    const bool shared = chart_group_equal_values(targets, present, HISTORY_SERIES_COUNT,
        kHistoryEqualTargetTolerance, group_of) != 0;
    ImGui::TextColored(UiColors::Muted, "Target ratios (dashed):");
    for (int series = HISTORY_SERIES_LEADER; series < HISTORY_SERIES_COUNT; ++series) {
        if (!present[series] || group_of[series] != series) {
            continue;
        }
        ImGui::SameLine(0.0f, UiTheme::ScaleDimension(14.0f));
        bool first = true;
        for (int member = series; member < HISTORY_SERIES_COUNT; ++member) {
            if (group_of[member] != series) {
                continue;
            }
            if (!first) {
                ImGui::SameLine(0.0f, UiTheme::ScaleDimension(4.0f));
                ImGui::TextColored(UiColors::Muted, "=");
                ImGui::SameLine(0.0f, UiTheme::ScaleDimension(4.0f));
            }
            ImGui::TextColored(HistorySeriesColor(member), "%s", kHistorySeries[member].name);
            first = false;
        }
        char target_text[48];
        FormatDisplayNumber(targets[series], HistoryUnitRatioDecimals(), target_text, sizeof(target_text));
        ImGui::SameLine(0.0f, UiTheme::ScaleDimension(6.0f));
        ImGui::TextUnformatted(target_text);
    }
    if (shared) {
        ImGui::TextColored(UiColors::Muted,
            "Equal targets share one line: its dashes alternate the unit colours.");
    }
}

static void DrawHistoryTooltip(const ProgressData& entry, const bool* visible)
{
    char wave_text[32];
    FormatLevelValue(entry.wave, wave_text, sizeof(wave_text));
    ImGui::BeginTooltip();
    ImGui::Text("Date: %s", entry.date);
    ImGui::Text("Wave: %s", wave_text);
    for (int series = 0; series < HISTORY_SERIES_COUNT; ++series) {
        if (!visible[series]) {
            continue;
        }
        ImGui::TextColored(HistorySeriesColor(series), "%s:", kHistorySeries[series].name);
        ImGui::SameLine();
        double value = 0.0;
        if (!HistorySeriesValue(entry, series, &value)) {
            ImGui::TextDisabled("no saved level");
            continue;
        }
        char level_text[32];
        char ratio_text[48];
        FormatLevelValue(HistorySeriesLevel(entry, series), level_text, sizeof(level_text));
        if (series == HISTORY_SERIES_IC) {
            FormatDisplayNumber(value, IcRatioDisplayDecimals(), ratio_text, sizeof(ratio_text));
            ImGui::Text("level %s, ratio %s", level_text, ratio_text);
            continue;
        }
        FormatDisplayNumber(value, HistoryUnitRatioDecimals(), ratio_text, sizeof(ratio_text));
        const double target = HistorySeriesTarget(entry, series);
        if (target > 0.0) {
            char target_text[48];
            FormatDisplayNumber(target, HistoryUnitRatioDecimals(), target_text, sizeof(target_text));
            ImGui::Text("level %s, ratio %s, target %s", level_text, ratio_text, target_text);
        } else {
            ImGui::Text("level %s, ratio %s", level_text, ratio_text);
        }
    }
    ImGui::EndTooltip();
}

static void DrawProgressHistoryTab() {
    static int entry_limit_index = 2;
    const int entry_limits[] = {5, 10, 20, kHistoryMaxEntries};
    BeginPanel("progress_history_panel");
    DrawSectionHeading(ICON_CHART_LINE, "Progress History",
        "Ratio = level / wave, for each saved Player Data entry.\n\n"
        "IC is shown x1000 on its own axis (left).\n"
        "Leader, Town Archer and Castle share the unit axis.\n"
        "Their dashed lines are the desired ratios\n"
        "saved with each entry.\n\n"
        "Custom units are not saved in the history.");

    if (g_progress_count <= 0) {
        ImGui::TextDisabled("No progress history available. Save player data to build up the history.");
        EndPanel();
        return;
    }

    const int max_display = entry_limits[entry_limit_index];
    int display_count = g_progress_count;
    int start_index = 0;
    if (display_count > max_display) {
        start_index = g_progress_count - max_display;
        display_count = max_display;
    }
    const ProgressData* entries = g_progress + start_index;

    char latest_wave_text[32];
    FormatLevelValue(entries[display_count - 1].wave, latest_wave_text, sizeof(latest_wave_text));
    ImGui::AlignTextToFramePadding();
    ImGui::TextColored(UiColors::Muted, "Saved entries:");
    ImGui::SameLine();
    ImGui::Text("%d", g_progress_count);
    ImGui::SameLine(0.0f, UiTheme::ScaleDimension(18.0f));
    ImGui::TextColored(UiColors::Muted, "Latest wave:");
    ImGui::SameLine();
    ImGui::Text("%s", latest_wave_text);
    ImGui::SameLine(0.0f, UiTheme::ScaleDimension(18.0f));
    ImGui::TextColored(UiColors::Muted, "Show latest");
    ImGui::SameLine();
    ImGui::SetNextItemWidth(UiTheme::ScaleDimension(80.0f));
    ImGui::Combo("##history_entries", &entry_limit_index, "5\0" "10\0" "20\0" "50\0\0");
    if (g_progress_invalid_row_count > 0) {
        ImGui::TextColored(UiColors::Danger, "%d corrupt history row(s) were ignored.", g_progress_invalid_row_count);
    }

    bool series_available[HISTORY_SERIES_COUNT] = {};
    for (int index = 0; index < display_count; ++index) {
        for (int series = 0; series < HISTORY_SERIES_COUNT; ++series) {
            double value = 0.0;
            series_available[series] = series_available[series]
                || HistorySeriesValue(entries[index], series, &value);
        }
    }
    ImGui::Spacing();
    DrawHistoryControls(series_available);

    bool visible[HISTORY_SERIES_COUNT] = {};
    bool any_visible = false;
    bool any_unit_visible = false;
    for (int series = 0; series < HISTORY_SERIES_COUNT; ++series) {
        visible[series] = g_history_series_visible[series] && series_available[series];
        any_visible = any_visible || visible[series];
        any_unit_visible = any_unit_visible || (visible[series] && IsHistoryUnitSeries(series));
    }
    const bool show_targets = g_history_show_targets && any_unit_visible;

    double ic_low = 0.0, ic_high = 0.0, unit_low = 0.0, unit_high = 0.0;
    bool has_ic = false, has_unit = false;
    int hidden_by_log = 0;
    const auto include = [&](double value, bool unit) {
        if (!std::isfinite(value) || (g_history_log_scale && value <= 0.0)) {
            ++hidden_by_log;
            return;
        }
        double& low = unit ? unit_low : ic_low;
        double& high = unit ? unit_high : ic_high;
        bool& has = unit ? has_unit : has_ic;
        low = has ? std::min(low, value) : value;
        high = has ? std::max(high, value) : value;
        has = true;
    };
    for (int index = 0; index < display_count; ++index) {
        for (int series = 0; series < HISTORY_SERIES_COUNT; ++series) {
            if (!visible[series]) {
                continue;
            }
            double value = 0.0;
            if (HistorySeriesValue(entries[index], series, &value)) {
                include(value, IsHistoryUnitSeries(series));
            }
            const double target = HistorySeriesTarget(entries[index], series);
            if (show_targets && target > 0.0) {
                include(target, true);
            }
        }
    }

    ChartAxis ic_axis = {};
    ChartAxis unit_axis = {};
    const bool ic_axis_ready = visible[HISTORY_SERIES_IC] && BuildHistoryAxis(ic_low, ic_high, has_ic, &ic_axis);
    const bool unit_axis_ready = any_unit_visible && BuildHistoryAxis(unit_low, unit_high, has_unit, &unit_axis);

    if (!any_visible) {
        ImGui::Spacing();
        ImGui::TextDisabled("Select at least one series to draw the chart.");
    } else if (!ic_axis_ready && !unit_axis_ready) {
        ImGui::Spacing();
        ImGui::TextDisabled("No drawable values for the selected series.");
    } else {
        const ChartAxis* left_axis = ic_axis_ready ? &ic_axis : &unit_axis;
        const ChartAxis* right_axis = ic_axis_ready && unit_axis_ready ? &unit_axis : nullptr;
        const char* left_title = ic_axis_ready ? "IC ratio" : "Unit ratio";
        const ImVec4 left_title_color = ic_axis_ready ? HistorySeriesColor(HISTORY_SERIES_IC) : UiColors::Muted;

        const float line_height = ImGui::GetTextLineHeight();
        const float gap = UiTheme::ScaleDimension(8.0f);
        const float left_margin = HistoryAxisLabelWidth(*left_axis) + gap * 1.5f;
        const float right_margin = right_axis ? HistoryAxisLabelWidth(*right_axis) + gap * 1.5f : gap * 2.0f;
        const float top_margin = line_height * 1.5f + gap;
        const float x_label_top = line_height * 0.5f + gap * 0.5f;
        const float bottom_margin = x_label_top + line_height * 2.0f + gap;
        const float chart_height = UiTheme::ScaleDimension(270.0f);

        ImGui::Spacing();
        ImGui::InvisibleButton("progress_graph", ImVec2(-1.0f, chart_height + top_margin + bottom_margin));
        const ImVec2 frame_min = ImGui::GetItemRectMin();
        const ImVec2 frame_max = ImGui::GetItemRectMax();
        const bool hovered = ImGui::IsItemHovered();
        const ImVec2 plot_min(frame_min.x + left_margin, frame_min.y + top_margin);
        const ImVec2 plot_max(std::max(plot_min.x + 1.0f, frame_max.x - right_margin), frame_max.y - bottom_margin);
        const float plot_width = plot_max.x - plot_min.x;
        ImDrawList* draw_list = ImGui::GetWindowDrawList();
        const float rounding = UiTheme::ScaleDimension(6.0f);
        draw_list->AddRectFilled(plot_min, plot_max, ImGui::GetColorU32(ImGuiCol_FrameBg), rounding);
        draw_list->AddRect(plot_min, plot_max, ImGui::GetColorU32(UiColors::Border), rounding);

        const ImU32 muted = ImGui::GetColorU32(UiColors::Muted);
        const ImVec4 grid_color(UiColors::Border.x, UiColors::Border.y, UiColors::Border.z, 0.55f);

        draw_list->AddText(frame_min, ImGui::GetColorU32(left_title_color), left_title);
        if (right_axis) {
            const char* right_title = "Unit ratio";
            const float width = ImGui::CalcTextSize(right_title).x;
            draw_list->AddText(ImVec2(frame_max.x - width, frame_min.y), muted, right_title);
        }

        double ticks[kHistoryMaxAxisTicks];
        int tick_count = chart_axis_ticks(left_axis, ticks, kHistoryMaxAxisTicks);
        for (int index = 0; index < tick_count; ++index) {
            float y = 0.0f;
            if (!HistoryValueY(*left_axis, ticks[index], plot_min, plot_max, &y)) {
                continue;
            }
            draw_list->AddLine(ImVec2(plot_min.x, y), ImVec2(plot_max.x, y), ImGui::GetColorU32(grid_color));
            char label[32];
            FormatHistoryAxisTick(*left_axis, ticks[index], label, sizeof(label));
            const ImVec2 size = ImGui::CalcTextSize(label);
            draw_list->AddText(ImVec2(plot_min.x - gap - size.x, y - size.y * 0.5f), muted, label);
        }
        if (right_axis) {
            tick_count = chart_axis_ticks(right_axis, ticks, kHistoryMaxAxisTicks);
            for (int index = 0; index < tick_count; ++index) {
                float y = 0.0f;
                if (!HistoryValueY(*right_axis, ticks[index], plot_min, plot_max, &y)) {
                    continue;
                }
                draw_list->AddLine(ImVec2(plot_max.x - gap * 0.6f, y), ImVec2(plot_max.x, y), muted);
                char label[32];
                FormatHistoryAxisTick(*right_axis, ticks[index], label, sizeof(label));
                draw_list->AddText(ImVec2(plot_max.x + gap, y - line_height * 0.5f), muted, label);
            }
        }

        const float inset = std::min(plot_width * 0.25f, UiTheme::ScaleDimension(14.0f));
        const auto x_of = [&](int index) {
            if (display_count == 1) {
                return plot_min.x + plot_width * 0.5f;
            }
            return plot_min.x + inset + (plot_width - inset * 2.0f) * (float)index / (float)(display_count - 1);
        };

        char sample_label[32];
        FormatHistoryShortDate("2026-12-28", true, sample_label, sizeof(sample_label));
        const float tick_slot = ImGui::CalcTextSize(sample_label).x + gap * 2.0f;
        const int max_x_ticks = std::max(2, std::min(kHistoryMaxWaveTicks, (int)(plot_width / tick_slot)));
        const int x_tick_count = std::min(display_count, max_x_ticks);
        int x_tick_index[kHistoryMaxWaveTicks] = {};
        double x_tick_wave[kHistoryMaxWaveTicks] = {};
        for (int tick = 0; tick < x_tick_count; ++tick) {
            const int index = x_tick_count == 1
                ? display_count - 1
                : (int)(((double)tick * (display_count - 1)) / (x_tick_count - 1) + 0.5);
            x_tick_index[tick] = std::max(0, std::min(display_count - 1, index));
            x_tick_wave[tick] = (double)entries[x_tick_index[tick]].wave;
        }
        double wave_divisor = 1.0;
        const char* wave_suffix = "";
        double largest_wave = 0.0;
        for (int tick = 0; tick < x_tick_count; ++tick) {
            largest_wave = std::max(largest_wave, x_tick_wave[tick]);
        }
        if (largest_wave >= 1.0e6) {
            wave_divisor = 1.0e6;
            wave_suffix = "M";
        } else if (largest_wave >= 1.0e3) {
            wave_divisor = 1.0e3;
            wave_suffix = "K";
        }
        const int wave_decimals = wave_divisor > 1.0
            ? chart_distinct_label_decimals(x_tick_wave, x_tick_count, wave_divisor, 1, 3)
            : 0;
        const bool full_waves = wave_divisor == 1.0 || wave_decimals > 3;
        int first_year = 0;
        int last_year = 0;
        sscanf(entries[0].date, "%d", &first_year);
        sscanf(entries[display_count - 1].date, "%d", &last_year);
        const bool dates_with_year = first_year != last_year;
        for (int tick = 0; tick < x_tick_count; ++tick) {
            const int index = x_tick_index[tick];
            const float x = x_of(index);
            draw_list->AddLine(ImVec2(x, plot_max.y), ImVec2(x, plot_max.y + gap * 0.6f), muted);
            char wave_label[40];
            if (full_waves) {
                FormatLevelValue(entries[index].wave, wave_label, sizeof(wave_label));
            } else {
                char number[32];
                FormatDisplayNumber(x_tick_wave[tick] / wave_divisor, wave_decimals, number, sizeof(number));
                snprintf(wave_label, sizeof(wave_label), "%s%s", number, wave_suffix);
            }
            char date_label[32];
            FormatHistoryShortDate(entries[index].date, dates_with_year, date_label, sizeof(date_label));
            const auto place = [&](const char* text, float y, ImU32 color) {
                const float width = ImGui::CalcTextSize(text).x;
                const float left = std::max(frame_min.x, std::min(x - width * 0.5f, frame_max.x - width));
                draw_list->AddText(ImVec2(left, y), color, text);
            };
            place(wave_label, plot_max.y + x_label_top, ImGui::GetColorU32(ImGuiCol_Text));
            place(date_label, plot_max.y + x_label_top + line_height, muted);
        }

        draw_list->PushClipRect(plot_min, plot_max, true);
        const float line_thickness = UiTheme::ScaleDimension(2.0f);
        const float marker_radius = UiTheme::ScaleDimension(3.6f);

        if (show_targets) {
            const float dash = UiTheme::ScaleDimension(7.0f);
            for (int index = 0; index < display_count; ++index) {
                double targets[HISTORY_SERIES_COUNT] = {};
                int present[HISTORY_SERIES_COUNT] = {};
                int group_of[HISTORY_SERIES_COUNT] = {};
                for (int series = HISTORY_SERIES_LEADER; series < HISTORY_SERIES_COUNT; ++series) {
                    targets[series] = HistorySeriesTarget(entries[index], series);
                    present[series] = visible[series] && targets[series] > 0.0 ? 1 : 0;
                }
                chart_group_equal_values(targets, present, HISTORY_SERIES_COUNT,
                    kHistoryEqualTargetTolerance, group_of);
                const float x0 = index == 0 ? plot_min.x : (x_of(index - 1) + x_of(index)) * 0.5f;
                const float x1 = index == display_count - 1 ? plot_max.x : (x_of(index) + x_of(index + 1)) * 0.5f;
                for (int series = HISTORY_SERIES_LEADER; series < HISTORY_SERIES_COUNT; ++series) {
                    float y = 0.0f;
                    if (!present[series] || !HistoryValueY(unit_axis, targets[series], plot_min, plot_max, &y)) {
                        continue;
                    }
                    int slot = 0;
                    int slots = 0;
                    for (int other = HISTORY_SERIES_LEADER; other < HISTORY_SERIES_COUNT; ++other) {
                        if (group_of[other] == group_of[series]) {
                            slot += other < series ? 1 : 0;
                            ++slots;
                        }
                    }
                    DrawHistoryDashedLine(draw_list, x0, x1, y, plot_min.x, dash, slot, slots,
                        ImGui::GetColorU32(HistorySeriesColor(series)), UiTheme::ScaleDimension(1.5f));
                    if (index + 1 < display_count) {
                        const double next = HistorySeriesTarget(entries[index + 1], series);
                        float next_y = 0.0f;
                        if (next > 0.0 && std::fabs(next - targets[series]) > kHistoryEqualTargetTolerance * next
                            && HistoryValueY(unit_axis, next, plot_min, plot_max, &next_y)) {
                            const ImVec4 faded = UiTheme::Mix(UiColors::PanelBg, HistorySeriesColor(series), 0.6f);
                            draw_list->AddLine(ImVec2(x1, y), ImVec2(x1, next_y), ImGui::GetColorU32(faded), 1.0f);
                        }
                    }
                }
            }
        }

        for (int series = 0; series < HISTORY_SERIES_COUNT; ++series) {
            if (!visible[series]) {
                continue;
            }
            const ChartAxis& axis = series == HISTORY_SERIES_IC ? ic_axis : unit_axis;
            const ImU32 color = ImGui::GetColorU32(HistorySeriesColor(series));
            bool has_previous = false;
            ImVec2 previous;
            for (int index = 0; index < display_count; ++index) {
                double value = 0.0;
                float y = 0.0f;
                if (!HistorySeriesValue(entries[index], series, &value)
                    || !HistoryValueY(axis, value, plot_min, plot_max, &y)) {
                    has_previous = false;
                    continue;
                }
                const ImVec2 point(x_of(index), y);
                if (has_previous) {
                    draw_list->AddLine(previous, point, color, line_thickness);
                }
                previous = point;
                has_previous = true;
            }
            for (int index = 0; index < display_count; ++index) {
                double value = 0.0;
                float y = 0.0f;
                if (HistorySeriesValue(entries[index], series, &value)
                    && HistoryValueY(axis, value, plot_min, plot_max, &y)) {
                    DrawHistoryMarker(draw_list, ImVec2(x_of(index), y), marker_radius,
                        kHistorySeries[series].marker, color, true);
                }
            }
        }

        if (hovered) {
            const float mouse_x = ImGui::GetMousePos().x;
            int hovered_index = 0;
            float best = FLT_MAX;
            for (int index = 0; index < display_count; ++index) {
                const float distance = std::fabs(x_of(index) - mouse_x);
                if (distance < best) {
                    best = distance;
                    hovered_index = index;
                }
            }
            const float hover_x = x_of(hovered_index);
            draw_list->AddLine(ImVec2(hover_x, plot_min.y), ImVec2(hover_x, plot_max.y),
                ImGui::GetColorU32(UiColors::BorderStrong), 1.0f);
            for (int series = 0; series < HISTORY_SERIES_COUNT; ++series) {
                double value = 0.0;
                float y = 0.0f;
                const ChartAxis& axis = series == HISTORY_SERIES_IC ? ic_axis : unit_axis;
                if (visible[series] && HistorySeriesValue(entries[hovered_index], series, &value)
                    && HistoryValueY(axis, value, plot_min, plot_max, &y)) {
                    DrawHistoryMarker(draw_list, ImVec2(hover_x, y), marker_radius * 1.9f,
                        kHistorySeries[series].marker, ImGui::GetColorU32(HistorySeriesColor(series)),
                        false, 2.0f);
                }
            }
            DrawHistoryTooltip(entries[hovered_index], visible);
        }
        draw_list->PopClipRect();

        if (show_targets) {
            DrawHistoryTargetLegend(entries[display_count - 1], visible);
        }
        if (!g_history_log_scale && has_unit && unit_low > 0.0 && unit_high / unit_low >= kHistoryLogHintSpread) {
            ImGui::TextColored(UiColors::Muted,
                "Unit ratios differ by more than 10x: turn on Log scale to read the small ones.");
        }
        if (g_history_log_scale && hidden_by_log > 0) {
            ImGui::TextColored(UiColors::Warning,
                "%d value(s) of 0 cannot be drawn on the log scale.", hidden_by_log);
        }
    }

    DrawSectionBreak();
    if (ImGui::BeginTable("history_table", 4,
        ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg
            | ImGuiTableFlags_ScrollX | ImGuiTableFlags_ScrollY,
        ImVec2(0.0f, FittedTableHeight(display_count, UiTheme::ScaleDimension(280.0f)))))  {
        ImGui::TableSetupColumn("Date", ImGuiTableColumnFlags_WidthStretch, 1.35f);
        ImGui::TableSetupColumn("Wave", ImGuiTableColumnFlags_WidthFixed,
            UiTheme::ScaleDimension(145.0f));
        ImGui::TableSetupColumn("Infinity Castle", ImGuiTableColumnFlags_WidthFixed,
            UiTheme::ScaleDimension(175.0f));
        ImGui::TableSetupColumn("IC Ratio", ImGuiTableColumnFlags_WidthFixed,
            UiTheme::ScaleDimension(175.0f));
        DrawNumericTableHeadersRow();

        for (int i = start_index; i < start_index + display_count; ++i) {
            ImGui::TableNextRow();
            HighlightHoveredTableRow();
            ImGui::TableNextColumn(); ImGui::Text("%s", g_progress[i].date);
            char wave_text[32];
            char level_text[32];
            FormatLevelValue(g_progress[i].wave, wave_text, sizeof(wave_text));
            FormatLevelValue(g_progress[i].infinity_castle_level, level_text, sizeof(level_text));
            ImGui::TableNextColumn(); TableTextRightAligned(wave_text);
            ImGui::TableNextColumn(); TableTextRightAligned(level_text);
            ImGui::TableNextColumn();
            double ic_ratio = 0.0;
            if (HistorySeriesValue(g_progress[i], HISTORY_SERIES_IC, &ic_ratio)) {
                char history_ratio_text[64];
                FormatDisplayNumber(ic_ratio, IcRatioDisplayDecimals(),
                    history_ratio_text, sizeof(history_ratio_text));
                TableTextRightAligned(history_ratio_text);
            } else {
                TableTextRightAligned("-", &UiColors::Muted);
            }
        }
        ImGui::EndTable();
    }
    EndPanel();
}

static void DrawGpwSection()
{
    DrawPanelGap();
    BeginPanel("gpw_input_panel");
    DrawSectionHeading(ICON_COINS, "Gold Per Wave", "Enter your samples to calculate your average gold per wave (GPW).\n\n"
        "456 is the breakeven point:\n"
        "- above 456, GAB is in profit;\n"
        "- below 456, GAB is at a loss.");
    ImGui::Text("Check whether GAB (Gold Auto Battle) is profitable at your current saved wave");
    char wave_text[32];
    FormatLevelValue(g_player.wave, wave_text, sizeof(wave_text));
    ImGui::Text("Wave reached: %s", wave_text);
    ImGui::Text("Saved samples: %d", (int)g_gpw_saved_samples.size());
    if (g_gpw_storage_error) {
        ImGui::TextColored(UiColors::Danger, "GPW sample storage could not be loaded. Check data/settings.json before saving.");
    }
    ImGui::SetNextItemWidth(180.0f);
    ImGui::InputInt("New gold samples", &g_gpw_draft_sample_count);
    DrawHelpMarker("Each saved sample keeps its timestamp, wave and gold.\n\n"
        "GPW is normalized per sample wave,\n"
        "so samples from different dates can be compared.");
    if (g_gpw_draft_sample_count < 0) g_gpw_draft_sample_count = 0;
    if (g_gpw_draft_sample_count > IM_ARRAYSIZE(g_gpw_draft_samples)) g_gpw_draft_sample_count = IM_ARRAYSIZE(g_gpw_draft_samples);
    for (int index = 0; index < g_gpw_draft_sample_count; ++index) {
        ImGui::SetNextItemWidth(260.0f);
        ImGui::InputScalar(("Gold obtained##gpw_sample_" + std::to_string(index)).c_str(),
            ImGuiDataType_S64, &g_gpw_draft_samples[index], &kInt64Step, &kInt64StepFast);
    }

    PushPrimaryButtonStyle();
    ImGui::BeginDisabled(g_gpw_storage_error);
    if (ImGui::Button(ICON_FLOPPY_DISK "  Save Samples & Calculate")) {
        if (g_gpw_draft_sample_count > 0) {
            if (g_player.wave <= 0) {
                g_gpw_error = GPW_CALCULATION_INVALID_WAVE;
                g_gpw_ready = false;
            } else if (g_gpw_saved_samples.size() + (size_t)g_gpw_draft_sample_count > GPW_MAX_SAVED_SAMPLES) {
                snprintf(g_status_message, sizeof(g_status_message), "The saved GPW sample limit has been reached.");
            } else {
                time_t now = time(NULL);
                struct tm* local_time = localtime(&now);
                char timestamp[GPW_TIMESTAMP_LENGTH] = "";
                if (!local_time || strftime(timestamp, sizeof(timestamp), "%Y-%m-%dT%H:%M:%S", local_time) == 0) {
                    snprintf(g_status_message, sizeof(g_status_message), "Failed to generate the GPW sample timestamp.");
                } else {
                    std::vector<GpwSample> updated_samples = g_gpw_saved_samples;
                    bool draft_valid = true;
                    for (int index = 0; index < g_gpw_draft_sample_count; ++index) {
                        if (g_gpw_draft_samples[index] < 0) {
                            g_gpw_error = GPW_CALCULATION_NEGATIVE_SAMPLE;
                            g_gpw_ready = false;
                            draft_valid = false;
                            break;
                        }
                        GpwSample sample = {};
                        snprintf(sample.timestamp, sizeof(sample.timestamp), "%s", timestamp);
                        sample.wave = g_player.wave;
                        sample.gold = g_gpw_draft_samples[index];
                        updated_samples.push_back(sample);
                    }
                    if (draft_valid) {
                        if (!save_gpw_samples(updated_samples.data(), (int)updated_samples.size())) {
                            snprintf(g_status_message, sizeof(g_status_message), "Failed to save GPW samples.");
                        } else {
                            g_gpw_saved_samples.swap(updated_samples);
                            g_gpw_draft_sample_count = 0;
                            RecalculateGpwAnalysis();
                            g_gpw_storage_error = false;
                            MarkDataSaved("gpw_samples");
                        }
                    }
                }
            }
        } else {
            RecalculateGpwAnalysis();
        }
    }
    ImGui::EndDisabled();
    PopPrimaryButtonStyle();
    DrawSaveConfirmation("gpw_samples");

    ImGui::SameLine();
    PushDangerButtonStyle();
    ImGui::BeginDisabled(g_gpw_storage_error || g_gpw_saved_samples.empty());
    if (ImGui::Button(ICON_TRASH_CAN "  Delete All Samples")) {
        ImGui::OpenPopup("Delete All GPW Samples");
    }
    ImGui::EndDisabled();
    PopDangerButtonStyle();
    if (ImGui::BeginPopupModal("Delete All GPW Samples", NULL, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::Text("All %d saved GPW samples will be permanently deleted.", (int)g_gpw_saved_samples.size());
        ImGui::Text("Your other settings are not changed.");
        ImGui::Spacing();
        ImGui::Text("Do you want to delete all the saved samples?");
        PushDangerButtonStyle();
        if (ImGui::Button(ICON_TRASH_CAN "  Delete", ImVec2(UiTheme::ScaleDimension(140.0f), 0.0f))) {
            if (save_gpw_samples(NULL, 0)) {
                g_gpw_saved_samples.clear();
                RecalculateGpwAnalysis();
                snprintf(g_status_message, sizeof(g_status_message), "All GPW samples deleted.");
            } else {
                snprintf(g_status_message, sizeof(g_status_message), "Failed to delete the GPW samples.");
            }
            ImGui::CloseCurrentPopup();
        }
        PopDangerButtonStyle();
        ImGui::SameLine();
        if (ImGui::Button("Cancel", ImVec2(UiTheme::ScaleDimension(140.0f), 0.0f))) {
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
    EndPanel();

    if (!g_gpw_ready) {
        if (g_gpw_storage_error) {
            ImGui::TextColored(UiColors::Danger, "Unable to calculate: fix the GPW sample storage file first.");
            return;
        }
        if (g_gpw_error == GPW_CALCULATION_NO_SAMPLES) {
            ImGui::TextColored(UiColors::Danger, "Unable to calculate: enter at least one gold sample.");
        } else if (g_gpw_error == GPW_CALCULATION_NEGATIVE_SAMPLE) {
            ImGui::TextColored(UiColors::Danger, "Unable to calculate: gold samples cannot be negative.");
        } else if (g_gpw_error == GPW_CALCULATION_INVALID_WAVE) {
            ImGui::TextColored(UiColors::Danger, "Unable to calculate: save Player Data with a valid wave first.");
        } else if (g_gpw_error == GPW_CALCULATION_ALLOCATION_FAILED) {
            ImGui::TextColored(UiColors::Danger, "Unable to calculate: memory allocation failed.");
        } else if (g_gpw_error == GPW_CALCULATION_TOO_MANY_SAMPLES) {
            ImGui::TextColored(UiColors::Danger, "Unable to calculate: too many GPW samples.");
        } else if (g_gpw_error == GPW_CALCULATION_OVERFLOW) {
            ImGui::TextColored(UiColors::Danger, "Unable to calculate: GPW values exceed the supported numeric range.");
        }
        return;
    }

    DrawPanelGap();
    char gpw_average_text[64];
    char gpw_maximum_text[64];
    char gpw_minimum_text[64];
    char profit_average_text[64];
    char profit_maximum_text[64];
    char profit_minimum_text[64];
    FormatGpwResultValue(g_gpw_analysis.gpw.avg, gpw_average_text, sizeof(gpw_average_text));
    FormatGpwResultValue(g_gpw_analysis.gpw.max, gpw_maximum_text, sizeof(gpw_maximum_text));
    FormatGpwResultValue(g_gpw_analysis.gpw.min, gpw_minimum_text, sizeof(gpw_minimum_text));
    FormatGpwResultValue(g_gpw_analysis.profit.avg < 0.0 ? -g_gpw_analysis.profit.avg : g_gpw_analysis.profit.avg,
        profit_average_text, sizeof(profit_average_text));
    FormatGpwResultValue(g_gpw_analysis.profit.max < 0.0 ? -g_gpw_analysis.profit.max : g_gpw_analysis.profit.max,
        profit_maximum_text, sizeof(profit_maximum_text));
    FormatGpwResultValue(g_gpw_analysis.profit.min < 0.0 ? -g_gpw_analysis.profit.min : g_gpw_analysis.profit.min,
        profit_minimum_text, sizeof(profit_minimum_text));
    BeginPanel("gpw_result_panel");
    DrawSectionHeading(ICON_POLL, "Result");
    ImGui::Text("Samples: %d", g_gpw_analysis.sampleCount);
    DrawEyebrowLabel("GPW AVERAGE");
    DrawHeroValue(UiColors::Info, gpw_average_text);
    ImGui::Text("GPW max: %s Gold/wave | min: %s", gpw_maximum_text, gpw_minimum_text);
    ImGui::Text("Profit per wave average: %s%s Gold/wave | max: %s%s | min: %s%s",
        g_gpw_analysis.profit.avg < 0.0 ? "-" : "", profit_average_text,
        g_gpw_analysis.profit.max < 0.0 ? "-" : "", profit_maximum_text,
        g_gpw_analysis.profit.min < 0.0 ? "-" : "", profit_minimum_text);
    ImGui::Spacing();
    if (g_gpw_analysis.isProfitable) {
        ImGui::TextColored(UiColors::Success, "Gold Auto Battle is profitable.");
    } else {
        ImGui::TextColored(UiColors::Danger, "Gold Auto Battle is running at a loss.");
    }
    if (g_gpw_analysis.reliabilityWarning) {
        ImGui::TextColored(UiColors::Warning, "Fewer than five samples: this result may be unreliable.");
    }
    EndPanel();
}

static void DrawGoldAndGABTab()
{
    DrawInvestmentAndCostSection();
    DrawGpwSection();
}

// invalid season inputs are not saved.
static void AutoSaveSeasonInputs()
{
    if (!g_settings_ready || season_inputs_equal(&g_season_inputs, &g_season_inputs_saved)) {
        return;
    }
    char validation_message[256];
    if (!validate_season_inputs(&g_season_inputs, validation_message, sizeof(validation_message))) {
        return;
    }
    // not retried every frame when the write fails.
    g_season_inputs_saved = g_season_inputs;
    if (!save_season_inputs(&g_season_inputs)) {
        snprintf(g_status_message, sizeof(g_status_message), "Failed to save season inputs.");
        return;
    }
    MarkDataSaved("season_data");
}

static void AutoSaveEconomyInputs()
{
    if (!g_settings_ready || economy_inputs_equal(&g_economy, &g_economy_saved)
        || !validate_economy_inputs(&g_economy)) {
        return;
    }
    g_economy_saved = g_economy;
    if (!save_economy_inputs(&g_economy)) {
        snprintf(g_status_message, sizeof(g_status_message), "Failed to save calculator inputs.");
    }
}

// also called on close, when the edited field is still active.
void SavePendingInputs()
{
    AutoSaveSeasonInputs();
    AutoSaveEconomyInputs();
}

static void FormatSeasonGold(long double amount, char* out, size_t out_size)
{
    if (!std::isfinite(amount)) {
        snprintf(out, out_size, "%s", kOutOfRangeText);
        return;
    }
    const long double absolute_amount = amount < 0.0L ? -amount : amount;
    const char* sign = amount < 0.0L ? "-" : "";
    const int decimals = ActiveUiSettings().decimal_places;
    char number[128];
    if (absolute_amount >= 1.0e15L) {
        FormatDisplayNumber(absolute_amount / 1.0e15L, decimals, number, sizeof(number));
        snprintf(out, out_size, "%s%sQ", sign, number);
    } else if (absolute_amount >= 1.0e12L) {
        FormatDisplayNumber(absolute_amount / 1.0e12L, decimals, number, sizeof(number));
        snprintf(out, out_size, "%s%sT", sign, number);
    } else if (absolute_amount >= 1.0e9L) {
        FormatDisplayNumber(absolute_amount / 1.0e9L, decimals, number, sizeof(number));
        snprintf(out, out_size, "%s%sB", sign, number);
    } else if (absolute_amount >= 1.0e6L) {
        FormatDisplayNumber(absolute_amount / 1.0e6L, decimals, number, sizeof(number));
        snprintf(out, out_size, "%s%sM", sign, number);
    } else if (absolute_amount >= 1.0e3L) {
        FormatDisplayNumber(absolute_amount / 1.0e3L, decimals, number, sizeof(number));
        snprintf(out, out_size, "%s%sK", sign, number);
    } else {
        FormatDisplayNumber(amount, decimals, out, out_size);
    }
}

static int BuildUnitTargets(UnitTarget* units, int capacity)
{
    int count = 0;
    if (capacity < 3) {
        return 0;
    }
    units[count++] = {UNIT_TYPE_LEADER, g_player.leader_level, (double)g_player.recommended_ratios.leader};
    units[count++] = {UNIT_TYPE_TOWN_ARCHERS, g_player.town_archer_level,
        (double)g_player.recommended_ratios.town_archer};
    units[count++] = {UNIT_TYPE_CASTLE, g_player.castle_level, (double)g_player.recommended_ratios.castle};
    for (int index = 0; index < g_custom_hero_count && count < capacity; ++index) {
        units[count++] = {UNIT_TYPE_CUSTOM_HERO, g_custom_heroes[index].level,
            (double)g_custom_heroes[index].target_ratio};
    }
    return count;
}

static RatioCostTotals CalculateCurrentRatioCostTotals(long double season_pace)
{
    UnitTarget units[3 + 32];
    const int count = BuildUnitTargets(units, (int)(sizeof(units) / sizeof(units[0])));
    RatioCostTotals totals = {};
    calculate_ratio_cost_totals(units, count, (long double)g_player.wave, season_pace, &totals);
    return totals;
}

static long double CalculateSeasonTargetCosts(const SeasonAnalysis& season)
{
    return CalculateCurrentRatioCostTotals(season.pace).maintenance_cost;
}

struct SeasonIncomeSource {
    const char* name;
    long double amount;
    long double quota;
    int color_index;
};

// fixed per source, so colors stay the same when optional ones appear.
static constexpr int kIncomeColorGab = 0;
static constexpr int kIncomeColorGoldenTree = 1;
static constexpr int kIncomeColorSeasonal = 2;
static constexpr int kIncomeColorIc = 3;
static constexpr int kIncomeColorTab = 4;
static constexpr int kIncomeColorFab = 5;

static bool DrawSeasonIncomeRow(const SeasonIncomeSource& source, bool highlighted)
{
    char amount_text[64];
    char quota_text[64];
    FormatSeasonGold(source.amount, amount_text, sizeof(amount_text));
    FormatDisplayNumber((double)(source.quota * 100.0L), ActiveUiSettings().decimal_places,
        quota_text, sizeof(quota_text));
    ImGui::TableNextRow();
    HighlightHoveredTableRow();
    if (highlighted) {
        ImGui::TableSetBgColor(ImGuiTableBgTarget_RowBg1, ImGui::GetColorU32(UiColors::TableRowHover));
    }
    ImGui::TableNextColumn();
    const ImVec2 cursor = ImGui::GetCursorScreenPos();
    const float swatch = UiTheme::ScaleDimension(12.0f);
    const float swatch_y = cursor.y + (ImGui::GetTextLineHeight() - swatch) * 0.5f;
    if (g_season_analysis.has_gab) {
        ImGui::GetWindowDrawList()->AddRectFilled(ImVec2(cursor.x, swatch_y),
            ImVec2(cursor.x + swatch, swatch_y + swatch),
            ImGui::GetColorU32(UiTheme::DataSeriesColor(source.color_index)), UiTheme::ScaleDimension(3.0f));
        ImGui::SetCursorScreenPos(ImVec2(cursor.x + swatch + UiTheme::ScaleDimension(10.0f), cursor.y));
    }
    ImGui::TextUnformatted(source.name);
    ImGui::TableNextColumn();
    char amount_display[80];
    snprintf(amount_display, sizeof(amount_display), "%s Gold", amount_text);
    TableTextRightAligned(amount_display);
    ImGui::TableNextColumn();
    if (g_season_analysis.has_gab) {
        char quota_display[72];
        snprintf(quota_display, sizeof(quota_display), "%s%%", quota_text);
        TableTextRightAligned(quota_display);
    } else {
        TableTextRightAligned("-", &UiColors::Muted);
    }
    return ImGui::TableGetHoveredRow() == ImGui::TableGetRowIndex();
}

static void DrawSeasonIncomeTooltip(const SeasonIncomeSource& source)
{
    char amount_text[64];
    char quota_text[64];
    FormatSeasonGold(source.amount, amount_text, sizeof(amount_text));
    FormatDisplayNumber((double)(source.quota * 100.0L), ActiveUiSettings().decimal_places,
        quota_text, sizeof(quota_text));
    ImGui::BeginTooltip();
    ImGui::PushFont(GetUiBoldFont());
    ImGui::TextUnformatted(source.name);
    ImGui::PopFont();
    ImGui::TextColored(UiColors::Subheading, "Income: %s Gold", amount_text);
    ImGui::TextColored(UiColors::Subheading, "Share: %s%%", quota_text);
    ImGui::EndTooltip();
}

static void DrawSeasonIncomeSummary()
{
    char income_text[64];
    char gab_min_text[64];
    char gab_max_text[64];
    FormatSeasonGold(g_season_analysis.income_per_season, income_text, sizeof(income_text));
    FormatSeasonGold(g_season_analysis.gab_min, gab_min_text, sizeof(gab_min_text));
    FormatSeasonGold(g_season_analysis.gab_max, gab_max_text, sizeof(gab_max_text));
    if (g_season_analysis.has_gab) {
        ImGui::TextColored(UiColors::Success, "Total income: %s Gold", income_text);
        ImGui::Text("GAB range from saved GPW samples: %s to %s Gold", gab_min_text, gab_max_text);
    } else {
        ImGui::TextDisabled("Total income: needs saved GPW samples.");
    }

    if (!g_season_analysis.has_gab) {
        ImGui::TextDisabled("Season surplus / deficit: needs saved GPW samples.");
    } else if (AllTargetRatiosSet()) {
        const long double target_costs = CalculateSeasonTargetCosts(g_season_analysis);
        const long double surplus = calculate_season_balance(g_season_analysis.income_per_season, target_costs);
        char target_cost_text[64];
        char surplus_text[64];
        FormatSeasonGold(target_costs, target_cost_text, sizeof(target_cost_text));
        FormatSeasonGold(surplus, surplus_text, sizeof(surplus_text));
        ImGui::Text("Cost to sustain current target ratios next season: %s Gold", target_cost_text);
        ImGui::TextColored(surplus >= 0.0L ? UiColors::Success : UiColors::Warning,
            "Season surplus / deficit: %s Gold", surplus_text);
    } else {
        ImGui::TextDisabled("Season surplus / deficit: %s", kMissingTargetRatiosText);
    }
}

static void DrawSeasonIncomeTableAndChart()
{
    static int s_hovered_source = -1;
    SeasonIncomeSource sources[6];
    int count = 0;
    if (g_season_analysis.has_gab) {
        sources[count++] = {"GAB (average)", g_season_analysis.gab, g_season_analysis.gab_quota, kIncomeColorGab};
    }
    if (g_season_inputs.tab_hours > 0.0) {
        sources[count++] = {"TAB", g_season_analysis.tab, g_season_analysis.tab_quota, kIncomeColorTab};
    }
    if (g_season_analysis.golden_tree > 0.0L) {
        sources[count++] = {"Golden Tree", g_season_analysis.golden_tree, g_season_analysis.golden_tree_quota,
            kIncomeColorGoldenTree};
    }
    if (g_season_inputs.fab_hours > 0.0) {
        sources[count++] = {"FAB (additional)", g_season_analysis.fab, g_season_analysis.fab_quota, kIncomeColorFab};
    }
    if (g_season_analysis.ic > 0.0L) {
        sources[count++] = {"Infinity Castle", g_season_analysis.ic, g_season_analysis.ic_quota, kIncomeColorIc};
    }
    if (g_season_analysis.seasonal > 0.0L) {
        sources[count++] = {"Seasonal colonies", g_season_analysis.seasonal, g_season_analysis.seasonal_quota,
            kIncomeColorSeasonal};
    }

    const float source_width = UiTheme::ScaleDimension(230.0f);
    const float gold_width = UiTheme::ScaleDimension(200.0f);
    const float share_width = UiTheme::ScaleDimension(110.0f);
    const float table_width = source_width + gold_width + share_width + ImGui::GetStyle().CellPadding.x * 6.0f;
    const float radius = UiTheme::ScaleDimension(115.0f);
    const float inner_radius = radius * 0.58f;
    const float pie_area = radius * 2.0f + UiTheme::ScaleDimension(24.0f);

    if (!ImGui::BeginTable("season_income_layout", 2, ImGuiTableFlags_SizingFixedFit)) {
        return;
    }
    ImGui::TableSetupColumn("##income_table", ImGuiTableColumnFlags_WidthFixed, table_width);
    ImGui::TableSetupColumn("##income_chart", ImGuiTableColumnFlags_WidthStretch);
    ImGui::TableNextRow();
    ImGui::TableNextColumn();
    int row_hovered = -1;
    if (ImGui::BeginTable("season_income_table", 3,
        ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingFixedFit)) {
        ImGui::TableSetupColumn("Source", ImGuiTableColumnFlags_WidthFixed, source_width);
        ImGui::TableSetupColumn("Gold", ImGuiTableColumnFlags_WidthFixed, gold_width);
        ImGui::TableSetupColumn("Share", ImGuiTableColumnFlags_WidthFixed, share_width);
        DrawNumericTableHeadersRow();
        for (int index = 0; index < count; ++index) {
            if (DrawSeasonIncomeRow(sources[index], index == s_hovered_source)) {
                row_hovered = index;
            }
        }
        ImGui::EndTable();
    }
    ImGui::Spacing();
    ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + table_width);
    DrawSeasonIncomeSummary();
    ImGui::PopTextWrapPos();

    ImGui::TableNextColumn();
    const float column_left = ImGui::GetCursorPosX();
    const float column_width = ImGui::GetContentRegionAvail().x;
    const auto centre_text = [&](const char* text) {
        const float width = ImGui::CalcTextSize(text).x;
        ImGui::SetCursorPosX(column_left + std::max(0.0f, (column_width - width) * 0.5f));
    };
    int slice_hovered = -1;
    if (g_season_analysis.has_gab && count > 0) {
        double shares[6] = {};
        ImVec4 colors[6];
        for (int index = 0; index < count; ++index) {
            shares[index] = (double)sources[index].amount;
            colors[index] = UiTheme::DataSeriesColor(sources[index].color_index);
        }
        const char* title = "Income by source";
        ImGui::PushFont(GetUiBoldFont());
        centre_text(title);
        ImGui::TextColored(UiColors::Heading, "%s", title);
        ImGui::PopFont();
        const char* subtitle = "Share of the season income";
        centre_text(subtitle);
        ImGui::TextColored(UiColors::Muted, "%s", subtitle);

        ImGui::SetCursorPosX(column_left + std::max(0.0f, (column_width - pie_area) * 0.5f));
        const ImVec2 pie_origin = ImGui::GetCursorScreenPos();
        slice_hovered = DrawPieChart(shares, colors, count, radius, pie_area, row_hovered, inner_radius);

        const ImVec2 centre(pie_origin.x + pie_area * 0.5f, pie_origin.y + pie_area * 0.5f);
        const int shown = slice_hovered >= 0 ? slice_hovered : row_hovered;
        char value_text[64];
        char label_text[64];
        if (shown >= 0) {
            FormatSeasonGold(sources[shown].amount, value_text, sizeof(value_text));
            snprintf(label_text, sizeof(label_text), "%s", sources[shown].name);
        } else {
            FormatSeasonGold(g_season_analysis.income_per_season, value_text, sizeof(value_text));
            snprintf(label_text, sizeof(label_text), "Total");
        }
        ImDrawList* draw_list = ImGui::GetWindowDrawList();
        const float line_height = ImGui::GetTextLineHeight();
        const ImVec2 label_size = ImGui::CalcTextSize(label_text);
        draw_list->AddText(ImVec2(centre.x - label_size.x * 0.5f, centre.y - line_height),
            ImGui::GetColorU32(UiColors::Muted), label_text);
        ImGui::PushFont(GetUiBoldFont());
        const ImVec2 value_size = ImGui::CalcTextSize(value_text);
        draw_list->AddText(ImVec2(centre.x - value_size.x * 0.5f, centre.y),
            ImGui::GetColorU32(shown >= 0 ? UiTheme::DataSeriesColor(sources[shown].color_index)
                                          : UiColors::Success), value_text);
        ImGui::PopFont();
        if (slice_hovered >= 0) {
            DrawSeasonIncomeTooltip(sources[slice_hovered]);
        }
    } else {
        const char* note = "The income chart needs saved GPW samples.";
        centre_text(note);
        ImGui::TextColored(UiColors::Muted, "%s", note);
    }
    ImGui::EndTable();
    s_hovered_source = slice_hovered >= 0 ? slice_hovered : row_hovered;
}

struct IcPeriodPreset {
    double days;
    const char* label;
};
static const IcPeriodPreset kIcPeriodPresets[] = {
    {7.0, "1 week (7 days)"},
    {14.0, "2 weeks (14 days)"},
    {GAME_IC_PROGRESSION_DEFAULT_PERIOD_DAYS, "5 seasons (25 days, default)"},
    {30.0, "1 month (30 days)"},
    {90.0, "3 months (90 days)"},
    {180.0, "6 months (180 days)"},
    {365.0, "1 year (365 days)"},
    {GAME_IC_PROGRESSION_MAX_PERIOD_DAYS, "2 years (730 days)"},
};

static void DrawIcPeriodCombo()
{
    const IcPeriodPreset* selected = nullptr;
    for (const IcPeriodPreset& preset : kIcPeriodPresets) {
        if (preset.days == g_season_inputs.ic_period_days) {
            selected = &preset;
        }
    }
    char custom_label[48];
    snprintf(custom_label, sizeof(custom_label), "%g days", g_season_inputs.ic_period_days);
    if (ImGui::BeginCombo("Period", selected ? selected->label : custom_label)) {
        for (const IcPeriodPreset& preset : kIcPeriodPresets) {
            if (ImGui::Selectable(preset.label, selected == &preset)) {
                g_season_inputs.ic_period_days = preset.days;
            }
        }
        ImGui::EndCombo();
    }
}

static void DrawIcProgressionTable()
{
    IcProgression progression = {};
    calculate_ic_progression((long double)g_player.wave, (long double)g_player.infinity_castle_level,
        g_season_analysis.pace, g_season_analysis.uc_per_season, g_season_inputs.ic_period_days,
        g_season_inputs.unused_uc, &progression);
    DrawSectionBreak();
    DrawSubsectionHeading("IC Progression");
    if (!progression.is_valid) {
        if (!(g_season_inputs.ic_period_days > 0.0
                && g_season_inputs.ic_period_days <= GAME_IC_PROGRESSION_MAX_PERIOD_DAYS)) {
            ImGui::TextColored(UiColors::Muted, "Choose an IC progression period (up to 2 years).");
        } else {
            ImGui::TextColored(UiColors::Muted, "Save Player Data and a valid pace to project the IC ratio.");
        }
        return;
    }
    char max_ratio_text[32];
    FormatDisplayNumber((double)progression.max_ic_ratio * kIcRatioDisplayScale, IcRatioDisplayDecimals(),
        max_ratio_text, sizeof(max_ratio_text));
    ImGui::TextColored(UiColors::Danger, "Max IC ratio (x1000) with this pace: %s", max_ratio_text);
    ImGui::SameLine();
    DrawHelpMarker("Max IC ratio = UC per season / (10 x pace)\n\n"
        "The ratio the IC tends to when every UC\n"
        "is turned into levels (10 UC per level).\n\n"
        "Ratios are shown x1000 (IC level / wave x 1000).");
    if (ImGui::BeginTable("ic_progression_table", 5,
        ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingStretchSame
            | ImGuiTableFlags_NoSavedSettings)) {
        ImGui::TableSetupColumn("Day");
        ImGui::TableSetupColumn("Wave");
        ImGui::TableSetupColumn("IC level");
        ImGui::TableSetupColumn("IC ratio (x1000)");
        ImGui::TableSetupColumn("Change");
        DrawNumericTableHeadersRow();
        for (int index = 0; index < progression.row_count; ++index) {
            const IcProgressionRow& row = progression.rows[index];
            char text[64];
            ImGui::TableNextRow();
            HighlightHoveredTableRow();
            ImGui::TableNextColumn();
            FormatDisplayNumber((double)row.day, 0, text, sizeof(text));
            ImGui::TextUnformatted(text);
            ImGui::TableNextColumn();
            FormatDisplayNumber((double)row.wave, 0, text, sizeof(text));
            TableTextRightAligned(text);
            ImGui::TableNextColumn();
            FormatDisplayNumber((double)row.level, 0, text, sizeof(text));
            TableTextRightAligned(text);
            ImGui::TableNextColumn();
            FormatDisplayNumber((double)row.ratio * kIcRatioDisplayScale, IcRatioDisplayDecimals(), text, sizeof(text));
            TableTextRightAligned(text);
            ImGui::TableNextColumn();
            if (row.has_change) {
                char percent[72];
                FormatDisplayNumber((double)(row.change * 100.0L), ActiveUiSettings().decimal_places, text, sizeof(text));
                snprintf(percent, sizeof(percent), "%s%%", text);
                TableTextRightAligned(percent);
            } else {
                TableTextRightAligned("-", &UiColors::Muted);
            }
        }
        ImGui::EndTable();
    }
}

static void DrawSeasonAnalysisSection()
{
    RecalculateSeasonAnalysis();
    DrawSectionHeading(ICON_SLIDERS, "Season Model Inputs",
        "Set the season time, gold sources, colony assumptions\n"
        "and the optional IC planning.\n\n"
        "Inputs are saved automatically when you change them.");

    const int input_columns = ImGui::GetContentRegionAvail().x < 960.0f ? 1 : 2;
    const float available_width = ImGui::GetContentRegionAvail().x;
    const float column_spacing = ImGui::GetStyle().ItemSpacing.x;
    const float section_width = input_columns == 1
        ? available_width
        : (available_width - column_spacing) * 0.5f;
    for (int section = 0; section < 4; ++section) {
            if (input_columns == 2 && section % 2 != 0) {
                ImGui::SameLine(0.0f, column_spacing);
            }

            if (section == 0) {
                BeginPanel("season_time_inputs", ImVec2(section_width, 0.0f));
                DrawSectionHeading(ICON_CLOCK, "Time & Pace", kGabModelHelpText);
                DrawDurationInput("Closed time", "closed_hours", &g_season_inputs.closed_hours);
                DrawDurationInput("Dragon / Hell Mode", "dragon_hours", &g_season_inputs.dragon_hm_hours);
                DrawDurationInput("TAB time", "tab_hours", &g_season_inputs.tab_hours);
                ImGui::SetNextItemWidth(SeasonValueInputWidth());
                InputNonNegativeInt64("Skipped waves (+30 each)", &g_season_inputs.skips,
                    &kInt64Step, &kInt64StepFast);
                ImGui::SetNextItemWidth(SeasonValueInputWidth());
                InputNonNegativeDouble("Seconds per IC kill", &g_season_inputs.kill_seconds,
                    1.0, 10.0, "%.2f");
                EndPanel();
            } else if (section == 1) {
                BeginPanel("season_gold_source_inputs", ImVec2(section_width, 0.0f));
                DrawSectionHeading(ICON_COINS, "Gold Sources");
                bool world1_done = g_season_inputs.world1_complete != 0;
                bool wheel = g_season_inputs.wheel != 0;
                bool whip = g_season_inputs.whip != 0;
                if (ImGui::Checkbox("World 1 complete", &world1_done)) {
                    g_season_inputs.world1_complete = world1_done ? 1 : 0;
                    ComputeRatios();
                }
                if (ImGui::Checkbox("Wheel (FAB)", &wheel)) {
                    g_season_inputs.wheel = wheel ? 1 : 0;
                }
                ImGui::SameLine();
                if (ImGui::Checkbox("Whip (FAB)", &whip)) {
                    g_season_inputs.whip = whip ? 1 : 0;
                }

                const double previous_fab_hours = g_season_inputs.fab_hours;
                const bool fab_hours_changed = DrawDurationInput(
                    "FAB time", "fab_hours", &g_season_inputs.fab_hours);
                if (fab_hours_changed
                    && previous_fab_hours <= 0.0 && g_season_inputs.fab_hours > 0.0
                    && !g_season_inputs.wheel && !g_season_inputs.whip) {
                    g_season_inputs.wheel = 1;
                    g_season_inputs.whip = 1;
                }
                EndPanel();
            } else if (section == 2) {
                BeginPanel("season_colony_inputs", ImVec2(section_width, 0.0f));
                DrawSectionHeading(ICON_FLAG, "Colonies & Season Assumptions");
                int seasonal_mode = (int)g_season_inputs.seasonal_gold_mode;
                SetInlineItemWidth("Colony gold");
                if (ImGui::Combo("Colony gold", &seasonal_mode,
                    "Auto (260 x wave)\0Manual gold per tick\0\0")) {
                    g_season_inputs.seasonal_gold_mode = (SeasonalGoldMode)seasonal_mode;
                }
                ImGui::SetNextItemWidth(SeasonValueInputWidth());
                InputIntInRange("Owned days (1-10)", &g_season_inputs.owned_days,
                    1, 1, 1, GAME_SEASONAL_CYCLE_DAYS);
                if (g_season_inputs.seasonal_gold_mode == SEASONAL_GOLD_MANUAL) {
                    ImGui::SetNextItemWidth(SeasonValueInputWidth());
                    InputNonNegativeDouble("Gold per colony tick",
                        &g_season_inputs.seasonal_gold_per_tick, 1000.0, 10000.0, "%.0f");
                }
                bool custom_tree_hours = g_season_inputs.custom_golden_tree_hours != 0;
                if (ImGui::Checkbox("Override Golden Tree time", &custom_tree_hours)) {
                    g_season_inputs.custom_golden_tree_hours = custom_tree_hours ? 1 : 0;
                }
                if (custom_tree_hours) {
                    DrawDurationInput("Golden Tree time", "golden_tree_hours",
                        &g_season_inputs.golden_tree_hours);
                }
                int wave_reference = (int)g_season_inputs.wave_reference;
                SetInlineItemWidth("Wave reference");
                if (ImGui::Combo("Wave reference", &wave_reference,
                    "Sheet (current wave)\0Precise (season midpoint)\0\0")) {
                    g_season_inputs.wave_reference = (WaveReference)wave_reference;
                }
                EndPanel();
            } else {
                BeginPanel("season_uc_planner_inputs", ImVec2(section_width, 0.0f));
                DrawSectionHeading(ICON_CALENDAR_CHECK, "UC Planner");
                if (g_season_inputs.kill_seconds > 0.0) {
                    DrawDurationInput("UC spending time", "uc_planner_hours",
                        &g_season_inputs.uc_planner_hours);
                    ImGui::SetNextItemWidth(SeasonValueInputWidth());
                    InputNonNegativeDouble("UC to spend", &g_season_inputs.uc_to_use,
                        10.0, 100.0, "%.0f");
                } else {
                    ImGui::TextDisabled("Set a positive IC kill time to enable UC planning.");
                }
                DrawSectionBreak();
                DrawSubsectionHeading("IC Progression");
                ImGui::SetNextItemWidth(SeasonValueInputWidth());
                DrawIcPeriodCombo();
                ImGui::SetNextItemWidth(SeasonValueInputWidth());
                InputNonNegativeDouble("Unused UC", &g_season_inputs.unused_uc, 10.0, 100.0, "%.0f");
                EndPanel();
            }
    }

    {
        char validation_message[256];
        if (!validate_season_inputs(&g_season_inputs, validation_message, sizeof(validation_message))) {
            ImGui::TextColored(UiColors::Warning, ICON_TRIANGLE_EXCLAMATION "  Not saved: %s", validation_message);
        } else {
            ImGui::AlignTextToFramePadding();
            ImGui::TextDisabled(ICON_CIRCLE_CHECK "  Changes are saved automatically.");
            DrawSaveConfirmation("season_data");
        }
    }

    RecalculateSeasonAnalysis();
    if (!g_season_analysis.is_valid) {
        DrawPanelGap();
        BeginPanel("season_validation_panel");
        DrawSectionHeading(ICON_TRIANGLE_EXCLAMATION, "Season Results");
        ImGui::TextColored(UiColors::Warning, "%s",
            g_season_analysis.validation_message[0] ? g_season_analysis.validation_message
                : "Save valid Player Data and configure a valid pace before calculating season income.");
        EndPanel();
    } else {
        DrawPanelGap();
        BeginPanel("season_pace_results");
        DrawSectionHeading(ICON_GAUGE, "Season Pace");
        ImGui::Text("Pace: %.3Lf total waves | IC farming: %.3Lf h | Uptime: %.3Lf h",
            g_season_analysis.pace, g_season_analysis.ic_hours, g_season_analysis.uptime_hours);
        ImGui::Text("Open: %.3Lf h | Waves fought: %.2Lf | Victory animation: %.2Lf s (%.3Lf h)",
            g_season_analysis.game_open_hours, g_season_analysis.waves_fought,
            g_season_analysis.wasted_seconds, g_season_analysis.wasted_hours);
        ImGui::Text("Golden Tree time: %.3Lf h", g_season_analysis.golden_tree_hours);
        EndPanel();

        DrawPanelGap();
        BeginPanel("season_income_results");
        DrawSectionHeading(ICON_PIGGY_BANK, "Gold Income Per Season");
        if (g_gpw_storage_error) {
            ImGui::TextColored(UiColors::Danger, "Saved GPW samples could not be loaded; check data/settings.json.");
        } else if (!g_season_analysis.has_gab) {
            ImGui::TextColored(UiColors::Warning,
                "No saved GPW samples: GAB and the total income are not estimated.\n"
                "Save GPW samples in the Investments tab to see them.");
        }
        DrawSeasonIncomeTableAndChart();
        EndPanel();

        DrawPanelGap();
        BeginPanel("season_ic_results");
        DrawSectionHeading(ICON_MAP, "UC & Infinity Castle");
        ImGui::Text("UC/hour: %.2Lf | UC/season: %.2Lf | UC needed to maintain IC ratio: %.2Lf | UC surplus: %.2Lf",
            g_season_analysis.uc_per_hour, g_season_analysis.uc_per_season,
            g_season_analysis.uc_needed, g_season_analysis.uc_surplus);
        if (g_season_analysis.has_kill_planning) {
            ImGui::Text("Maintenance kill time: %.2Lf s | Spend UC time: %.2Lf s | UC used in entered hours: %.2Lf",
                g_season_analysis.maintenance_time_seconds, g_season_analysis.time_to_use_seconds,
                g_season_analysis.uc_used);
            ImGui::Text("TAB cost per kill: %.2Lf Gold | Daily gold from +20 IC levels: %.2Lf | Return point: %.4Lf days",
                g_season_analysis.tab_cost_per_kill, g_season_analysis.daily_gain_of_kill,
                g_season_analysis.return_point_days);
        }
        DrawIcProgressionTable();
        EndPanel();
    }
}

static void DrawUpgradingCostTab() {
    DrawTabIntro("Calculate gold cost for upgrades.");

    BeginPanel("upgrade_inputs_panel");
    DrawSectionHeading(ICON_CALCULATOR, "Upgrade Cost");
    ImGui::SetNextItemWidth(320.0f);
    ImGui::Combo("Upgrade Type", &g_upgrade_type, "Castle\0Town Archers\0Hero/Leader/Tower\0");
    ImGui::SetNextItemWidth(320.0f);
    ImGui::InputScalar("From level", ImGuiDataType_S64, &g_upgrade_from);
    ImGui::SetNextItemWidth(320.0f);
    ImGui::InputScalar("To level", ImGuiDataType_S64, &g_upgrade_to);

    PushPrimaryButtonStyle();
    if (ImGui::Button(ICON_CALCULATOR "  Compute Cost")) {
        if (g_upgrade_from >= 0 && g_upgrade_to > g_upgrade_from) {
            UnitType unit_type = g_upgrade_type == 0 ? UNIT_TYPE_CASTLE
                : (g_upgrade_type == 1 ? UNIT_TYPE_TOWN_ARCHERS : UNIT_TYPE_LEADER);
            g_upgrade_cost = cost_function(unit_type, (long double)g_upgrade_to)
                - cost_function(unit_type, (long double)g_upgrade_from);
            g_upgrade_ready = true;
        } else {
            g_upgrade_ready = false;
            g_upgrade_cost = 0.0L;
        }
    }
    PopPrimaryButtonStyle();
    EndPanel();

    if (g_upgrade_ready) {
        char cost_text[64];
        FormatGoldValue(g_upgrade_cost, cost_text, sizeof(cost_text));
        DrawPanelGap();
        BeginPanel("upgrade_result_panel");
        DrawSectionHeading(ICON_CIRCLE_CHECK, "Calculation Result");
        DrawEyebrowLabel("ESTIMATED COST");
        DrawHeroValue(UiColors::Success, cost_text);
        ImGui::TextColored(UiColors::Success, "Gold");
        EndPanel();
        ImGui::Spacing();
    } else {
        ImGui::Spacing();
        ImGui::TextDisabled("Enter valid levels and press Compute Cost.");
    }

}

static void FormatSeasonMoment(long long seconds, char* out, size_t out_size)
{
    char iso[WAVE_API_TIMESTAMP_BYTES];
    int year = 0, month = 0, day = 0, hour = 0, minute = 0;
    if (!format_iso8601_utc(seconds, iso, sizeof(iso))
        || std::sscanf(iso, "%d-%d-%dT%d:%d", &year, &month, &day, &hour, &minute) != 5
        || month < 1 || month > 12) {
        snprintf(out, out_size, "-");
        return;
    }
    static const char* kMonths[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun",
        "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
    static const char* kWeekdays[] = {"Thu", "Fri", "Sat", "Sun", "Mon", "Tue", "Wed"};
    const long long days = seconds >= 0 ? seconds / 86400 : (seconds - 86399) / 86400;
    const char* weekday = kWeekdays[((days % 7) + 7) % 7];   // 1970-01-01 was a thursday
    snprintf(out, out_size, "%s %d %s, %02d:%02d", weekday, day, kMonths[month - 1], hour, minute);
}

static void FormatSeasonDuration(double hours, char* out, size_t out_size)
{
    const long long minutes = (long long)std::llround(std::max(0.0, hours) * 60.0);
    const long long days = minutes / (24 * 60);
    const long long rest_hours = (minutes / 60) % 24;
    if (days > 0) {
        snprintf(out, out_size, "%lld d %lld h", days, rest_hours);
    } else {
        snprintf(out, out_size, "%lld h %lld min", rest_hours, minutes % 60);
    }
}

static void DrawSeasonWindowSummary(long long start, long long end, double elapsed_h, double remaining_h)
{
    char start_text[48];
    char end_text[48];
    char elapsed_text[32];
    char remaining_text[32];
    FormatSeasonMoment(start, start_text, sizeof(start_text));
    FormatSeasonMoment(end, end_text, sizeof(end_text));
    FormatSeasonDuration(elapsed_h, elapsed_text, sizeof(elapsed_text));
    FormatSeasonDuration(remaining_h, remaining_text, sizeof(remaining_text));
    const char* labels[] = {"Start (UTC)", "End (UTC)", "Elapsed", "Remaining"};
    const char* values[] = {start_text, end_text, elapsed_text, remaining_text};
    if (ImGui::BeginTable("season_window_summary", 4,
            ImGuiTableFlags_SizingStretchSame | ImGuiTableFlags_NoSavedSettings)) {
        for (int column = 0; column < 4; ++column) {
            ImGui::TableNextColumn();
            DrawEyebrowLabel(labels[column]);
            ImGui::PushFont(GetUiBoldFont());
            ImGui::TextColored(UiColors::Heading, "%s", values[column]);
            ImGui::PopFont();
        }
        ImGui::EndTable();
    }
    const double total_h = elapsed_h + remaining_h;
    const float progress = total_h > 0.0 ? (float)std::min(1.0, elapsed_h / total_h) : 0.0f;
    const float bar_height = UiTheme::ScaleDimension(8.0f);
    ImGui::PushStyleColor(ImGuiCol_PlotHistogram, UiColors::Accent);
    ImGui::PushStyleColor(ImGuiCol_FrameBg, UiTheme::SecondaryButtonColor(1));
    ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, bar_height * 0.5f);
    ImGui::ProgressBar(progress, ImVec2(-1.0f, bar_height), "");
    ImGui::PopStyleVar(2);
    ImGui::PopStyleColor(2);
    ImGui::Spacing();
}

static void DrawObservedSeasonPanel() {
    BeginPanel("observed_season_panel");
    DrawSectionHeading(ICON_CALENDAR_CHECK, "Current Season (observed)",
        "Uses the season window returned by the game server\n"
        "and all your wave data points (Player Data records\n"
        "and API samples) to measure the pace since the season started.");
    if (!g_api_settings.has_season_window) {
        ImGui::TextColored(UiColors::Muted, "The season window comes from the game server: save your in-game name in Player Data to enable this section.");
        EndPanel();
        return;
    }
    const long long now = CurrentUtcSeconds();
    const double elapsed_h = std::max(0.0, (double)(now - g_api_settings.season_start) / 3600.0);
    const double remaining_h = std::max(0.0, (double)(g_api_settings.season_end - now) / 3600.0);
    DrawSeasonWindowSummary(g_api_settings.season_start, g_api_settings.season_end,
        std::min(elapsed_h, (double)GAME_SEASON_HOURS), remaining_h);

    std::vector<WavePoint> points;
    for (int index = 0; index < g_progress_count; ++index) {
        time_t timestamp = 0;
        bool has_time = false;
        if (ParseProgressTimestamp(g_progress[index].date, &timestamp, &has_time)) {
            points.push_back({(long long)timestamp, g_progress[index].wave});
        }
    }
    for (const WaveSample& sample : g_wave_samples) {
        if (!sample.anomalous) {
            points.push_back({sample.server_time, sample.wave});
        }
    }
    ObservedSeasonPace observed = {};
    calculate_observed_season_pace(points.empty() ? NULL : points.data(), (int)points.size(),
        g_api_settings.season_start, &observed);
    if (!observed.is_valid) {
        ImGui::TextColored(UiColors::Muted, "At least one wave data point inside the current season is needed to measure the observed pace.");
        EndPanel();
        return;
    }
    char value_text[64];
    FormatDisplayNumber((double)observed.waves_per_hour, ActiveUiSettings().decimal_places, value_text, sizeof(value_text));
    ImGui::TextColored(UiColors::Info, "Observed pace: %s waves/hour", value_text);
    if (observed.is_partial) {
        ImGui::SameLine();
        ImGui::TextColored(UiColors::Warning, "(partial)");
        ImGui::SameLine();
        DrawHelpMarker("No data point before the season start.\n\n"
            "The pace is measured from the first data point of the season.");
    }
    char waves_text[64];
    char hours_text[32];
    FormatDisplayNumber((double)observed.waves, 0, waves_text, sizeof(waves_text));
    FormatDisplayNumber((double)observed.elapsed_hours, ActiveUiSettings().decimal_places, hours_text, sizeof(hours_text));
    ImGui::Text("%s waves in %s h", waves_text, hours_text);

    if (!g_pace_stats.isValid) {
        EndPanel();
        return;
    }
    const long double rwph = (long double)g_pace_stats.rwphExact;
    const int dh_level = g_pace_inputs.dhLevel;
    const long double band_skip = (g_pace_inputs.ob ? GAME_ORC_BAND_SKIP : 0.0L)
        + (g_pace_inputs.mbf ? GAME_FMB_BAND_SKIP : 0.0L);
    const long double wph_no_bands = rwph * ((long double)dh_level + 1.0L);
    FormatDisplayNumber((double)wph_no_bands, ActiveUiSettings().decimal_places, value_text, sizeof(value_text));
    ImGui::Text("Model pace without bands (WPH_nb): %s waves/hour", value_text);
    SkipCorrectedLostTime uncorrected = {};
    calculate_skip_corrected_lost_time(observed.elapsed_hours, observed.waves, 0, 0.0L, dh_level, rwph,
        band_skip, &uncorrected);
    if (uncorrected.is_valid) {
        FormatDisplayNumber((double)uncorrected.lost_hours, ActiveUiSettings().decimal_places, value_text, sizeof(value_text));
        ImGui::Text("lost_h: %s h", value_text);
        ImGui::SameLine();
        DrawHelpMarker("Hours without progress since the season start.\n\n"
            "Skips and TAB bands advance waves without using hours,\n"
            "so they hide lost time.\n\n"
            "Use the correction below to account for them.");
    }

    DrawSectionBreak();
    CheckboxFlag("Correct for skips and TAB used this season", &g_economy.observed_use_correction);
    if (g_economy.observed_use_correction) {
        ImGui::SetNextItemWidth(SeasonValueInputWidth());
        InputNonNegativeInt64("Skips done (+30 each)", &g_economy.observed_skips_done, &kInt64Step, &kInt64StepFast);
        DrawDurationInput("TAB hours used", "observed_tab_hours", &g_economy.observed_tab_hours_used);
        SkipCorrectedLostTime corrected = {};
        calculate_skip_corrected_lost_time(observed.elapsed_hours, observed.waves, g_economy.observed_skips_done,
            (long double)g_economy.observed_tab_hours_used, dh_level, rwph, band_skip, &corrected);
        if (corrected.is_valid) {
            FormatDisplayNumber((double)corrected.corrected_waves, 0, waves_text, sizeof(waves_text));
            FormatDisplayNumber((double)corrected.lost_hours, ActiveUiSettings().decimal_places, value_text, sizeof(value_text));
            ImGui::TextColored(UiColors::Warning, "Waves from play: %s | Corrected lost_h: %s h", waves_text, value_text);
        }
    }
    EndPanel();
}

static void DrawPaceAnalysisTab() {
    calculatePaceStats(&g_pace_inputs, &g_pace_stats);
    DrawTabIntro("Calculate waves per hour/season and compare them with your actual pace based on the data entered in Player Data.");

    const float avail_width  = ImGui::GetContentRegionAvail().x;
    const float item_spacing = ImGui::GetStyle().ItemSpacing.x;
    const bool stacked_layout = avail_width < 1050.0f;
    const float left_width   = stacked_layout ? avail_width : avail_width * 0.38f;
    const float right_width  = stacked_layout ? avail_width : avail_width - left_width - item_spacing;

    ImGui::BeginChild("pace_settings_column", ImVec2(left_width, 0.0f),
        ImGuiChildFlags_AutoResizeY);
    {
        BeginPanel("pace_settings_panel");
        DrawSectionHeading(ICON_SLIDERS, "Pace Settings", kGabModelHelpText);
        bool changed = false;

        ImGui::Text("Devil Horn");
        ImGui::SetNextItemWidth(-FLT_MIN);
        changed |= ImGui::Combo("##dh_level", &g_pace_inputs.dhLevel, "0\0" "1\0" "2\0" "3\0" "4\0" "5\0\0");

        ImGui::Spacing();
        ImGui::Text("Game Speed");
        int game_speed_index = g_pace_inputs.gameSpeed >= 2.5 ? 1 : 0;
        const double selected_game_speed = game_speed_index == 0 ? 2.0 : 3.0;
        if (g_pace_inputs.gameSpeed != selected_game_speed) {
            g_pace_inputs.gameSpeed = selected_game_speed;
            changed = true;
        }
        ImGui::SetNextItemWidth(-(ImGui::CalcTextSize(ICON_CIRCLE_QUESTION).x
            + ImGui::GetStyle().ItemSpacing.x));
        if (ImGui::Combo("##game_speed", &game_speed_index, "2.00x\0" "3.00x\0")) {
            g_pace_inputs.gameSpeed = game_speed_index == 0 ? 2.0 : 3.0;
            changed = true;
        }
        DrawHelpMarker("Select the base game speed.\n\n"
            "Chrono and Horn settings also affect the resulting pace.");

        ImGui::Spacing();
        ImGui::Text("Chrono");
        int chrono_index = (int)g_pace_inputs.chrono;
        ImGui::SetNextItemWidth(-FLT_MIN);
        if (ImGui::Combo("##chrono", &chrono_index, "None\0Passive\0Yellow\0Blue\0")) {
            g_pace_inputs.chrono = (PaceChrono)chrono_index;
            changed = true;
        }

        ImGui::Spacing();
        bool golden_horn = g_pace_inputs.goldenHorn != 0;
        bool horn = g_pace_inputs.horn != 0;
        if (ImGui::Checkbox("Golden Horn", &golden_horn)) {
            g_pace_inputs.goldenHorn = golden_horn ? 1 : 0;
            changed = true;
        }
        if (ImGui::Checkbox("Horn", &horn)) {
            g_pace_inputs.horn = horn ? 1 : 0;
            changed = true;
        }

        DrawSectionBreak();
        DrawSubsectionHeading("TAB Heroes");
        bool ob = g_pace_inputs.ob != 0;
        bool mbf = g_pace_inputs.mbf != 0;
        if (ImGui::Checkbox("OB", &ob)) {
            g_pace_inputs.ob = ob ? 1 : 0;
            changed = true;
        }
        if (ImGui::Checkbox("MBF", &mbf)) {
            g_pace_inputs.mbf = mbf ? 1 : 0;
            changed = true;
        }

        if (changed) {
            SavePaceDataFromGui();
        }
        DrawSaveConfirmation("pace_data");
        EndPanel();
    }
    ImGui::EndChild();
    if (!stacked_layout) {
        ImGui::SameLine();
    }
    ImGui::BeginChild("pace_results_column", ImVec2(right_width, 0.0f),
        ImGuiChildFlags_AutoResizeY);
    {
        if (!g_pace_stats.isValid) {
            ImGui::TextColored(UiColors::Danger, "%s", g_pace_stats.validationMessage[0] ? g_pace_stats.validationMessage : "Invalid pace input.");
        } else {
            BeginPanel("pace_results_panel");
            DrawSectionHeading(ICON_GAUGE, "Pace Results");
            char rwph_text[32];
            FormatLevelValue(g_pace_stats.rwph, rwph_text, sizeof(rwph_text));
            ImGui::TextColored(UiColors::Success, "RWPH: %s", rwph_text);
            char wph_text[32];
            char wph_number[24];
            FormatDisplayNumber(g_pace_stats.wph, ActiveUiSettings().decimal_places,
                wph_number, sizeof(wph_number));
            snprintf(wph_text, sizeof(wph_text), "%s WPH", wph_number);
            DrawHeroValue(UiColors::Success, wph_text);
            ImGui::Spacing();
            DrawSubsectionHeading("Pace-Only Projection");
            ImGui::Text("These totals do not account for closed time, Dragon/Hell Mode, or IC farming.");
            char pace_projection_text[64];
            FormatDisplayNumber(g_pace_stats.wavesPerDay, ActiveUiSettings().decimal_places,
                pace_projection_text, sizeof(pace_projection_text));
            ImGui::Text("Waves / Day: %s", pace_projection_text);
            FormatDisplayNumber(g_pace_stats.wavesPerSeason, ActiveUiSettings().decimal_places,
                pace_projection_text, sizeof(pace_projection_text));
            ImGui::Text("Waves / Season (5 days): %s", pace_projection_text);

            DrawSectionBreak();
            DrawSubsectionHeading("Actual Pace & Lost Time");
            ImGui::TextWrapped("Actual Pace uses the Player Data records up to the last one in the selected period; the wave at the start of the period is estimated from the records around it. lost_h is elapsed time without wave progress, including closed game time, Dragon/Hell Mode, and IC farming; it is not the same as closed hours. It is measured against the pace without OB and MBF, which only work during TAB.");

            ImGui::Text("History Period");
            ImGui::SetNextItemWidth(260.0f);
            ImGui::Combo("##history_period", &g_pace_history_period, "All Time\0Last Month\0Last 5 Days\0Last 24 Hours\0\0");

            HistoricalPaceStats historical_stats = CalculateHistoricalPaceStats((HistoricalPacePeriod)g_pace_history_period);
            if (!historical_stats.isValid) {
                ImGui::TextColored(UiColors::Muted, "%s", historical_stats.message);
            } else {
                ImGui::Text("Records used: %d", historical_stats.entryCount);
                ImGui::Spacing();
                const float inner_avail    = ImGui::GetContentRegionAvail().x;
                const float inner_spacing   = ImGui::GetStyle().ItemSpacing.x;
                const bool pace_cards_stacked = inner_avail < 720.0f;
                const float col_width       = pace_cards_stacked ? inner_avail : (inner_avail - inner_spacing) * 0.5f;
                const float pace_col_height = ImGui::GetTextLineHeightWithSpacing() * 4.0f
                    + ImGui::GetStyle().FramePadding.y * 2.0f;

                ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, UiTheme::ScaleDimension(8.0f));
                ImGui::PushStyleVar(ImGuiStyleVar_ChildBorderSize, 1.0f);
                ImGui::PushStyleColor(ImGuiCol_ChildBg, UiColors::TableHighlight);
                ImGui::PushStyleColor(ImGuiCol_Border, UiColors::Border);

                ImGui::BeginChild("actual_pace_col", ImVec2(col_width, pace_col_height), true);
                ImGui::PushFont(GetUiBoldFont());
                ImGui::TextColored(UiColors::Info, "Actual Pace");
                ImGui::PopFont();
                FormatDisplayNumber(historical_stats.wavesPerHour, ActiveUiSettings().decimal_places,
                    pace_projection_text, sizeof(pace_projection_text));
                ImGui::Text("Waves / Hour: %s", pace_projection_text);
                FormatDisplayNumber(historical_stats.wavesPerDay, ActiveUiSettings().decimal_places,
                    pace_projection_text, sizeof(pace_projection_text));
                ImGui::Text("Waves / Day: %s", pace_projection_text);
                FormatDisplayNumber(historical_stats.wavesPerSeason, ActiveUiSettings().decimal_places,
                    pace_projection_text, sizeof(pace_projection_text));
                ImGui::Text("Waves / Season (5 days): %s", pace_projection_text);
                ImGui::EndChild();

                if (!pace_cards_stacked) {
                    ImGui::SameLine();
                }

                ImGui::BeginChild("expected_pace_col", ImVec2(col_width, pace_col_height), true);
                ImGui::PushFont(GetUiBoldFont());
                ImGui::TextColored(UiColors::Success, "Expected Pace");
                ImGui::PopFont();
                FormatDisplayNumber(g_pace_stats.wph, ActiveUiSettings().decimal_places,
                    pace_projection_text, sizeof(pace_projection_text));
                ImGui::Text("Waves / Hour: %s", pace_projection_text);
                FormatDisplayNumber(g_pace_stats.wavesPerDay, ActiveUiSettings().decimal_places,
                    pace_projection_text, sizeof(pace_projection_text));
                ImGui::Text("Waves / Day: %s", pace_projection_text);
                FormatDisplayNumber(g_pace_stats.wavesPerSeason, ActiveUiSettings().decimal_places,
                    pace_projection_text, sizeof(pace_projection_text));
                ImGui::Text("Waves / Season (5 days): %s", pace_projection_text);
                ImGui::EndChild();

                ImGui::PopStyleColor(2);
                ImGui::PopStyleVar(2);

                DrawSectionBreak();

                const float downtime_line_count = historical_stats.usesDateOnlyEntries ? 3.0f : 2.0f;
                const float downtime_panel_height = ImGui::GetTextLineHeightWithSpacing() * downtime_line_count
                    + ImGui::GetStyle().FramePadding.y * 2.0f;
                ImGui::BeginChild("downtime_scroll_panel", ImVec2(0.0f, downtime_panel_height), true);
                FormatDisplayNumber(historical_stats.lostHours, ActiveUiSettings().decimal_places,
                    pace_projection_text, sizeof(pace_projection_text));
                ImGui::TextColored(UiColors::Warning, "Estimated lost time: %s hours", pace_projection_text);
                FormatDisplayNumber(historical_stats.lostPercentage, ActiveUiSettings().decimal_places,
                    pace_projection_text, sizeof(pace_projection_text));
                ImGui::Text("Lost time %% of selected elapsed time: %s %%", pace_projection_text);
                if (historical_stats.usesDateOnlyEntries) {
                    ImGui::TextColored(UiColors::Warning, "Some older records have no time of day and are treated as noon.");
                }
                ImGui::EndChild();
            }
            EndPanel();
        }
    }
    ImGui::EndChild();
}

static void DrawSeasonTab() {
    DrawTabIntro("Follow the current season and estimate the season income, UC and IC progression.");
    DrawObservedSeasonPanel();
    DrawPanelGap();
    DrawSeasonAnalysisSection();
}

static void DrawClickableLinkText(const char* label, const ImVec4& color, const char* url)
{
    ImGui::TextColored(color, "%s", label);
    if (ImGui::IsItemHovered())
    {
        ImGui::SetTooltip("Click to open:\n%s", url);
    }
    if (ImGui::IsItemHovered() && ImGui::IsMouseReleased(ImGuiMouseButton_Left))
    {
#ifdef _WIN32
        ShellExecuteA(nullptr, "open", url, nullptr, nullptr, SW_SHOWNORMAL);
#else
        (void)url;
#endif
    }
}

static void DrawInfoTab() {

    BeginPanel("info_header");

    ImGui::PushFont(GetUiHeaderFont());
    const float title_line_height = ImGui::GetTextLineHeight();
    ImGui::PopFont();
    const float title_block_height = title_line_height + ImGui::GetStyle().ItemSpacing.y
        + ImGui::GetTextLineHeight();
    const float icon_font_size = title_block_height * 1.12f;
    ImFont* icon_font = GetUiHeroFont();
    const ImVec2 icon_size = icon_font->CalcTextSizeA(icon_font_size, FLT_MAX, 0.0f, ICON_CHESS_ROOK);
    const ImVec2 icon_origin = ImGui::GetCursorScreenPos();
    ImGui::GetWindowDrawList()->AddText(icon_font, icon_font_size,
        ImVec2(icon_origin.x, icon_origin.y + (title_block_height - icon_size.y) * 0.5f),
        ImGui::GetColorU32(UiColors::AccentText), ICON_CHESS_ROOK);
    ImGui::Dummy(ImVec2(icon_size.x, title_block_height));
    ImGui::SameLine(0.0f, UiTheme::ScaleDimension(16.0f));
    ImGui::BeginGroup();
    ImGui::PushFont(GetUiHeaderFont());
    ImGui::TextColored(UiColors::Heading, "Grow Castle Progress Tracker");
    ImGui::PopFont();
    ImGui::TextColored(UiColors::Muted, "Version");
    ImGui::SameLine();
    ImGui::PushFont(GetUiBoldFont());
    ImGui::TextColored(UiColors::AccentText, "v" APP_VERSION_STRING);
    ImGui::PopFont();
    ImGui::EndGroup();

    ImGui::Spacing();

    ImGui::TextUnformatted("Built and Maintained by ");
    ImGui::SameLine(0.0f, 0.0f);
    DrawClickableLinkText("@miglioDev", UiColors::InfoAuthor, "https://youtube.com/@migliodev");

    ImGui::Text("Thanks to ");
    ImGui::SameLine(0.0f, 0.0f);
    DrawClickableLinkText("@Laku", UiColors::Info, "https://www.youtube.com/@lakujk");
    ImGui::SameLine(0.0f, 0.0f);
    ImGui::TextUnformatted(" for supporting and sharing the project.");

    ImGui::Spacing();

    ImGui::TextColored(UiColors::Muted, ICON_LINK);
    ImGui::SameLine();
    ImGui::TextLinkOpenURL(
        "GitHub Repository",
        "https://github.com/miglioDev/grow-castle-progress-tracker"
    );

    EndPanel();
    DrawPanelGap();

    BeginPanel("info_about_panel");
    DrawSectionHeading(ICON_BOOK, "About the Project");

    ImGui::TextWrapped(
        "For further information about the project, how it works, "
        "and the formulas used, please read the DOCUMENTATION.md "
        "file on GitHub."
    );

    ImGui::Spacing();

    ImGui::TextWrapped(
        "Have feedback, suggestions, or found a bug? Open an issue "
        "on GitHub, or reach out: you can find me on the official Grow Castle Discord "
        "server under @miglioDev. I'll get back to you when I have "
        "the chance."
    );

    ImGui::Spacing();

    ImGui::TextColored(UiColors::Muted, ICON_BUG);
    ImGui::SameLine();
    ImGui::TextLinkOpenURL(
        "Report an issue on GitHub",
        "https://github.com/miglioDev/grow-castle-progress-tracker/issues"
    );

    ImGui::Dummy(ImVec2(0.0f, UiTheme::ScaleDimension(6.0f)));
    ImGui::PushStyleColor(ImGuiCol_Separator, UiColors::Divider);
    ImGui::Separator();
    ImGui::PopStyleColor();
    ImGui::Dummy(ImVec2(0.0f, UiTheme::ScaleDimension(6.0f)));
    ImGui::PushFont(GetUiHeaderFont());
    ImGui::TextColored(UiColors::AccentText, ICON_SCALE_BALANCED);
    ImGui::PopFont();
    ImGui::SameLine(0.0f, UiTheme::ScaleDimension(14.0f));
    ImGui::BeginGroup();
    ImGui::PushFont(GetUiBoldFont());
    ImGui::TextColored(UiColors::Heading, "MIT License");
    ImGui::PopFont();
    ImGui::TextColored(UiColors::Muted,
        "Free to use, copy, modify and share. Provided \"as is\", without warranty.");
    ImGui::TextLinkOpenURL("Read the full license",
        "https://github.com/miglioDev/grow-castle-progress-tracker/blob/main/LICENSE");
    ImGui::EndGroup();
    EndPanel();

    DrawPanelGap();

    BeginPanel("info_support_panel");
    DrawSectionHeading(ICON_STAR, "Support the Project");

    ImGui::TextWrapped(
        "Enjoying the tool? A star on GitHub takes one click and "
        "costs nothing, but it helps other players discover the "
        "project and keeps me motivated to keep building it. "
        "Sharing it with other players goes a long way too."
    );

    ImGui::Spacing();

    ImGui::TextColored(UiColors::Warning, ICON_STAR);
    ImGui::SameLine();
    ImGui::TextLinkOpenURL(
        "Star on GitHub",
        "https://github.com/miglioDev/grow-castle-progress-tracker"
    );
    EndPanel();

    DrawPanelGap();

    BeginPanel("info_data_panel");
    DrawSectionHeading(ICON_DATABASE, "Data & Backup");

    ImGui::TextWrapped(
        "Data is stored locally in the data folder next to the app. Copy "
        "player_data.csv and settings.json to back up or transfer your progress. "
        "Version 5 settings CSV files placed in that folder are imported once, "
        "when settings.json is absent."
    );
    ImGui::Spacing();
    ImGui::TextColored(UiColors::Warning, ICON_TRIANGLE_EXCLAMATION);
    ImGui::SameLine();
    ImGui::TextWrapped(
        "Do not edit these files by hand: make every change through the app, "
        "which checks the values before saving them.");
    ImGui::Spacing();
    ImGui::TextDisabled("Data folder:");
    ImGui::SameLine();
    ImGui::TextWrapped("%s", app_data_dir());

    DrawSectionBreak();
    DrawSubsectionHeading("Stored Files");
    ImGui::Spacing();

    struct FileEntry {
        const char* path;
        const char* description;
    };

    static constexpr FileEntry kStoredFiles[] = {
        { "data/player_data.csv",    "All the standard player data" },
        { "data/settings.json",      "Custom heroes, pace, season and economy inputs, GPW samples, wave update, and display preferences" },
    };

    if (ImGui::BeginTable("stored_files_table", 2,
        ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingStretchProp)) {
        ImGui::TableSetupColumn("File", ImGuiTableColumnFlags_WidthStretch, 0.9f);
        ImGui::TableSetupColumn("Description", ImGuiTableColumnFlags_WidthStretch, 1.4f);
        ImGui::PushFont(GetUiBoldFont());
        DrawTableHeadersRow();
        ImGui::PopFont();

        for (const auto& entry : kStoredFiles) {
            ImGui::TableNextRow();
            HighlightHoveredTableRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::TextDisabled(entry.path);
            ImGui::TableSetColumnIndex(1);
            ImGui::TextWrapped(entry.description);
        }

        ImGui::EndTable();
    }

    DrawSectionBreak();
    DrawSubsectionHeading("Backup & Restore");
    ImGui::Spacing();

    ImGui::BulletText("Backup: copy player_data.csv and settings.json to a safe location.");
    ImGui::BulletText(
        "Restore: copy both files back into the data folder with the "
        "same names, then restart the app."
    );
    ImGui::BulletText(
        "If a file is missing, that category has no saved data yet."
    );
    EndPanel();
}

static void NormalizeAppSettings(AppSettings& settings)
{
    if (settings.decimal_separator == 0 && settings.thousands_separator == 2) {
        settings.thousands_separator = 1;
    } else if (settings.decimal_separator == 1 && settings.thousands_separator == 1) {
        settings.thousands_separator = 2;
    }
}

static void CommitSettingsDraft()
{
    if (!save_app_settings(&g_settings_draft)) {
        g_settings_draft = g_app_settings;
        snprintf(g_status_message, sizeof(g_status_message),
            "Could not save display settings to data/settings.json.");
        ApplyUiSettings();
        return;
    }

    g_app_settings = g_settings_draft;
    snprintf(g_status_message, sizeof(g_status_message), "Settings saved.");
    ApplyUiSettings();
}

static UiTheme::AppearanceState AppearanceStateFromSettings(const AppSettings& settings)
{
    return {
        settings.theme,
        settings.palette,
        settings.font_size,
        settings.high_contrast != 0
    };
}

static void applyAppearance(const UiTheme::AppearanceState& requested)
{
    UiTheme::AppearanceState state = requested;
    state.mode = state.mode == 1 ? 1 : 0;
    if (!UiTheme::PaletteSupportsTheme(state.palette_id, state.mode == 1)) {
        state.palette_id = UiTheme::DefaultPalette();
    }
    state.text_size = std::max(0, std::min(state.text_size, 2));

    AppSettings updated = g_app_settings;
    updated.theme = state.mode;
    updated.palette = state.palette_id;
    updated.font_size = state.text_size;
    updated.high_contrast = state.high_contrast ? 1 : 0;
    updated.appearance_format = 1;
    if (!save_app_settings(&updated)) {
        snprintf(g_status_message, sizeof(g_status_message),
            "Could not save display settings to data/settings.json.");
        return;
    }

    g_appearance_state = state;
    g_app_settings = updated;
    g_settings_draft = updated;
    ApplyUiSettings();
}

static ImU32 PaletteColor(const char* value)
{
    return ImGui::GetColorU32(UiTheme::ColorFromHex(value));
}

static void DrawPaletteSwatch(ImDrawList* draw_list, const ImVec2& center,
    float radius, const UiPaletteVariant& palette)
{
    const ImU32 colors[] = {
        PaletteColor(palette.background.app),
        PaletteColor(palette.accent),
        PaletteColor(palette.text.primary)
    };
    const float step = 6.28318530718f / 12.0f;
    for (int segment = 0; segment < 12; ++segment) {
        const float first_angle = -1.57079632679f + segment * step;
        const float second_angle = first_angle + step;
        const ImVec2 first(
            center.x + std::cos(first_angle) * radius,
            center.y + std::sin(first_angle) * radius);
        const ImVec2 second(
            center.x + std::cos(second_angle) * radius,
            center.y + std::sin(second_angle) * radius);
        draw_list->AddTriangleFilled(center, first, second, colors[segment / 4]);
    }
    draw_list->AddCircle(center, radius, PaletteColor(palette.border), 0, 1.0f);
}

static bool DrawModeButton(const char* label, bool light, bool selected)
{
    const float scale = UiTheme::ScaleDimension(1.0f);
    char button_label[64];
    snprintf(button_label, sizeof(button_label), "%s  %s",
        light ? ICON_SUN : ICON_MOON, label);
    return DrawSegmentButton(button_label, selected,
        ImVec2(118.0f * scale, ImGui::GetFrameHeight()));
}

static void DrawFormLabel(const char* text, float label_width)
{
    ImGui::AlignTextToFramePadding();
    const float start_x = ImGui::GetCursorPosX();
    ImGui::TextColored(UiColors::Subheading, "%s", text);
    ImGui::SameLine(start_x + label_width);
}

static void DrawPaletteCombo()
{
    const bool light = g_appearance_state.mode == 1;
    const float scale = UiTheme::ScaleDimension(1.0f);
    const int selected = UiTheme::PaletteSupportsTheme(
        g_appearance_state.palette_id, light)
        ? g_appearance_state.palette_id : UiTheme::DefaultPalette();
    const char* selected_name = UiTheme::PaletteName(selected, light);
    std::string preview = "      ";
    preview += selected_name;

    ImGui::SetNextItemWidth(260.0f * scale);
    if (ImGui::BeginCombo("##appearance_palette", preview.c_str(),
        ImGuiComboFlags_HeightLargest)) {
        for (int index = 0; index < UiTheme::PaletteCount(); ++index) {
            if (!UiTheme::PaletteSupportsTheme(index, light)) {
                continue;
            }

            const UiPaletteVariant& variant = UiTheme::VariantAt(index, light);
            const char* name = UiTheme::PaletteName(index, light);
            const bool is_selected = index == g_appearance_state.palette_id;
            std::string option_label = "      ";
            option_label += name;
            ImGui::PushID(index);
            ImGui::PushStyleVar(ImGuiStyleVar_FramePadding,
                ImVec2(8.0f * scale, 5.0f * scale));
            const bool activated = ImGui::Selectable(option_label.c_str(),
                is_selected, 0, ImVec2(0.0f, 32.0f * scale));
            const ImVec2 minimum = ImGui::GetItemRectMin();
            const ImVec2 maximum = ImGui::GetItemRectMax();
            const ImVec2 center(minimum.x + 18.0f * scale,
                (minimum.y + maximum.y) * 0.5f);
            ImDrawList* draw_list = ImGui::GetWindowDrawList();
            DrawPaletteSwatch(draw_list, center, 9.0f * scale, variant);
            if (is_selected) {
                const ImVec2 check_center(maximum.x - 15.0f * scale,
                    (minimum.y + maximum.y) * 0.5f);
                const ImU32 check_color = ImGui::GetColorU32(UiColors::Accent);
                draw_list->AddLine(
                    ImVec2(check_center.x - 4.0f * scale, check_center.y),
                    ImVec2(check_center.x - 1.0f * scale,
                        check_center.y + 3.0f * scale),
                    check_color, 2.0f * scale);
                draw_list->AddLine(
                    ImVec2(check_center.x - 1.0f * scale,
                        check_center.y + 3.0f * scale),
                    ImVec2(check_center.x + 5.0f * scale,
                        check_center.y - 4.0f * scale),
                    check_color, 2.0f * scale);
                ImGui::SetItemDefaultFocus();
            }
            ImGui::PopStyleVar();
            ImGui::PopID();

            if (activated) {
                UiTheme::AppearanceState next = g_appearance_state;
                next.palette_id = index;
                applyAppearance(next);
                ImGui::CloseCurrentPopup();
                break;
            }
        }
        ImGui::EndCombo();
    }

    const ImVec2 minimum = ImGui::GetItemRectMin();
    const ImVec2 maximum = ImGui::GetItemRectMax();
    const ImVec2 center(minimum.x + 18.0f * scale,
        (minimum.y + maximum.y) * 0.5f);
    DrawPaletteSwatch(ImGui::GetWindowDrawList(), center,
        9.0f * scale, UiTheme::VariantAt(
            g_appearance_state.palette_id, light));
}

static float SettingsLabelWidth()
{
    const char* labels[] = {"Mode", "Palette", "Text size", "Decimal separator",
        "Thousands separator", "Decimal places"};
    float width = 0.0f;
    for (const char* label : labels) {
        width = std::max(width, ImGui::CalcTextSize(label).x);
    }
    return width + UiTheme::ScaleDimension(28.0f);
}

static void DrawAppearanceControls()
{
    BeginPanel("appearance_settings_panel");
    DrawSectionHeading(ICON_PALETTE, "Appearance");
    const float label_width = SettingsLabelWidth();
    const float scale = UiTheme::ScaleDimension(1.0f);

    DrawFormLabel("Mode", label_width);
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(4.0f * scale, ImGui::GetStyle().ItemSpacing.y));
    if (DrawModeButton("Light##appearance_light", true,
        g_appearance_state.mode == 1)) {
        UiTheme::AppearanceState next = g_appearance_state;
        next.mode = 1;
        if (!UiTheme::PaletteSupportsTheme(next.palette_id, true)) {
            next.palette_id = UiTheme::DefaultPalette();
        }
        applyAppearance(next);
    }
    ImGui::SameLine();
    if (DrawModeButton("Dark##appearance_dark", false,
        g_appearance_state.mode == 0)) {
        UiTheme::AppearanceState next = g_appearance_state;
        next.mode = 0;
        if (!UiTheme::PaletteSupportsTheme(next.palette_id, false)) {
            next.palette_id = UiTheme::DefaultPalette();
        }
        applyAppearance(next);
    }
    ImGui::PopStyleVar();

    DrawFormLabel("Palette", label_width);
    DrawPaletteCombo();

    DrawFormLabel("Text size", label_width);
    int text_size = g_appearance_state.text_size;
    ImGui::SetNextItemWidth(260.0f * scale);
    if (ImGui::Combo("##appearance_text_size", &text_size,
        "Small\0Medium\0Large\0", 3)) {
        UiTheme::AppearanceState next = g_appearance_state;
        next.text_size = text_size;
        applyAppearance(next);
    }

    ImGui::Dummy(ImVec2(0.0f, 2.0f * scale));
    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + label_width);
    bool high_contrast = g_appearance_state.high_contrast;
    if (ImGui::Checkbox("High contrast readability", &high_contrast)) {
        UiTheme::AppearanceState next = g_appearance_state;
        next.high_contrast = high_contrast;
        applyAppearance(next);
    }

    DrawSectionBreak();
    if (ImGui::Button(ICON_ROTATE_LEFT "  Reset to default")) {
        applyAppearance({0, kDefaultPaletteIndex, 1, false});
    }
    EndPanel();
}

static void DrawSettingsTab()
{
    if (!g_settings_ready) {
        ImGui::TextColored(UiColors::Warning, "Settings are unavailable; default display preferences are active.");
        return;
    }

    DrawAppearanceControls();

    DrawPanelGap();
    BeginPanel("number_settings_panel");
    DrawSectionHeading(ICON_HASHTAG, "Number Formatting");
    const float label_width = SettingsLabelWidth();
    const float combo_width = UiTheme::ScaleDimension(260.0f);
    DrawFormLabel("Decimal separator", label_width);
    ImGui::SetNextItemWidth(combo_width);
    bool number_settings_changed = ImGui::Combo("##decimal_separator",
        &g_settings_draft.decimal_separator, "Dot (.)\0Comma (,)\0");
    DrawFormLabel("Thousands separator", label_width);
    ImGui::SetNextItemWidth(combo_width);
    number_settings_changed |= ImGui::Combo("##thousands_separator",
        &g_settings_draft.thousands_separator, "None\0Comma (,)\0Period (.)\0Space\0");
    NormalizeAppSettings(g_settings_draft);
    DrawFormLabel("Decimal places", label_width);
    ImGui::SetNextItemWidth(combo_width);
    number_settings_changed |= ImGui::Combo("##decimal_places",
        &g_settings_draft.decimal_places, "0\0" "1\0" "2\0" "3\0" "4\0" "5\0" "6\0");
    if (number_settings_changed) {
        CommitSettingsDraft();
    }
    DrawSectionBreak();
    ImGui::TextDisabled(ICON_CIRCLE_CHECK "  Changes are saved immediately.");
    EndPanel();
}

void ShowApplication() {
    if (!g_data_loaded) {
        RefreshPlayerData();
        RefreshProgressHistory();
        char settings_error[256] = {};
        reset_app_settings(&g_app_settings);
        if (initialize_settings_store(settings_error, sizeof(settings_error))) {
            if (load_app_settings(&g_app_settings)) {
                const int system_mode = g_app_settings.theme == 2
                    && UiTheme::SystemPrefersLightTheme() ? 1 : 0;
                const int appearance_migrated =
                    normalize_appearance_settings(&g_app_settings, system_mode);
                g_appearance_state = AppearanceStateFromSettings(g_app_settings);
                g_settings_ready = true;
                if (appearance_migrated < 0) {
                    snprintf(g_status_message, sizeof(g_status_message),
                        "Display preferences could not be normalized.");
                } else if (appearance_migrated > 0
                    && !save_app_settings(&g_app_settings)) {
                    snprintf(g_status_message, sizeof(g_status_message),
                        "Could not migrate display settings in data/settings.json.");
                }
            } else {
                snprintf(g_status_message, sizeof(g_status_message), "Display preferences could not be loaded; defaults are active.");
            }
            g_settings_draft = g_app_settings;
            RefreshCustomHeroes();
            RefreshPaceData();
            RefreshSeasonData();
            RefreshEconomyInputs();
            RefreshGpwSamples();
            RefreshWaveApiState();
            ApplyCurrentWave();
            // one background request at launch, no polling.
            if (g_api_settings.nickname[0] != '\0' && g_api_settings.fetch_on_launch) {
                StartWaveFetch();
            }
        } else {
            g_settings_ready = false;
            g_settings_draft = g_app_settings;
            g_custom_hero_count = 0;
            SnapshotCustomHeroesSavedState();
            resetPaceInputs(&g_pace_inputs);
            reset_season_inputs(&g_season_inputs);
            g_season_inputs_saved = g_season_inputs;
            reset_economy_inputs(&g_economy);
            g_economy_saved = g_economy;
            g_gpw_saved_samples.clear();
            g_gpw_storage_error = true;
            RecalculateGpwAnalysis();
            snprintf(g_status_message, sizeof(g_status_message), "Settings could not be loaded: %.200s", settings_error);
        }
        ComputeRatios();
    }
    ApplyUiSettings();
    PollWaveFetch();
    calculatePaceStats(&g_pace_inputs, &g_pace_stats);
    RecalculateSeasonAnalysis();

    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->WorkPos, ImGuiCond_Always);
    ImGui::SetNextWindowSize(viewport->WorkSize, ImGuiCond_Always);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
    ImGui::Begin("Grow Castle Progress Tracker", nullptr,
        ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove
            | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings
            | ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoScrollbar
            | ImGuiWindowFlags_NoScrollWithMouse);
    ImGui::PopStyleVar(3);

    const float page_padding_x = UiTheme::ScaleDimension(24.0f);
    ImDrawList* window_draw_list = ImGui::GetWindowDrawList();
    const ImVec2 window_pos = ImGui::GetWindowPos();
    const float window_width = ImGui::GetWindowWidth();

    ImGui::PushFont(GetUiHeaderFont());
    const float title_height = ImGui::GetTextLineHeight();
    ImGui::PopFont();
    const float app_bar_padding_y = UiTheme::ScaleDimension(12.0f);
    const float app_bar_height = title_height + app_bar_padding_y * 2.0f;
    window_draw_list->AddRectFilled(window_pos,
        ImVec2(window_pos.x + window_width, window_pos.y + app_bar_height),
        ImGui::GetColorU32(UiColors::AppBarBg));
    window_draw_list->AddLine(
        ImVec2(window_pos.x, window_pos.y + app_bar_height - 0.5f),
        ImVec2(window_pos.x + window_width, window_pos.y + app_bar_height - 0.5f),
        ImGui::GetColorU32(UiColors::Border));

    ImGui::SetCursorPos(ImVec2(page_padding_x, app_bar_padding_y));
    ImGui::PushFont(GetUiHeaderFont());
    ImGui::TextColored(UiColors::AccentText, ICON_CHESS_ROOK);
    ImGui::SameLine(0.0f, UiTheme::ScaleDimension(12.0f));
    ImGui::TextColored(UiColors::Heading, "Grow Castle Progress Tracker");
    ImGui::PopFont();

    ImGui::PushFont(GetUiHeaderFont());
    const float title_ascent = ImGui::GetFontBaked()->Ascent;
    ImGui::PopFont();
    const float body_ascent = ImGui::GetFontBaked()->Ascent;
    ImGui::SameLine(0.0f, UiTheme::ScaleDimension(12.0f));
    const float branding_y = app_bar_padding_y + title_ascent - body_ascent;
    ImGui::SetCursorPosY(branding_y);
    ImGui::TextColored(UiColors::Muted, "by");
    ImGui::SameLine(0.0f, UiTheme::ScaleDimension(6.0f));
    ImGui::SetCursorPosY(branding_y);
    ImGui::PushFont(GetUiBoldFont());
    ImGui::TextColored(UiColors::Heading, "miglioDev");
    ImGui::PopFont();

    const float footer_height = ImGui::GetTextLineHeight() + UiTheme::ScaleDimension(14.0f);
    const float content_top = app_bar_height + UiTheme::ScaleDimension(10.0f);
    ImGui::SetCursorPos(ImVec2(page_padding_x, content_top));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
    ImGui::BeginChild("MainContent",
        ImVec2(window_width - page_padding_x * 2.0f,
            ImGui::GetWindowHeight() - content_top - footer_height - UiTheme::ScaleDimension(10.0f)),
        ImGuiChildFlags_None, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
    ImGui::PopStyleVar();
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing,
        ImVec2(ImGui::GetStyle().ItemSpacing.x, 0.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, TabFramePadding());
    ImGui::PushFont(GetUiBoldFont());
    const bool main_tabs_open = ImGui::BeginTabBar("MainTabs");
    ImGui::PopFont();
    ImGui::PopStyleVar(2);
    if (main_tabs_open) {
        if (BeginBoldTabItem(ICON_USER, "Player Data", "tab_player_data")) {
            DrawPlayerDataTab();
            EndBoldTabItem();
        }
        if (BeginBoldTabItem(ICON_SCALE, "Ratios", "tab_ratios")) {
            DrawRatioSuggestionTab();
            EndBoldTabItem();
        }
        if (BeginBoldTabItem(ICON_COINS, "Investments", "tab_gold_gab")) {
            DrawGoldAndGABTab();
            EndBoldTabItem();
        }
        if (BeginBoldTabItem(ICON_GAUGE, "Pace", "tab_pace")) {
            DrawPaceAnalysisTab();
            EndBoldTabItem();
        }
        if (BeginBoldTabItem(ICON_CALENDAR_CHECK, "Season", "tab_season")) {
            DrawSeasonTab();
            EndBoldTabItem();
        }
        if (BeginBoldTabItem(ICON_CHART_LINE, "IC & Progress", "tab_ic_history")) {
            DrawColonyStatsTab();
            DrawPanelGap();
            DrawProgressHistoryTab();
            EndBoldTabItem();
        }
        if (BeginBoldTabItem(ICON_ANGLES_UP, "Upgrades", "tab_upgrades")) {
            DrawUpgradingCostTab();
            EndBoldTabItem();
        }
        if (BeginBoldTabItem(ICON_GEAR, "Settings", "tab_settings")) {
            DrawSettingsTab();
            EndBoldTabItem();
        }
        if (BeginBoldTabItem(ICON_CIRCLE_INFO, "Info", "tab_info")) {
            DrawInfoTab();
            EndBoldTabItem();
        }
        ImGui::EndTabBar();
    }
    if (!ImGui::IsAnyItemActive()) {
        SavePendingInputs();
    }

    ImGui::EndChild();

    const ImVec2 footer_min(window_pos.x,
        window_pos.y + ImGui::GetWindowHeight() - footer_height);
    window_draw_list->AddRectFilled(footer_min,
        ImVec2(window_pos.x + window_width, footer_min.y + footer_height),
        ImGui::GetColorU32(UiColors::AppBarBg));
    window_draw_list->AddLine(footer_min,
        ImVec2(window_pos.x + window_width, footer_min.y),
        ImGui::GetColorU32(UiColors::Border));
    const float footer_text_y = ImGui::GetWindowHeight() - footer_height
        + (footer_height - ImGui::GetTextLineHeight()) * 0.5f;
    ImGui::SetCursorPos(ImVec2(page_padding_x, footer_text_y));
    ImGui::TextColored(UiColors::Muted, "v" APP_VERSION_STRING);
    const float footer_branding_width = ImGui::CalcTextSize("miglioDev").x;
    ImGui::SetCursorPos(ImVec2(window_width - page_padding_x - footer_branding_width, footer_text_y));
    ImGui::TextColored(UiColors::Muted, "miglioDev");
    ImGui::End();
}
