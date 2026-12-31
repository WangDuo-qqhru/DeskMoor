#include "AutostartManager.h"

#include <windows.h>

#include <QDir>

namespace desklock {

namespace {
constexpr wchar_t kRunRegPath[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
constexpr wchar_t kValueName[] = L"DeskLock";
}  // namespace

bool AutostartManager::isEnabled() {
    HKEY hKey = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, kRunRegPath, 0, KEY_READ, &hKey) != ERROR_SUCCESS) {
        return false;
    }
    DWORD type = 0;
    DWORD size = 0;
    const LONG rc = RegQueryValueExW(hKey, kValueName, nullptr, &type, nullptr, &size);
    RegCloseKey(hKey);
    return rc == ERROR_SUCCESS && (type == REG_SZ || type == REG_EXPAND_SZ) && size > sizeof(wchar_t);
}

bool AutostartManager::setEnabled(bool enabled, const QString& exePath, QString& outError) {
    HKEY hKey = nullptr;
    LONG rc = RegCreateKeyExW(HKEY_CURRENT_USER, kRunRegPath, 0, nullptr, 0, KEY_SET_VALUE, nullptr, &hKey, nullptr);
    if (rc != ERROR_SUCCESS) {
        outError = QStringLiteral("打开启动项注册表失败 (Win32=%1)").arg(rc);
        return false;
    }

    if (!enabled) {
        rc = RegDeleteValueW(hKey, kValueName);
        RegCloseKey(hKey);
        if (rc != ERROR_SUCCESS && rc != ERROR_FILE_NOT_FOUND) {
            outError = QStringLiteral("移除开机自启项失败 (Win32=%1)").arg(rc);
            return false;
        }
        return true;
    }

    const QString nativeExe = QDir::toNativeSeparators(exePath);
    const QString cmd = QStringLiteral("\"%1\" --autostart").arg(nativeExe);
    const std::wstring wCmd = cmd.toStdWString();
    rc = RegSetValueExW(
        hKey,
        kValueName,
        0,
        REG_SZ,
        reinterpret_cast<const BYTE*>(wCmd.c_str()),
        static_cast<DWORD>((wCmd.size() + 1) * sizeof(wchar_t)));
    RegCloseKey(hKey);
    if (rc != ERROR_SUCCESS) {
        outError = QStringLiteral("写入开机自启项失败 (Win32=%1)").arg(rc);
        return false;
    }
    return true;
}

void AutostartManager::repairPathIfEnabled(const QString& currentExePath) {
    HKEY hKey = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, kRunRegPath, 0, KEY_READ, &hKey) != ERROR_SUCCESS) {
        return;
    }
    wchar_t buf[1024]{};
    DWORD size = sizeof(buf);
    DWORD type = 0;
    const LONG rc = RegQueryValueExW(hKey, kValueName, nullptr, &type, reinterpret_cast<LPBYTE>(buf), &size);
    RegCloseKey(hKey);
    if (rc != ERROR_SUCCESS || (type != REG_SZ && type != REG_EXPAND_SZ)) {
        return;
    }
    const QString existing = QString::fromWCharArray(buf);
    const QString expected = QStringLiteral("\"%1\" --autostart").arg(QDir::toNativeSeparators(currentExePath));
    if (existing.compare(expected, Qt::CaseInsensitive) != 0) {
        QString ignored;
        setEnabled(true, currentExePath, ignored);
    }
}

}  // namespace desklock
