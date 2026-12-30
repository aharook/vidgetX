#include "luma/platform/windows/WindowsMetricsProvider.h"
#include "luma/platform/windows/PresentMonFpsProvider.h"
#include "luma/ui/MainWindow.h"
#include <QApplication>
#include <memory>

int main(int argc, char* argv[]) {
    QApplication application(argc, argv);
    QCoreApplication::setApplicationName("Luma Monitor");
    QCoreApplication::setOrganizationName("Luma");
    QApplication::setQuitOnLastWindowClosed(false);

    auto metrics = std::make_unique<luma::WindowsMetricsProvider>();
    auto fps = std::make_unique<luma::PresentMonFpsProvider>();
    luma::MainWindow window(std::move(metrics), std::move(fps));
    window.show();
    return application.exec();
}
