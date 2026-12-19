#include <stdio.h>
#include "imgui.h"
#include "backends/imgui_impl_glfw.h"
#include "backends/imgui_impl_opengl3.h"
#include <GLFW/glfw3.h>
#include "gui.h"
#include "ui_theme.h"
#include "ui_icon_font_data.h"

static void glfw_error_callback(int error, const char* description)
{
    fprintf(stderr, "GLFW Error %d: %s\n", error, description);
}

static ImFont* g_ui_bold_font = NULL;
static ImFont* g_ui_header_font = NULL;
static ImFont* g_ui_hero_font = NULL;

ImFont* GetUiBoldFont()
{
    return g_ui_bold_font;
}

ImFont* GetUiHeaderFont()
{
    return g_ui_header_font;
}

ImFont* GetUiHeroFont()
{
    return g_ui_hero_font;
}

static void merge_icon_font(ImGuiIO& io, float size)
{
    ImFontConfig config;
    config.MergeMode = true;
    config.FontDataOwnedByAtlas = false;
    config.PixelSnapH = true;
    config.GlyphMinAdvanceX = size * 1.1f;
    config.GlyphOffset = ImVec2(0.0f, size * 0.02f);
    io.Fonts->AddFontFromMemoryTTF(
        const_cast<unsigned char*>(kUiIconFontData),
        static_cast<int>(kUiIconFontDataSize),
        size * 0.86f,
        &config);
}

static ImFont* add_text_font(ImGuiIO& io, const char* path, float size)
{
    static const ImWchar digit_ranges[] = {'0', '9', 0};
    ImFontConfig text_config;
    text_config.GlyphExcludeRanges = digit_ranges;
    ImFont* font = io.Fonts->AddFontFromFileTTF(path, size, &text_config);
    if (font == NULL) {
        return NULL;
    }
    ImFontConfig digit_config;
    digit_config.MergeMode = true;
    digit_config.GlyphRanges = digit_ranges;
    io.Fonts->AddFontFromFileTTF(path, size * kUiNumberScale, &digit_config);
    return font;
}

static void configure_ui_scale(ImGuiIO& io)
{
    constexpr float ui_scale = kUiBaseScale;
    constexpr float font_size = kUiBodyFontSize;
    constexpr float header_font_size = kUiHeadingFontSize;
    constexpr float hero_font_size = kUiHeroFontSize;
    const char* regular_font_paths[] = {
#ifdef _WIN32
        "C:/Windows/Fonts/segoeui.ttf",
#elif defined(__APPLE__)
        "/System/Library/Fonts/SFNS.ttf",
#else
        "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
#endif
        NULL
    };
    const char* bold_font_paths[] = {
#ifdef _WIN32
        "C:/Windows/Fonts/segoeuib.ttf",
#elif defined(__APPLE__)
        "/System/Library/Fonts/SFNS-Bold.ttf",
#else
        "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf",
#endif
        NULL
    };

    ImFont* regular_font = NULL;
    for (int i = 0; regular_font_paths[i] != NULL && regular_font == NULL; ++i) {
        regular_font = add_text_font(io, regular_font_paths[i], font_size);
    }

    if (regular_font == NULL) {
        ImFontConfig fallback_config;
        fallback_config.SizePixels = font_size;
        regular_font = io.Fonts->AddFontDefault(&fallback_config);
    }
    merge_icon_font(io, font_size);

    for (int i = 0; bold_font_paths[i] != NULL && g_ui_bold_font == NULL; ++i) {
        g_ui_bold_font = add_text_font(io, bold_font_paths[i], font_size);
    }
    if (g_ui_bold_font != NULL) {
        merge_icon_font(io, font_size);
    }

    if (g_ui_bold_font == NULL) {
        g_ui_bold_font = regular_font;
    }

    for (int i = 0; bold_font_paths[i] != NULL && g_ui_header_font == NULL; ++i) {
        g_ui_header_font = io.Fonts->AddFontFromFileTTF(bold_font_paths[i], header_font_size);
    }
    if (g_ui_header_font == NULL) {
        for (int i = 0; regular_font_paths[i] != NULL && g_ui_header_font == NULL; ++i) {
            g_ui_header_font = io.Fonts->AddFontFromFileTTF(regular_font_paths[i], header_font_size);
        }
    }
    if (g_ui_header_font == NULL) {
        g_ui_header_font = g_ui_bold_font;
    } else {
        merge_icon_font(io, header_font_size);
    }

    for (int i = 0; bold_font_paths[i] != NULL && g_ui_hero_font == NULL; ++i) {
        g_ui_hero_font = io.Fonts->AddFontFromFileTTF(bold_font_paths[i], hero_font_size);
    }
    if (g_ui_hero_font == NULL) {
        for (int i = 0; regular_font_paths[i] != NULL && g_ui_hero_font == NULL; ++i) {
            g_ui_hero_font = io.Fonts->AddFontFromFileTTF(regular_font_paths[i], hero_font_size);
        }
    }
    if (g_ui_hero_font == NULL) {
        g_ui_hero_font = g_ui_header_font;
    } else {
        merge_icon_font(io, hero_font_size);
    }

    io.FontDefault = regular_font;
    ImGuiStyle& style = ImGui::GetStyle();
    style.ScaleAllSizes(ui_scale);
    style.ItemSpacing.y += 2.0f;
    style.FramePadding.y += 1.0f;
}

int main(int, char**)
{
    glfwSetErrorCallback(glfw_error_callback);
    if (!glfwInit())
        return 1;

    const char* glsl_version = "#version 130";
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 0);
    GLFWwindow* window = glfwCreateWindow(1280, 720, "Grow Castle Progress Tracker", NULL, NULL);
    if (window == NULL) {
        glfwTerminate();
        return 1;
    }
    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    configure_ui_scale(io);
    ImGui::StyleColorsDark();
    UiTheme::ConfigureBaseStyle();

    ImGui_ImplGlfw_InitForOpenGL(window, true);
    ImGui_ImplOpenGL3_Init(glsl_version);

    while (!glfwWindowShouldClose(window))
    {
        glfwPollEvents();
        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();

        ShowApplication();

        ImGui::Render();
        int display_w, display_h;
        glfwGetFramebufferSize(window, &display_w, &display_h);
        glViewport(0, 0, display_w, display_h);
        const ImVec4 background = ImGui::GetStyle().Colors[ImGuiCol_WindowBg];
        glClearColor(background.x, background.y, background.z, background.w);
        glClear(GL_COLOR_BUFFER_BIT);
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

        glfwSwapBuffers(window);
    }
    SavePendingInputs();

    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
    glfwDestroyWindow(window);
    glfwTerminate();

    return 0;
}
