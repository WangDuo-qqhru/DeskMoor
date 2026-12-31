#include "core/AutostartManager.h"
#include "core/ConfigStore.h"
#include "core/DesktopChangeWatcher.h"
#include "core/DesktopService.h"
#include "core/DisplayMonitor.h"
#include "core/GuardianController.h"
#include "core/HotkeyManager.h"
#include "core/MemoryTrimmer.h"
#include "ui/GlassStyle.h"
#include "ui/MainWindow.h"
#include "ui/TrayController.h"

#include <windows.h>
#include <objbase.h>

#include <QAbstractNativeEventFilter>
#include <QApplication>
#include <QPointer>
#include <QTimer>

#include <cstdio>
#include <functional>
#include <string>

namespace {

constexpr wchar_t kSingleInstanceMutex[] = L"Local\\DeskLock_SingleInstance_Mutex";
constexpr wchar_t kIpcWindowTitle[] = L"DeskLock_IPC_Wakeup";

class SystemMessageFilter : public QAbstractNativeEventFilter {
public:
    SystemMessageFilter(UINT wakeupMsg,
                        UINT taskbarCreatedMsg,
                        std::function<void()> onWakeup,
                        std::function<void()> onTaskbarCreated)
        : m_wakeupMsg(wakeupMsg)
        , m_taskbarCreatedMsg(taskbarCreatedMsg)
        , m_onWakeup(std::move(onWakeup))
        , m_onTaskbarCreated(std::move(onTaskbarCreated)) {}

    bool nativeEventFilter(const QByteArray& eventType, void* message, qintptr*) override {
        if (eventType != "windows_generic_MSG" && eventType != "windows_dispatcher_MSG") {
            return false;
        }
        auto* msg = static_cast<MSG*>(message);
        if (!msg) {
            return false;
        }
        if (msg->message == m_wakeupMsg) {
            if (m_onWakeup) m_onWakeup();
            return true;
        }
        if (m_taskbarCreatedMsg != 0 && msg->message == m_taskbarCreatedMsg) {
            if (m_onTaskbarCreated) m_onTaskbarCreated();
        }
        return false;
    }

private:
    UINT m_wakeupMsg;
    UINT m_taskbarCreatedMsg;
    std::function<void()> m_onWakeup;
    std::function<void()> m_onTaskbarCreated;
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

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE, LPSTR, int) {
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
    const UINT taskbarCreatedMsg = RegisterWindowMessageW(L"TaskbarCreated");
    HANDLE hMutex = CreateMutexW(nullptr, FALSE, kSingleInstanceMutex);
    if (hMutex && GetLastError() == ERROR_ALREADY_EXISTS) {
        HWND hIpc = FindWindowExW(HWND_MESSAGE, nullptr, L"STATIC", kIpcWindowTitle);
        if (hIpc) {
            PostMessageW(hIpc, wakeupMsg, 0, 0);
        }
        CloseHandle(hMutex);
        CoUninitialize();
        return 0;
    }

    HWND hIpcWnd = CreateWindowExW(0, L"STATIC", kIpcWindowTitle, 0, 0, 0, 0, 0,
                                   HWND_MESSAGE, nullptr, hInstance, nullptr);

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
    desklock::AutostartManager::repairPathIfEnabled(QCoreApplication::applicationFilePath());

    desklock::DesktopService service(store);
    desklock::DisplayMonitor displayMonitor(settings.debounceMs);
    desklock::DesktopChangeWatcher desktopWatcher(settings.autoSaveDebounceSec, true);
    desklock::HotkeyManager hotkeyManager;

    QStringList hkWarnings;
    hotkeyManager.applyBindings(settings.hotkeys, hkWarnings);

    desklock::GuardianController guardian(
        store, service, displayMonitor, desktopWatcher, hotkeyManager,
        QCoreApplication::applicationFilePath());

    desklock::ui::TrayController tray;
    tray.setAutoRestoreChecked(settings.autoRestoreOnDisplayChange);
    tray.setAutostartChecked(desklock::AutostartManager::isEnabled());

    QPointer<desklock::ui::MainWindow> mainWindow;
    auto ensureAndShowMainWindow = [&](bool showGuideIfNeeded) {
        desktopWatcher.rebindHook();
        if (!mainWindow) {
            mainWindow = new desklock::ui::MainWindow(store, service, displayMonitor, guardian);
            QObject::connect(mainWindow, &desklock::ui::MainWindow::hiddenToTray, &app, [&mainWindow]() {
                if (mainWindow) {
                    mainWindow->deleteLater();
                    mainWindow = nullptr;
                }
                QTimer::singleShot(800, []() {
                    desklock::MemoryTrimmer::trimWorkingSet();
                });
            });
        }
        mainWindow->showAndRaise();
        if (showGuideIfNeeded) {
            QTimer::singleShot(160, [mainWindow]() {
                if (mainWindow) {
                    mainWindow->showOnboardingIfNeeded(false);
                }
            });
        }
    };

    SystemMessageFilter sysFilter(
        wakeupMsg,
        taskbarCreatedMsg,
        [&]() { ensureAndShowMainWindow(false); },
        [&]() { desktopWatcher.rebindHook(); });

    app.installNativeEventFilter(&displayMonitor);
    app.installNativeEventFilter(&hotkeyManager);
    app.installNativeEventFilter(&sysFilter);

    QObject::connect(&displayMonitor, &desklock::DisplayMonitor::taskbarCreated,
                     &desktopWatcher, &desklock::DesktopChangeWatcher::rebindHook);

    QObject::connect(&hotkeyManager, &desklock::HotkeyManager::saveRequested,
                     &guardian, &desklock::GuardianController::saveCurrentLayout);
    QObject::connect(&hotkeyManager, &desklock::HotkeyManager::restoreRequested,
                     &guardian, [&guardian]() { guardian.restoreLayout(); });
    QObject::connect(&hotkeyManager, &desklock::HotkeyManager::toggleWindowRequested,
                     &app, [&]() {
                         if (mainWindow && mainWindow->isVisible()) {
                             mainWindow->close();
                         } else {
                             ensureAndShowMainWindow(false);
                         }
                     });

    QObject::connect(&tray, &desklock::ui::TrayController::showWindowRequested,
                     &app, [&]() { ensureAndShowMainWindow(false); });
    QObject::connect(&tray, &desklock::ui::TrayController::saveLayoutRequested,
                     &guardian, &desklock::GuardianController::saveCurrentLayout);
    QObject::connect(&tray, &desklock::ui::TrayController::restoreLayoutRequested,
                     &guardian, [&guardian]() { guardian.restoreLayout(); });
    QObject::connect(&tray, &desklock::ui::TrayController::autoRestoreToggled,
                     &guardian, &desklock::GuardianController::setAutoRestoreEnabled);
    QObject::connect(&tray, &desklock::ui::TrayController::autostartToggled,
                     &guardian, &desklock::GuardianController::setAutostartEnabled);
    QObject::connect(&tray, &desklock::ui::TrayController::quitRequested,
                     &app, [&]() {
                         tray.hideIcon();
                         if (mainWindow) {
                             mainWindow->prepareToQuit();
                             mainWindow->close();
                         }
                         app.quit();
                     });

    QObject::connect(&guardian, &desklock::GuardianController::autoRestoreChanged,
                     &tray, &desklock::ui::TrayController::setAutoRestoreChecked);
    QObject::connect(&guardian, &desklock::GuardianController::autostartChanged,
                     &tray, &desklock::ui::TrayController::setAutostartChecked);
    QObject::connect(&guardian, &desklock::GuardianController::userFeedback,
                     &tray, [&tray](const QString& title, const QString& msg, bool, bool showTrayNotification) {
                         if (showTrayNotification) {
                             tray.showNotification(title, msg);
                         }
                     });

    QTimer::singleShot(2000, &guardian, &desklock::GuardianController::runStartupAutoSaveCheck);

    if (isAutostart) {
        QTimer::singleShot(1500, []() {
            desklock::MemoryTrimmer::trimWorkingSet();
        });
    } else {
        ensureAndShowMainWindow(true);
    }

    const int rc = app.exec();
    hotkeyManager.unregisterAll();
    if (hIpcWnd) {
        DestroyWindow(hIpcWnd);
    }
    if (hMutex) {
        CloseHandle(hMutex);
    }
    CoUninitialize();
    return rc;
}
