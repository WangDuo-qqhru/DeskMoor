#pragma once

#include <QElapsedTimer>
#include <QFileSystemWatcher>
#include <QObject>
#include <QTimer>

#include <windows.h>

namespace deskmoor {

class DesktopChangeWatcher : public QObject {
    Q_OBJECT

public:
    explicit DesktopChangeWatcher(int debounceSec = 6, bool installHook = true, QObject* parent = nullptr);
    ~DesktopChangeWatcher() override;

    static DWORD findDesktopExplorerPid();
    void rebindHook();
    DWORD hookedProcessId() const { return m_hookedPid; }

    void setDebounceSec(int debounceSec);
    int debounceSec() const { return m_debounceSec; }

    void pauseForGuard(int guardMs);
    void clearGuardForTest() { m_guardUntilMs = 0; }
    bool isGuarded() const;

    void triggerObservation();

signals:
    void desktopChangeSettled();

private slots:
    void onDebounceTimeout();

private:
    static void CALLBACK winEventProc(HWINEVENTHOOK hook,
                                      DWORD event,
                                      HWND hwnd,
                                      LONG idObject,
                                      LONG idChild,
                                      DWORD eventThread,
                                      DWORD eventTime);
    static bool isDesktopListViewWindow(HWND hwnd);

    int m_debounceSec = 6;
    bool m_installHookEnabled = true;
    QElapsedTimer m_clock;
    qint64 m_guardUntilMs = 0;
    QFileSystemWatcher m_fsWatcher;
    QTimer m_debounceTimer;
    HWINEVENTHOOK m_winEventHook = nullptr;
    DWORD m_hookedPid = 0;

    static DesktopChangeWatcher* s_instance;
};

}  // namespace deskmoor
