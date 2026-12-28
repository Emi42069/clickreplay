cmake_minimum_required(VERSION 3.20)

project(click_replay_gui LANGUAGES CXX C) # C is needed to build the vendored miniz sources

if(WIN32)
    add_definitions(-DUNICODE -D_UNICODE)
endif()
add_definitions(-DMINIZ_NO_ARCHIVE_APIS)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

include(FetchContent)

FetchContent_Declare(
    imgui
    GIT_REPOSITORY https://github.com/ocornut/imgui.git
    GIT_TAG docking
)
FetchContent_MakeAvailable(imgui)

FetchContent_Declare(
    json
    URL https://github.com/nlohmann/json/releases/download/v3.11.3/json.tar.xz
)
FetchContent_MakeAvailable(json)

add_executable(click_replay_gui WIN32
    src/main.cpp
    src/AppState.cpp
    src/AppState.h
    src/replay/ReplayEngine.cpp
    src/replay/ReplayEngine.h
    src/replay/ReplayConfig.h
    src/replay/ReplaySnapshot.h
    src/recording/Recorder.cpp
    src/recording/Recorder.h
    src/recording/RecordingConfig.h
    src/recording/RecordingSnapshot.h
    src/data/Dataset.cpp
    src/data/Dataset.h
    src/input/Input.cpp
    src/input/Input.h
    src/platform/Platform.cpp
    src/platform/Platform.h
    src/stats/Statistics.cpp
    src/stats/Statistics.h
    src/gui/Gui.cpp
    src/gui/Gui.h
    src/gui/Dashboard.cpp
    src/gui/Dashboard.h
    src/gui/DatasetPage.cpp
    src/gui/DatasetPage.h
    src/gui/RecorderPage.cpp
    src/gui/RecorderPage.h
    src/gui/AnalyticsPage.cpp
    src/gui/AnalyticsPage.h
    src/gui/SettingsPage.cpp
    src/gui/SettingsPage.h
    src/gui/LogsPage.cpp
    src/gui/LogsPage.h
    ${imgui_SOURCE_DIR}/imgui.cpp
    ${imgui_SOURCE_DIR}/imgui_demo.cpp
    ${imgui_SOURCE_DIR}/imgui_draw.cpp
    ${imgui_SOURCE_DIR}/imgui_tables.cpp
    ${imgui_SOURCE_DIR}/imgui_widgets.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_win32.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_dx11.cpp
    ${imgui_SOURCE_DIR}/misc/cpp/imgui_stdlib.cpp
)

set_target_properties(click_replay_gui PROPERTIES OUTPUT_NAME Tasto)

target_include_directories(click_replay_gui PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${imgui_SOURCE_DIR}
    ${imgui_SOURCE_DIR}/backends
)

target_link_libraries(click_replay_gui PRIVATE d3d11 dxgi d3dcompiler dwmapi comdlg32 nlohmann_json::nlohmann_json)


if(MSVC)
    target_compile_options(click_replay_gui PRIVATE
        /W3 /EHsc /DNOMINMAX
        $<$<CONFIG:Release>:/O2 /Oi /GL /DNDEBUG>
        $<$<CONFIG:Debug>:/Od /RTC1 /Zi /D_DEBUG>
    )
    target_link_options(click_replay_gui PRIVATE
        $<$<CONFIG:Release>:/LTCG /OPT:REF /OPT:ICF>
    )
    target_link_options(click_replay_gui PRIVATE "/MANIFESTUAC:NO")
endif()

