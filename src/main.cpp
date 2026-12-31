#include "core/AutostartManager.h"
#include "core/ConfigStore.h"
#include "core/DesktopChangeWatcher.h"
#include "core/DesktopService.h"
#include "core/DisplayMonitor.h"
#include "core/HotkeyManager.h"
#include "core/MemoryTrimmer.h"
#include "ui/GlassStyle.h"
#include "ui/MainWindow.h"
#include "ui/TrayController.h"

#include <windows.h>
#include <objbase.h>

#include <QApplication>
#include <QAbstractNativeEventFilter>
#include <QTimer>

#include <cstdio>
#include <string>

namespace {

constexpr wchar_t kSingleInstanceMutex[] = L"Local\\DeskLock_SingleInstance_Mutex";
constexpr wchar_t kWakeupWindowTitlePrefix[] = L"DeskLock v";

class WakeupEventFilter : public QAbstractNativeEventFilter {
public:
    explicit WakeupEventFilter(UINT msgId, desklock::ui::MainWindow& win)
        : m_msgId(msgId), m_win(win) {}

    bool nativeEventFilter(const QByteArray& eventType, void* message, qintptr*) override {
        if (eventType != "windows_generic_MSG" && eventType != "windows_dispatcher_MSG") {
            return false;
        }
        auto* msg = static_cast<MSG*>(message);
        if (msg && msg->message == m_msgId) {
            m_win.showAndRaise();
            return true;
        }
        return false;
    }

private:
    UINT m_msgId;
    desklock::ui::MainWindow& m_win;
};

void printConsoleLine(const char* text) {
    const std::string line = std::string(text) + "\n";
    HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
    if (hOut != nullptr && hOut != INVALID_HANDLE_VALUE && GetFileType(hOut) != FILE_TYPE_UNKNOWN) {
        DWORD written = 0;
        WriteFile(hOut, line.data(), static_cast<DWORD>(line.size()), &written, nullptr);
        return;
    }
    if (AttachConsole(ATTACH_PARENT_PROCESS)) {
        HANDLE hCon = CreateFileW(L"CONOUT$", GENERIC_WRITE, FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
        if (hCon != INVALID_HANDLE_VALUE) {
            DWORD written = 0;
            WriteFile(hCon, line.data(), static_cast<DWORD>(line.size()), &written, nullptr);
            CloseHandle(hCon);
        }
        FreeConsole();
    }
}

}  // namespace

int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, int) {
    int argc = __argc;
    char** argv = __argv;

    for (int i = 1; i < argc; ++i) {
        if (strcmp(argv[i], "--version") == 0 || strcmp(argv[i], "-v") == 0) {
            printConsoleLine("DeskLock " DESKLOCK_VERSION);
            return 0;
        }
        if (strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "-h") == 0) {
            printConsoleLine("DeskLock " DESKLOCK_VERSION " - Multi-resolution Windows desktop layout guardian.\nOptions:\n  --autostart   Start minimized to system tray\n  --version     Show version\n  --help        Show help");
            return 0;
        }
    }

    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

    const UINT wakeupMsg = RegisterWindowMessageW(L"DeskLock_Wakeup_Message");
    HANDLE hMutex = CreateMutexW(nullptr, FALSE, kSingleInstanceMutex);
    if (hMutex && GetLastError() == ERROR_ALREADY_EXISTS) {
        EnumWindows([](HWND hwnd, LPARAM lp) -> BOOL {
            wchar_t title[128]{};
            GetWindowTextW(hwnd, title, 128);
            if (wcsncmp(title, kWakeupWindowTitlePrefix, wcslen(kWakeupWindowTitlePrefix)) == 0) {
                PostMessageW(hwnd, static_cast<UINT>(lp), 0, 0);
                return FALSE;
            }
            return TRUE;
        }, static_cast<LPARAM>(wakeupMsg));
        CloseHandle(hMutex);
        CoUninitialize();
        return 0;
    }

    QApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("DeskLock"));
    app.setApplicationVersion(QStringLiteral(DESKLOCK_VERSION));
    app.setQuitOnLastWindowClosed(false);

    desklock::ui::applyGlobalLightStyle(app);

    bool isAutostart = false;
    for (int i = 1; i < argc; ++i) {
        if (strcmp(argv[i], "--autostart") == 0) {
            isAutostart = true;
            break;
        }
    }

    desklock::ConfigStore store;
    const desklock::AppSettings settings = store.settings();

    desklock::DesktopService service(store);
    desklock::DisplayMonitor displayMonitor(settings.debounceMs);
    desklock::DesktopChangeWatcher desktopWatcher(settings.autoSaveDebounceSec, true);
    desklock::HotkeyManager hotkeyManager;

    QStringList hkWarnings;
    hotkeyManager.applyBindings(settings.hotkeys, hkWarnings);

    desklock::ui::MainWindow mainWindow(store, service, displayMonitor, desktopWatcher, hotkeyManager);
    desklock::ui::TrayController tray;
    tray.setAutoRestoreChecked(settings.autoRestoreOnDisplayChange);
    tray.setAutostartChecked(desklock::AutostartManager::isEnabled());

    WakeupEventFilter wakeupFilter(wakeupMsg, mainWindow);
    app.installNativeEventFilter(&displayMonitor);
    app.installNativeEventFilter(&hotkeyManager);
    app.installNativeEventFilter(&wakeupFilter);

    QObject::connect(&hotkeyManager, &desklock::HotkeyManager::saveRequested,
                     &mainWindow, &desklock::ui::MainWindow::onSaveCurrentLayout);
    QObject::connect(&hotkeyManager, &desklock::HotkeyManager::restoreRequested,
                     &mainWindow, &desklock::ui::MainWindow::onRestoreSelectedOrCurrent);
    QObject::connect(&hotkeyManager, &desklock::HotkeyManager::toggleWindowRequested,
                     &mainWindow, [&mainWindow]() {
                         if (mainWindow.isVisible()) {
                             mainWindow.hide();
                         } else {
                             mainWindow.showAndRaise();
                         }
                     });

    QObject::connect(&tray, &desklock::ui::TrayController::showWindowRequested,
                     &mainWindow, &desklock::ui::MainWindow::showAndRaise);
    QObject::connect(&tray, &desklock::ui::TrayController::saveLayoutRequested,
                     &mainWindow, &desklock::ui::MainWindow::onSaveCurrentLayout);
    QObject::connect(&tray, &desklock::ui::TrayController::restoreLayoutRequested,
                     &mainWindow, &desklock::ui::MainWindow::onRestoreSelectedOrCurrent);
    QObject::connect(&tray, &desklock::ui::TrayController::autoRestoreToggled,
                     &mainWindow, &desklock::ui::MainWindow::onToggleAutoRestore);
    QObject::connect(&tray, &desklock::ui::TrayController::autostartToggled,
                     &mainWindow, &desklock::ui::MainWindow::onToggleAutostart);
    QObject::connect(&tray, &desklock::ui::TrayController::quitRequested,
                     &mainWindow, [&tray, &mainWindow]() {
                         tray.hideIcon();
                         mainWindow.onQuitRequested();
                     });

    QObject::connect(&mainWindow, &desklock::ui::MainWindow::autoRestoreChanged,
                     &tray, &desklock::ui::TrayController::setAutoRestoreChecked);
    QObject::connect(&mainWindow, &desklock::ui::MainWindow::autostartChanged,
                     &tray, &desklock::ui::TrayController::setAutostartChecked);
    QObject::connect(&mainWindow, &desklock::ui::MainWindow::trayNotifyRequested,
                     &tray, &desklock::ui::TrayController::showNotification);

    if (isAutostart) {
        QTimer::singleShot(1500, []() {
            desklock::MemoryTrimmer::trimWorkingSet();
        });
    } else {
        mainWindow.showAndRaise();
        QTimer::singleShot(180, [&mainWindow]() {
            mainWindow.showOnboardingIfNeeded(false);
        });
    }

    const int rc = app.exec();
    hotkeyManager.unregisterAll();
    if (hMutex) {
        CloseHandle(hMutex);
    }
    CoUninitialize();
    return rc;
}
