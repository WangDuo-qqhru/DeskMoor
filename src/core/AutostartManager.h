#pragma once

#include <QString>

namespace desklock {

class AutostartManager {
public:
    static bool isEnabled();
    static bool setEnabled(bool enabled, const QString& exePath, QString& outError);
};

}  // namespace desklock
