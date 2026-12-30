#include "luma/ui/MainWindow.h"
#include <QApplication>
#include <QGuiApplication>
#include <QLabel>
#include <QMenu>
#include <QPushButton>
#include <QScreen>
#include <QStackedWidget>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFrame>

namespace luma {

MainWindow::MainWindow(std::unique_ptr<IMetricsProvider> metrics,
                       std::unique_ptr<PresentMonFpsProvider> fps,
                       QWidget* parent)
    : QMainWindow(parent), metrics_(std::move(metrics)), fps_(std::move(fps)) {
    setWindowFlags(Qt::Window | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint | Qt::Tool | Qt::WindowDoesNotAcceptFocus);
    setAttribute(Qt::WA_TranslucentBackground);
    setAttribute(Qt::WA_ShowWithoutActivating);
    setObjectName(QStringLiteral("appWindow"));
    setStyleSheet(QStringLiteral(
        "QWidget#appWindow{background:transparent;color:#edf5ff;font-family:'Segoe UI';}"
        "QWidget#surface{background:#111923;border:1px solid #273647;border-radius:15px;}"
        "QLabel#brand{font-size:11px;font-weight:700;letter-spacing:2px;color:#dce8f5;}"
        "QLabel#section{font-size:9px;font-weight:650;letter-spacing:1.1px;color:#91a1b5;}"
        "QLabel#value{font-size:25px;font-weight:500;color:#eff6ff;}"
        "QLabel#hint{font-size:9px;color:#8798ad;}"
        "QToolButton,QPushButton#chrome{border:0;background:transparent;color:#a9b8ca;padding:5px 8px;border-radius:6px;}"
        "QToolButton:hover,QPushButton#chrome:hover{background:#253243;color:white;}"
        "QPushButton#mini{border:1px solid #2d5a62;border-radius:10px;background:#12212a;color:#d8f7fa;font-size:14px;font-weight:650;}"
        "QPushButton#mini:hover{background:#19313b;}"
    ));

    pages_ = new QStackedWidget(this);
    compactPage_ = buildCompactView();
    expandedPage_ = buildExpandedView();
    miniPage_ = buildMiniView();
    pages_->addWidget(compactPage_);
    pages_->addWidget(expandedPage_);
    pages_->addWidget(miniPage_);
    setCentralWidget(pages_);

    connect(fps_.get(), &PresentMonFpsProvider::updated, this, &MainWindow::updateFps);
    timer_ = new QTimer(this);
    timer_->setInterval(1000);
    connect(timer_, &QTimer::timeout, this, &MainWindow::refresh);
    timer_->start();
    refresh();
    resize(680, 118);
    positionAtTopCenter();
}

QWidget* MainWindow::buildMetric(const QString& title, QLabel** value, QLabel** footnote, const QString& objectName) {
    auto* column = new QWidget;
    column->setObjectName(objectName);
    auto* layout = new QVBoxLayout(column);
    layout->setContentsMargins(12, 6, 12, 6);
    layout->setSpacing(6);
    auto* heading = new QLabel(title);
    heading->setObjectName(QStringLiteral("section"));
    *value = new QLabel(QStringLiteral("—"));
    (*value)->setObjectName(QStringLiteral("value"));
    *footnote = new QLabel;
    (*footnote)->setObjectName(QStringLiteral("hint"));
    layout->addWidget(heading);
    layout->addWidget(*value);
    layout->addWidget(*footnote);
    layout->addStretch(1);
    return column;
}

QWidget* MainWindow::buildCompactView() {
    auto* surface = new QWidget;
    surface->setObjectName(QStringLiteral("surface"));
    auto* outer = new QVBoxLayout(surface);
    outer->setContentsMargins(15, 10, 15, 9);
    outer->setSpacing(6);
    auto* header = new QHBoxLayout;
    auto* brand = new QLabel(QStringLiteral("LUMA MONITOR"));
    brand->setObjectName(QStringLiteral("brand"));
    auto* spacer = new QWidget;
    spacer->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    auto* expand = new QToolButton;
    expand->setText(QStringLiteral("↗"));
    expand->setToolTip(QStringLiteral("Відкрити статистику"));
    connect(expand, &QToolButton::clicked, this, &MainWindow::showExpanded);
    auto* menuButton = new QToolButton;
    menuButton->setText(QStringLiteral("⋯"));
    menuButton->setToolTip(QStringLiteral("Налаштування"));
    auto* menu = new QMenu(menuButton);
    auto* startup = menu->addAction(QStringLiteral("Запускати з Windows"));
    startup->setCheckable(true);
    startup->setChecked(startup_.isEnabled());
    connect(startup, &QAction::toggled, this, [this, startup](bool enabled) {
        if (!startup_.setEnabled(enabled)) startup->setChecked(!enabled);
    });
    menu->addAction(QStringLiteral("Згорнути до індикатора"), this, &MainWindow::showMini);
    menu->addSeparator();
    menu->addAction(QStringLiteral("Вийти"), qApp, &QApplication::quit);
    menuButton->setMenu(menu);
    menuButton->setPopupMode(QToolButton::InstantPopup);
    header->addWidget(brand);
    header->addWidget(spacer);
    header->addWidget(expand);
    header->addWidget(menuButton);
    outer->addLayout(header);

    auto* row = new QHBoxLayout;
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(4);
    row->addWidget(buildMetric(QStringLiteral("ПРОЦЕСОР"), &cpuValue_, &cpuDetail_, QStringLiteral("cpuMetric")), 1);
    row->addWidget(buildMetric(QStringLiteral("ВІДЕОПАМʼЯТЬ · NVIDIA"), &vramValue_, &vramDetail_, QStringLiteral("vramMetric")), 1);
    row->addWidget(buildMetric(QStringLiteral("ОПЕРАТИВНА ПАМʼЯТЬ"), &memoryValue_, &memoryDetail_, QStringLiteral("memoryMetric")), 1);
    row->addWidget(buildMetric(QStringLiteral("КАДРИ ЗА СЕКУНДУ"), &fpsValue_, &fpsStatus_, QStringLiteral("fpsMetric")), 1);
    outer->addLayout(row);
    return surface;
}

QWidget* MainWindow::buildExpandedView() {
    auto* surface = new QWidget;
    surface->setObjectName(QStringLiteral("surface"));
    auto* outer = new QVBoxLayout(surface);
    outer->setContentsMargins(26, 20, 26, 22);
    outer->setSpacing(18);
    auto* header = new QHBoxLayout;
    auto* title = new QLabel(QStringLiteral("СИСТЕМНА СТАТИСТИКА"));
    title->setObjectName(QStringLiteral("brand"));
    auto* close = new QToolButton;
    close->setText(QStringLiteral("×"));
    close->setToolTip(QStringLiteral("Згорнути"));
    connect(close, &QToolButton::clicked, this, &MainWindow::showCompact);
    header->addWidget(title);
    header->addStretch();
    header->addWidget(close);
    outer->addLayout(header);

    auto* row = new QHBoxLayout;
    row->setSpacing(8);
    row->addWidget(buildMetric(QStringLiteral("ПРОЦЕСОР"), &expandedCpuValue_, &expandedCpuDetail_, QStringLiteral("cpuMetric")), 1);
    row->addWidget(buildMetric(QStringLiteral("ВІДЕОПАМʼЯТЬ NVIDIA"), &expandedVramValue_, &expandedVramDetail_, QStringLiteral("vramMetric")), 1);
    row->addWidget(buildMetric(QStringLiteral("ОПЕРАТИВНА ПАМʼЯТЬ"), &expandedMemoryValue_, &expandedMemoryDetail_, QStringLiteral("memoryMetric")), 1);
    row->addWidget(buildMetric(QStringLiteral("FPS"), &expandedFpsValue_, &expandedFpsStatus_, QStringLiteral("fpsMetric")), 1);
    outer->addLayout(row);
    outer->addStretch();
    auto* explanation = new QLabel(QStringLiteral("Показники оновлюються щосекунди. FPS береться з активного вікна гри."));
    explanation->setObjectName(QStringLiteral("hint"));
    outer->addWidget(explanation);
    return surface;
}

QWidget* MainWindow::buildMiniView() {
    auto* button = new QPushButton(QStringLiteral("●  LM"));
    button->setObjectName(QStringLiteral("mini"));
    button->setToolTip(QStringLiteral("Показати Luma Monitor"));
    connect(button, &QPushButton::clicked, this, &MainWindow::showCompact);
    return button;
}

void MainWindow::setLoadColor(QWidget* target, double percent) {
    const auto color = percent >= 85.0 ? QStringLiteral("#ff727c")
                      : percent >= 65.0 ? QStringLiteral("#f2c75c")
                                        : QStringLiteral("#71dfc1");
    target->setStyleSheet(QStringLiteral("QLabel#value{color:%1}").arg(color));
}

void MainWindow::refresh() {
    const auto sample = metrics_->read();
    cpuValue_->setText(QStringLiteral("%1%").arg(sample.cpuUtilityPercent, 0, 'f', 0));
    expandedCpuValue_->setText(cpuValue_->text());
    cpuDetail_->setText(QStringLiteral("Завантаження системи"));
    expandedCpuDetail_->setText(cpuDetail_->text());
    setLoadColor(cpuValue_, sample.cpuUtilityPercent);
    setLoadColor(expandedCpuValue_, sample.cpuUtilityPercent);

    memoryValue_->setText(QStringLiteral("%1 / %2 GB").arg(sample.memoryUsedGiB, 0, 'f', 1).arg(sample.memoryTotalGiB, 0, 'f', 1));
    const auto memoryPercent = sample.memoryTotalGiB > 0 ? sample.memoryUsedGiB * 100.0 / sample.memoryTotalGiB : 0.0;
    memoryDetail_->setText(QStringLiteral("ОЗУ · %1%").arg(memoryPercent, 0, 'f', 0));
    expandedMemoryValue_->setText(memoryValue_->text());
    expandedMemoryDetail_->setText(memoryDetail_->text());
    setLoadColor(memoryValue_, memoryPercent);
    setLoadColor(expandedMemoryValue_, memoryPercent);

    if (sample.nvidiaAvailable) {
        vramValue_->setText(QStringLiteral("%1 / %2 GB").arg(sample.nvidiaVramUsedGiB, 0, 'f', 1).arg(sample.nvidiaVramTotalGiB, 0, 'f', 0));
        const auto percent = sample.nvidiaVramTotalGiB > 0 ? sample.nvidiaVramUsedGiB * 100.0 / sample.nvidiaVramTotalGiB : 0.0;
        vramDetail_->setText(QStringLiteral("RTX 3060 · %1% відеопамʼяті").arg(percent, 0, 'f', 0));
        expandedVramValue_->setText(vramValue_->text());
        expandedVramDetail_->setText(vramDetail_->text());
        setLoadColor(vramValue_, percent);
        setLoadColor(expandedVramValue_, percent);
    } else {
        vramValue_->setText(QStringLiteral("Недоступно"));
        vramDetail_->setText(QStringLiteral("Лічильник Windows недоступний"));
        expandedVramValue_->setText(vramValue_->text());
        expandedVramDetail_->setText(vramDetail_->text());
    }
}

void MainWindow::updateFps(double fps, bool available) {
    fpsValue_->setText(available ? QStringLiteral("%1 FPS").arg(fps, 0, 'f', 0) : QStringLiteral("—"));
    fpsStatus_->setText(available ? QStringLiteral("Активне вікно гри") : QStringLiteral("Очікування гри"));
    expandedFpsValue_->setText(fpsValue_->text());
    expandedFpsStatus_->setText(fpsStatus_->text());
}

void MainWindow::positionAtTopCenter() {
    const auto* screen = QGuiApplication::primaryScreen();
    if (!screen) return;
    const auto area = screen->availableGeometry();
    move(area.center().x() - width() / 2, area.top() + 14);
}

void MainWindow::showExpanded() {
    pages_->setCurrentWidget(expandedPage_);
    resize(920, 330);
    positionAtTopCenter();
}

void MainWindow::showCompact() {
    pages_->setCurrentWidget(compactPage_);
    resize(680, 118);
    positionAtTopCenter();
}

void MainWindow::showMini() {
    pages_->setCurrentWidget(miniPage_);
    resize(74, 38);
    positionAtTopCenter();
}

}
