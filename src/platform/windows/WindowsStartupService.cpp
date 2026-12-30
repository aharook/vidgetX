#include "luma/platform/windows/WindowsStartupService.h"
#include <QCoreApplication>
#include <QSettings>

namespace luma {

bool WindowsStartupService::isEnabled() const {
    QSettings runKey(QStringLiteral("HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Run"), QSettings::NativeFormat);
    return runKey.contains(QStringLiteral("LumaMonitor"));
}

bool WindowsStartupService::setEnabled(bool enabled) const {
    QSettings runKey(QStringLiteral("HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Run"), QSettings::NativeFormat);
    if (enabled) runKey.setValue(QStringLiteral("LumaMonitor"), QStringLiteral("\"%1\"").arg(QCoreApplication::applicationFilePath()));
    else runKey.remove(QStringLiteral("LumaMonitor"));
    runKey.sync();
    return runKey.status() == QSettings::NoError;
}

}
