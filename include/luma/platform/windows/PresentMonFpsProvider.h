#pragma once
#include <QObject>
#include <QProcess>
#include <QByteArray>
#include <QElapsedTimer>
#include <deque>

namespace luma {

class PresentMonFpsProvider final : public QObject {
    Q_OBJECT
public:
    explicit PresentMonFpsProvider(QObject* parent = nullptr);
    double fps() const { return fps_; }
    bool available() const { return available_; }

signals:
    void updated(double fps, bool available);

private slots:
    void readOutput();

private:
    void startCapture();
    void consumeLine(const QByteArray& line);
    QProcess process_;
    QByteArray pending_;
    int processIdColumn_ = -1;
    int frameIntervalColumn_ = -1;
    std::deque<qint64> frameTimesMs_;
    QElapsedTimer clock_;
    double fps_ = 0.0;
    bool available_ = false;
};

}
