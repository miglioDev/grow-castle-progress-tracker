cmake_minimum_required(VERSION 3.16)
project(GrowCastleProgressTracker LANGUAGES C CXX)

# optimized build unless another type is requested.
get_property(IS_MULTI_CONFIG GLOBAL PROPERTY GENERATOR_IS_MULTI_CONFIG)
if (NOT IS_MULTI_CONFIG AND NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

set(CMAKE_C_STANDARD 11)

if (MINGW)
    add_link_options(-static-libgcc -static-libstdc++ -static)
    # the windows runtime printf does not support long double.
    add_compile_definitions(__USE_MINGW_ANSI_STDIO=1)
endif()
set(CMAKE_CXX_STANDARD 17)

include(FetchContent)

set(GLFW_BUILD_DOCS OFF CACHE BOOL "Disable GLFW documentation generation" FORCE)
set(GLFW_BUILD_TESTS OFF CACHE BOOL "Disable GLFW test targets" FORCE)
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "Disable GLFW example targets" FORCE)

# Fetch dependencies: GLFW and ImGui only
FetchContent_Declare(
    glfw
    GIT_REPOSITORY https://github.com/glfw/glfw.git
    GIT_TAG 3.3.8
)
FetchContent_Declare(
    imgui
    GIT_REPOSITORY https://github.com/ocornut/imgui.git
    GIT_TAG v1.92.8
)
FetchContent_MakeAvailable(glfw imgui)

if (TARGET glfw AND CMAKE_C_COMPILER_ID STREQUAL "GNU")
    target_compile_options(glfw PRIVATE -w)
endif()

set(SRC_DIR ${CMAKE_CURRENT_SOURCE_DIR}/src)
set(INC_DIR ${CMAKE_CURRENT_SOURCE_DIR}/include)

set(CORE_SOURCES
    ${SRC_DIR}/file_operations.c
    ${SRC_DIR}/player_stats.c
    ${SRC_DIR}/upgrading.c
    ${SRC_DIR}/investment.c
    ${SRC_DIR}/pace_analysis.c
    ${SRC_DIR}/season_analysis.c
    ${SRC_DIR}/gpw.c
    ${SRC_DIR}/settings_store.cpp
    ${SRC_DIR}/wave_api.cpp
    ${SRC_DIR}/number_format.cpp
    ${SRC_DIR}/app_paths.c
    ${SRC_DIR}/chart_scale.c
)

set(GUI_SOURCES
    ${SRC_DIR}/main.cpp
    ${SRC_DIR}/gui.cpp
    ${SRC_DIR}/ui_theme.cpp
    ${SRC_DIR}/wave_api_client.cpp
)

add_library(imgui STATIC
    ${imgui_SOURCE_DIR}/imgui.cpp
    ${imgui_SOURCE_DIR}/imgui_draw.cpp
    ${imgui_SOURCE_DIR}/imgui_tables.cpp
    ${imgui_SOURCE_DIR}/imgui_widgets.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_glfw.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_opengl3.cpp
)

target_include_directories(imgui
    PUBLIC
        ${imgui_SOURCE_DIR}
        ${imgui_SOURCE_DIR}/backends
        ${glfw_SOURCE_DIR}/include
)

target_link_libraries(imgui PRIVATE glfw)

add_executable(${PROJECT_NAME}
    ${CORE_SOURCES}
    ${GUI_SOURCES}
)

target_include_directories(${PROJECT_NAME}
    PRIVATE
        ${INC_DIR}
        ${glfw_SOURCE_DIR}/include
        ${imgui_SOURCE_DIR}
)

target_link_libraries(${PROJECT_NAME}
    PRIVATE
        glfw
        imgui
        ${CMAKE_DL_LIBS}
)

if (WIN32)
    target_link_libraries(${PROJECT_NAME} PRIVATE opengl32 advapi32 winhttp)
else()
    find_package(OpenGL REQUIRED)
    target_link_libraries(${PROJECT_NAME} PRIVATE OpenGL::GL)
endif()

if (MSVC)
    target_compile_definitions(${PROJECT_NAME} PRIVATE _CRT_SECURE_NO_WARNINGS)
endif()

set_target_properties(${PROJECT_NAME} PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/bin
)

enable_testing()

add_executable(pace_analysis_tests
    ${SRC_DIR}/pace_analysis.c
    tests/pace_analysis_tests.cpp
)

target_include_directories(pace_analysis_tests
    PRIVATE
        ${INC_DIR}
)

add_test(NAME pace_analysis_tests COMMAND pace_analysis_tests)

add_executable(gpw_tests
    ${SRC_DIR}/gpw.c
    tests/gpw_tests.cpp
)

target_include_directories(gpw_tests
    PRIVATE
        ${INC_DIR}
)

add_test(NAME gpw_tests COMMAND gpw_tests)

add_executable(season_analysis_tests
    ${SRC_DIR}/season_analysis.c
    tests/season_analysis_tests.cpp
)

target_include_directories(season_analysis_tests
    PRIVATE
        ${INC_DIR}
)

add_test(NAME season_analysis_tests COMMAND season_analysis_tests)

add_executable(investment_tests
    ${SRC_DIR}/upgrading.c
    ${SRC_DIR}/investment.c
    ${SRC_DIR}/season_analysis.c
    ${SRC_DIR}/player_stats.c
    tests/investment_tests.cpp
)

target_include_directories(investment_tests
    PRIVATE
        ${INC_DIR}
)

add_test(NAME investment_tests COMMAND investment_tests)

add_executable(number_format_tests
    ${SRC_DIR}/number_format.cpp
    tests/number_format_tests.cpp
)

target_include_directories(number_format_tests
    PRIVATE
        ${INC_DIR}
)

add_test(NAME number_format_tests COMMAND number_format_tests)

add_executable(wave_api_tests
    ${SRC_DIR}/wave_api.cpp
    tests/wave_api_tests.cpp
)

target_include_directories(wave_api_tests
    PRIVATE
        ${INC_DIR}
)

add_test(NAME wave_api_tests COMMAND wave_api_tests)

add_executable(chart_scale_tests
    ${SRC_DIR}/chart_scale.c
    tests/chart_scale_tests.cpp
)

target_include_directories(chart_scale_tests
    PRIVATE
        ${INC_DIR}
)

add_test(NAME chart_scale_tests COMMAND chart_scale_tests)

add_executable(app_paths_tests
    ${SRC_DIR}/app_paths.c
    tests/app_paths_tests.cpp
)

target_include_directories(app_paths_tests
    PRIVATE
        ${INC_DIR}
)

add_test(NAME app_paths_tests COMMAND app_paths_tests)

add_executable(file_operations_tests
    ${SRC_DIR}/app_paths.c
    ${SRC_DIR}/file_operations.c
    ${SRC_DIR}/season_analysis.c
    ${SRC_DIR}/pace_analysis.c
    ${SRC_DIR}/settings_store.cpp
    ${SRC_DIR}/wave_api.cpp
    tests/file_operations_tests.cpp
)

target_include_directories(file_operations_tests
    PRIVATE
        ${INC_DIR}
)

set(FILE_OPERATIONS_TEST_DIR ${CMAKE_CURRENT_BINARY_DIR}/file_operations_test_data)
file(MAKE_DIRECTORY ${FILE_OPERATIONS_TEST_DIR})
add_test(NAME file_operations_tests COMMAND file_operations_tests)
set_tests_properties(file_operations_tests PROPERTIES WORKING_DIRECTORY ${FILE_OPERATIONS_TEST_DIR})

# release builds define ndebug, which would disable the test asserts.
foreach(TEST_TARGET
    pace_analysis_tests
    gpw_tests
    season_analysis_tests
    investment_tests
    number_format_tests
    wave_api_tests
    chart_scale_tests
    app_paths_tests
    file_operations_tests
)
    if (MSVC)
        target_compile_options(${TEST_TARGET} PRIVATE /UNDEBUG)
    else()
        target_compile_options(${TEST_TARGET} PRIVATE -UNDEBUG)
    endif()
endforeach()
