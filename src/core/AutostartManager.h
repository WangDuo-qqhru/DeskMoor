#pragma once

#include <QString>

namespace deskmoor {

class AutostartManager {
public:
    static bool isEnabled();
    static bool setEnabled(bool enabled, const QString& exePath, QString& outError);
    static void repairPathIfEnabled(const QString& currentExePath);
};

}  // namespace deskmoor
