#pragma once
#include "luma/core/IMetricsProvider.h"
#include "luma/platform/windows/PresentMonFpsProvider.h"
#include "luma/platform/windows/WindowsStartupService.h"
#include <QMainWindow>
#include <memory>

class QStackedWidget;
class QLabel;
class QTimer;
class QToolButton;
class QWidget;

namespace luma {

class MainWindow final : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(std::unique_ptr<IMetricsProvider> metrics,
                        std::unique_ptr<PresentMonFpsProvider> fps,
                        QWidget* parent = nullptr);

private slots:
    void refresh();
    void showExpanded();
    void showCompact();
    void showMini();
    void updateFps(double fps, bool available);

private:
    QWidget* buildCompactView();
    QWidget* buildExpandedView();
    QWidget* buildMiniView();
    QWidget* buildMetric(const QString& title, QLabel** value, QLabel** footnote, const QString& objectName);
    void positionAtTopCenter();
    void setLoadColor(QWidget* target, double percent);

    std::unique_ptr<IMetricsProvider> metrics_;
    std::unique_ptr<PresentMonFpsProvider> fps_;
    WindowsStartupService startup_;
    QStackedWidget* pages_ = nullptr;
    QWidget* compactPage_ = nullptr;
    QWidget* expandedPage_ = nullptr;
    QWidget* miniPage_ = nullptr;
    QLabel* cpuValue_ = nullptr;
    QLabel* memoryValue_ = nullptr;
    QLabel* vramValue_ = nullptr;
    QLabel* fpsValue_ = nullptr;
    QLabel* cpuDetail_ = nullptr;
    QLabel* memoryDetail_ = nullptr;
    QLabel* vramDetail_ = nullptr;
    QLabel* fpsDetail_ = nullptr;
    QLabel* fpsStatus_ = nullptr;
    QLabel* expandedCpuValue_ = nullptr;
    QLabel* expandedMemoryValue_ = nullptr;
    QLabel* expandedVramValue_ = nullptr;
    QLabel* expandedFpsValue_ = nullptr;
    QLabel* expandedCpuDetail_ = nullptr;
    QLabel* expandedMemoryDetail_ = nullptr;
    QLabel* expandedVramDetail_ = nullptr;
    QLabel* expandedFpsStatus_ = nullptr;
    QWidget* cpuMetric_ = nullptr;
    QWidget* memoryMetric_ = nullptr;
    QWidget* vramMetric_ = nullptr;
    QTimer* timer_ = nullptr;
};

}
