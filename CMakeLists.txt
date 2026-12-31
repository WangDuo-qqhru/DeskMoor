cmake_minimum_required(VERSION 3.21)

file(READ "${CMAKE_CURRENT_SOURCE_DIR}/VERSION" DESKLOCK_VERSION_RAW)
string(STRIP "${DESKLOCK_VERSION_RAW}" DESKLOCK_VERSION)
if(NOT DESKLOCK_VERSION MATCHES "^[0-9]+\\.[0-9]+\\.[0-9]+$")
    message(FATAL_ERROR "Invalid VERSION file content: '${DESKLOCK_VERSION}'")
endif()

project(DeskLock VERSION ${DESKLOCK_VERSION} LANGUAGES CXX)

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
    DESKLOCK_VERSION="${DESKLOCK_VERSION}"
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

add_library(desklock_core STATIC ${CORE_SOURCES})
target_include_directories(desklock_core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_link_libraries(desklock_core PUBLIC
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

string(REPLACE "." "," DESKLOCK_VERSION_COMMA "${DESKLOCK_VERSION}")
set(DESKLOCK_ICON_PATH "${CMAKE_CURRENT_SOURCE_DIR}/assets/desklock.ico")
configure_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/packaging/windows/version.rc.in"
    "${CMAKE_CURRENT_BINARY_DIR}/version.rc"
    @ONLY
)

add_executable(DeskLock WIN32
    src/main.cpp
    ${UI_SOURCES}
    "${CMAKE_CURRENT_BINARY_DIR}/version.rc"
)
target_link_libraries(DeskLock PRIVATE
    desklock_core
    Qt6::Widgets
    Qt6::Svg
    dwmapi
)

enable_testing()
add_executable(desklock_tests
    tests/test_desklock.cpp
    ${UI_SOURCES}
)
target_link_libraries(desklock_tests PRIVATE
    desklock_core
    Qt6::Widgets
    Qt6::Svg
    Qt6::Test
    dwmapi
)
add_test(NAME desklock_tests COMMAND desklock_tests)

add_executable(desklock_screenshots
    scripts/render-screenshots.cpp
    ${UI_SOURCES}
)
target_link_libraries(desklock_screenshots PRIVATE
    desklock_core
    Qt6::Widgets
    Qt6::Svg
    dwmapi
)
