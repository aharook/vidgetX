#include "luma/platform/windows/PresentMonFpsProvider.h"
#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QProcessEnvironment>
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

namespace luma {

PresentMonFpsProvider::PresentMonFpsProvider(QObject* parent) : QObject(parent) {
    clock_.start();
    connect(&process_, &QProcess::readyReadStandardOutput, this, &PresentMonFpsProvider::readOutput);
    connect(&process_, &QProcess::errorOccurred, this, [this] {
        available_ = false;
        emit updated(0.0, false);
    });
    startCapture();
}

void PresentMonFpsProvider::startCapture() {
    const auto dir = QCoreApplication::applicationDirPath();
    QString executable = QDir(dir).filePath(QStringLiteral("PresentMon.exe"));
    if (!QFileInfo::exists(executable))
        executable = QDir(dir).filePath(QStringLiteral("PresentMon-2.6.1-x64.exe"));
    if (!QFileInfo::exists(executable)) return;
    process_.setProgram(executable);
    process_.setArguments({QStringLiteral("--output_stdout"), QStringLiteral("--no_console_stats")});
    process_.setWorkingDirectory(dir);
    process_.start(QIODevice::ReadOnly);
}

void PresentMonFpsProvider::readOutput() {
    pending_ += process_.readAllStandardOutput();
    while (true) {
        const auto newline = pending_.indexOf('\n');
        if (newline < 0) break;
        const auto line = pending_.left(newline).trimmed();
        pending_.remove(0, newline + 1);
        if (!line.isEmpty()) consumeLine(line);
    }
}

void PresentMonFpsProvider::consumeLine(const QByteArray& line) {
    const auto fields = line.split(',');
    if (processIdColumn_ < 0) {
        for (qsizetype i = 0; i < fields.size(); ++i) {
            auto name = fields[i].trimmed();
            name.replace("\"", "");
            if (name == "ProcessID") processIdColumn_ = static_cast<int>(i);
            if (name == "MsBetweenPresents") frameIntervalColumn_ = static_cast<int>(i);
        }
        return;
    }
    if (processIdColumn_ >= fields.size() || frameIntervalColumn_ >= fields.size()) return;
    bool pidOk = false;
    const auto pid = fields[processIdColumn_].toUInt(&pidOk);
    if (!pidOk) return;
    DWORD foregroundPid = 0;
    const auto foreground = GetForegroundWindow();
    if (foreground) GetWindowThreadProcessId(foreground, &foregroundPid);
    if (pid != foregroundPid || pid == GetCurrentProcessId()) return;
    bool intervalOk = false;
    const auto interval = fields[frameIntervalColumn_].toDouble(&intervalOk);
    if (!intervalOk || interval <= 0.0 || interval > 1000.0) return;

    const auto now = clock_.elapsed();
    frameTimesMs_.push_back(now);
    while (!frameTimesMs_.empty() && now - frameTimesMs_.front() > 1000) frameTimesMs_.pop_front();
    fps_ = static_cast<double>(frameTimesMs_.size());
    available_ = true;
    emit updated(fps_, true);
}

}
