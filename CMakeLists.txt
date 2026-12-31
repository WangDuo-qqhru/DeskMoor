cmake_minimum_required(VERSION 3.21)

file(READ "${CMAKE_CURRENT_SOURCE_DIR}/VERSION" DESKMOOR_VERSION_RAW)
string(STRIP "${DESKMOOR_VERSION_RAW}" DESKMOOR_VERSION)
if(NOT DESKMOOR_VERSION MATCHES "^[0-9]+\\.[0-9]+\\.[0-9]+$")
    message(FATAL_ERROR "Invalid VERSION file content: '${DESKMOOR_VERSION}'")
endif()

project(DeskMoor VERSION ${DESKMOOR_VERSION} LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets Svg Test)

if(MSVC)
    add_compile_options(/utf-8 /Zc:__cplusplus /permissive- /W3)
    set(CMAKE_RC_FLAGS "${CMAKE_RC_FLAGS} /c65001")
endif()

add_compile_definitions(
    DESKMOOR_VERSION="${DESKMOOR_VERSION}"
    UNICODE
    _UNICODE
    NOMINMAX
    WIN32_LEAN_AND_MEAN
)

set(CORE_SOURCES
    src/core/Models.h
    src/core/DisplayMonitor.h
    src/core/DisplayMonitor.cpp
    src/core/DesktopChangeWatcher.h
    src/core/DesktopChangeWatcher.cpp
    src/core/GuardianController.h
    src/core/GuardianController.cpp
    src/core/DesktopBackend.h
    src/core/DesktopComBackend.h
    src/core/DesktopComBackend.cpp
    src/core/DesktopListViewBackend.h
    src/core/DesktopListViewBackend.cpp
    src/core/LayoutPlacement.h
    src/core/LayoutPlacement.cpp
    src/core/ConfigStore.h
    src/core/ConfigStore.cpp
    src/core/DesktopService.h
    src/core/DesktopService.cpp
    src/core/HotkeyManager.h
    src/core/HotkeyManager.cpp
    src/core/AutostartManager.h
    src/core/AutostartManager.cpp
    src/core/MemoryTrimmer.h
    src/core/MemoryTrimmer.cpp
)

add_library(deskmoor_core STATIC ${CORE_SOURCES})
target_include_directories(deskmoor_core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_link_libraries(deskmoor_core PUBLIC
    Qt6::Core
    Qt6::Gui
    ole32
    oleaut32
    uuid
    shell32
    shlwapi
    user32
    shcore
    advapi32
    wtsapi32
)

set(UI_SOURCES
    src/ui/GlassStyle.h
    src/ui/GlassStyle.cpp
    src/ui/ToastOverlay.h
    src/ui/ToastOverlay.cpp
    src/ui/LayoutMinimapWidget.h
    src/ui/LayoutMinimapWidget.cpp
    src/ui/OnboardingDialog.h
    src/ui/OnboardingDialog.cpp
    src/ui/SettingsDialog.h
    src/ui/SettingsDialog.cpp
    src/ui/MainWindow.h
    src/ui/MainWindow.cpp
    src/ui/TrayController.h
    src/ui/TrayController.cpp
)

string(REPLACE "." "," DESKMOOR_VERSION_COMMA "${DESKMOOR_VERSION}")
set(DESKMOOR_ICON_PATH "${CMAKE_CURRENT_SOURCE_DIR}/assets/deskmoor.ico")
configure_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/packaging/windows/version.rc.in"
    "${CMAKE_CURRENT_BINARY_DIR}/version.rc"
    @ONLY
)

add_executable(DeskMoor WIN32
    src/main.cpp
    ${UI_SOURCES}
    "${CMAKE_CURRENT_BINARY_DIR}/version.rc"
)
target_link_libraries(DeskMoor PRIVATE
    deskmoor_core
    Qt6::Widgets
    Qt6::Svg
    dwmapi
)

enable_testing()
add_executable(deskmoor_tests
    tests/test_deskmoor.cpp
    ${UI_SOURCES}
)
target_link_libraries(deskmoor_tests PRIVATE
    deskmoor_core
    Qt6::Widgets
    Qt6::Svg
    Qt6::Test
    dwmapi
)
add_test(NAME deskmoor_tests COMMAND deskmoor_tests)

add_executable(deskmoor_screenshots
    scripts/render-screenshots.cpp
    ${UI_SOURCES}
)
target_link_libraries(deskmoor_screenshots PRIVATE
    deskmoor_core
    Qt6::Widgets
    Qt6::Svg
    dwmapi
)
