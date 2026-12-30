#include "MainWindow.h"

#include <QAction>
#include <QActionGroup>
#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QComboBox>
#include <QCloseEvent>
#include <QDateTime>
#include <QDebug>
#include <QDesktopServices>
#include <QDir>
#include <QEventLoop>
#include <QFileDialog>
#include <QFormLayout>
#include <QFrame>
#include <QGroupBox>
#include <QGridLayout>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QPushButton>
#include <QPixmap>
#include <QRegularExpression>
#include <QScreen>
#include <QScrollArea>
#include <QSpinBox>
#include <QStackedWidget>
#include <QStatusBar>
#include <QSysInfo>
#include <QSystemTrayIcon>
#include <QTreeWidget>
#include <QTimer>
#include <QToolButton>
#include <QUrl>
#include <QVBoxLayout>
#include <QWindow>

#include "../core/Protocol.h"
#include "../core/ScreenRenderer.h"
#include "../sensors/DynamicScreenController.h"
#include "../sensors/SensorProvider.h"
#include "../sensors/PresentMonFps.h"
#include "../services/AutoStart.h"
#include "../services/FirmwareService.h"
#include "../services/QrCodeGenerator.h"
#include "../services/UpdateChecker.h"
#include "../services/WebMirrorService.h"
#include "../services/WeatherFetcher.h"
#include "MetricCard.h"
#include "TemplateMarketDialog.h"
#include "HealthCheckDialog.h"
#include "HardwareInfoDialog.h"
#include "BenchmarkDialog.h"
#include "DriverCheckDialog.h"
#include "DiagnosticReportExporter.h"
#include "../transport/HidTransport.h"
#include "../transport/ITransport.h"
#include "../transport/SerialTransport.h"
#include "../transport/TcpTransport.h"
#include "ScreenPreview.h"
#include "../editor/EditorDialog.h"

namespace {
QString sensorNumber(const HardwareSnapshot &snapshot, const QString &key,
                     const QString &suffix, int decimals = 0)
{
    bool ok = false;
    const double value = snapshot.number(key, &ok);
    if (!ok) return QStringLiteral("--");
    const QString text = decimals ? QString::number(value, 'f', decimals)
                                  : QString::number(qRound64(value));
    return text + suffix;
}

QString sensorNetSpeed(const HardwareSnapshot &snapshot, const QString &key)
{
    bool ok = false;
    const double speed = snapshot.number(key, &ok);
    if (!ok) return QStringLiteral("--");
    if (speed < 100.0) return QString::number(speed, 'f', 1) + QStringLiteral(" K/s");
    if (speed < 1000.0) return QString::number(static_cast<int>(speed)) + QStringLiteral(" K/s");
    return QString::number(speed / 1024.0, 'f', 1) + QStringLiteral(" M/s");
}

QString sensorValueText(const HardwareSnapshot &snapshot, const QString &key)
{
    if (!snapshot.contains(key)) return QStringLiteral("--");
    if (key == QStringLiteral("网络上行速度") || key == QStringLiteral("网络下行速度"))
        return sensorNetSpeed(snapshot, key);
    if (key.endsWith(QStringLiteral("名称"))) return snapshot.text(key);
    if (key.endsWith(QStringLiteral("温度"))) return sensorNumber(snapshot, key, QStringLiteral(" ℃"));
    if (key.endsWith(QStringLiteral("使用率")) || key.endsWith(QStringLiteral("湿度")) ||
        key == QStringLiteral("显卡风扇转速"))
        return sensorNumber(snapshot, key, QStringLiteral(" %"));
    if (key.endsWith(QStringLiteral("频率"))) return sensorNumber(snapshot, key, QStringLiteral(" MHz"));
    if (key.endsWith(QStringLiteral("功耗"))) return sensorNumber(snapshot, key, QStringLiteral(" W"), 1);
    if (key == QStringLiteral("游戏帧率")) return sensorNumber(snapshot, key, QStringLiteral(" FPS"), 1);
    if (key.startsWith(QStringLiteral("memory.")) || key.startsWith(QStringLiteral("gpu.memory.")))
        return sensorNumber(snapshot, key, QStringLiteral(" MB"));
    return snapshot.text(key);
}

void addSensorGroup(QTreeWidget *tree, const QString &title, const QList<QPair<QString, QString> > &rows)
{
    QTreeWidgetItem *group = new QTreeWidgetItem(tree, QStringList() << title);
    QFont font = group->font(0);
    font.setBold(true);
    group->setFont(0, font);
    group->setFlags(group->flags() & ~Qt::ItemIsSelectable);
    typedef QPair<QString, QString> Row;
    foreach (const Row &row, rows) {
        QTreeWidgetItem *item = new QTreeWidgetItem(group, QStringList() << row.first << QStringLiteral("--"));
        item->setData(0, Qt::UserRole, row.second);
    }
    group->setExpanded(true);
}

void populateSensorTree(QTreeWidget *tree)
{
    typedef QPair<QString, QString> Row;
    QList<Row> rows;
    rows << Row(QStringLiteral("型号"), QStringLiteral("cpu名称"))
         << Row(QStringLiteral("占用率"), QStringLiteral("cpu使用率"))
         << Row(QStringLiteral("温度"), QStringLiteral("cpu温度"))
         << Row(QStringLiteral("频率"), QStringLiteral("cpu频率"))
         << Row(QStringLiteral("功耗"), QStringLiteral("cpu功耗"));
    addSensorGroup(tree, QStringLiteral("处理器"), rows);

    rows.clear();
    rows << Row(QStringLiteral("型号"), QStringLiteral("显卡名称"))
         << Row(QStringLiteral("占用率"), QStringLiteral("显卡使用率"))
         << Row(QStringLiteral("温度"), QStringLiteral("显卡温度"))
         << Row(QStringLiteral("频率"), QStringLiteral("显卡频率"))
         << Row(QStringLiteral("功耗"), QStringLiteral("显卡功耗"))
         << Row(QStringLiteral("风扇"), QStringLiteral("显卡风扇转速"))
         << Row(QStringLiteral("游戏帧率"), QStringLiteral("游戏帧率"))
         << Row(QStringLiteral("显存已用"), QStringLiteral("gpu.memory.used"))
         << Row(QStringLiteral("显存空闲"), QStringLiteral("gpu.memory.free"))
         << Row(QStringLiteral("显存总量"), QStringLiteral("gpu.memory.total"));
    addSensorGroup(tree, QStringLiteral("显卡"), rows);

    rows.clear();
    rows << Row(QStringLiteral("规格"), QStringLiteral("内存名称"))
         << Row(QStringLiteral("占用率"), QStringLiteral("内存使用率"))
         << Row(QStringLiteral("已用"), QStringLiteral("memory.used"))
         << Row(QStringLiteral("总量"), QStringLiteral("memory.total"))
         << Row(QStringLiteral("频率"), QStringLiteral("内存频率"));
    addSensorGroup(tree, QStringLiteral("内存"), rows);

    rows.clear();
    rows << Row(QStringLiteral("上传速度"), QStringLiteral("网络上行速度"))
         << Row(QStringLiteral("下载速度"), QStringLiteral("网络下行速度"));
    addSensorGroup(tree, QStringLiteral("网络"), rows);
}

QWidget *createPageHeader(const QString &eyebrow, const QString &title,
                          const QString &subtitle, QWidget *parent)
{
    QWidget *header = new QWidget(parent);
    QVBoxLayout *layout = new QVBoxLayout(header);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(2);
    QLabel *eyebrowLabel = new QLabel(eyebrow, header);
    eyebrowLabel->setObjectName(QStringLiteral("sectionEyebrow"));
    QLabel *titleLabel = new QLabel(title, header);
    titleLabel->setObjectName(QStringLiteral("pageTitle"));
    QLabel *subtitleLabel = new QLabel(subtitle, header);
    subtitleLabel->setObjectName(QStringLiteral("pageSubtitle"));
    subtitleLabel->setWordWrap(true);
    layout->addWidget(eyebrowLabel);
    layout->addWidget(titleLabel);
    layout->addWidget(subtitleLabel);
    return header;
}

void setMetricValue(MetricCard *card, const HardwareSnapshot &snapshot,
                    const QString &key, const QString &unit,
                    const QString &detail, int decimals = 0)
{
    bool ok = false;
    const double value = snapshot.number(key, &ok);
    const QString text = !ok ? QStringLiteral("--")
        : decimals ? QString::number(value, 'f', decimals)
                   : QString::number(qRound64(value));
    card->setMetric(text, ok ? unit : QString(), detail);
}
}

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent), m_transport(0), m_sendQueue(new SendQueue(this)),
      m_sensorProvider(0), m_dynamicController(0), m_firmwareService(new FirmwareService(this)),
      m_trayIcon(0), m_pages(0), m_sensorTable(0), m_sensorStatus(0),
      m_cpuCard(0), m_gpuCard(0), m_memoryCard(0), m_fpsCard(0), m_preview(0),
      m_previewLayout(0), m_realPreview(0), m_templateList(0), m_transportType(0), m_portList(0),
      m_width(0), m_height(0), m_brightness(0), m_weatherKey(0), m_city(0),
      m_resolution(0), m_rotation(0), m_firmwareFont(0),
      m_webEnabled(0), m_webPort(0), m_wifiPort(0), m_wifiHint(0),
      m_webUrl(0), m_qrCode(0), m_aboutPcInfo(0),
      m_webMirror(new WebMirrorService(this)),
      m_systemTray(0), m_autoStart(0), m_deviceStatus(0), m_syncButton(0), m_connectButton(0),
      m_updateChecker(0), m_updateStatus(0), m_updateManual(false), m_updateBusy(false),
      m_previewTimer(0), m_animTimer(0), m_animationFrame(0),
      m_templatePollTimer(0),
      m_quitting(false), m_shutdown(false), m_trayNoticeShown(false)
{
    QString settingsError;
    if (!m_settings.load(AppSettings::defaultFilePath(), &settingsError))
        QMessageBox::warning(this, QStringLiteral("设置"), settingsError);
    m_document = TemplateDocument::createDefault();

    setWindowTitle(QStringLiteral("CleverMonitor Qt 2.0"));
    resize(1180, 760);
    setMinimumSize(900, 600);

    QWidget *central = new QWidget(this);
    central->setObjectName(QStringLiteral("centralWorkspace"));
    QVBoxLayout *mainLayout = new QVBoxLayout(central);
    mainLayout->setContentsMargins(18, 16, 18, 10);
    mainLayout->setSpacing(14);

    m_pages = new QStackedWidget(central);
    m_pages->addWidget(createSensorPage());
    m_pages->addWidget(createScreenPage());
    m_pages->addWidget(createPreferencesPage());
    m_pages->addWidget(createAboutPage());
    m_pages->addWidget(createFaqPage());

    QFrame *brandBar = new QFrame(central);
    brandBar->setObjectName(QStringLiteral("brandBar"));
    QHBoxLayout *brandLayout = new QHBoxLayout(brandBar);
    brandLayout->setContentsMargins(16, 10, 14, 10);
    brandLayout->setSpacing(12);
    QLabel *logo = new QLabel(brandBar);
    logo->setPixmap(QPixmap(QStringLiteral(":/images/logo.png")).scaled(
        40, 40, Qt::KeepAspectRatio, Qt::SmoothTransformation));
    logo->setFixedSize(42, 42);
    logo->setAlignment(Qt::AlignCenter);
    brandLayout->addWidget(logo);

    QVBoxLayout *brandText = new QVBoxLayout();
    brandText->setSpacing(0);
    QLabel *brandTitle = new QLabel(QStringLiteral("CLEVER MONITOR"), brandBar);
    brandTitle->setObjectName(QStringLiteral("brandTitle"));
    QLabel *brandSubtitle = new QLabel(QStringLiteral("SYSTEM CONSOLE  /  QT 2.0"), brandBar);
    brandSubtitle->setObjectName(QStringLiteral("brandSubtitle"));
    brandText->addWidget(brandTitle);
    brandText->addWidget(brandSubtitle);
    brandLayout->addLayout(brandText);
    brandLayout->addSpacing(18);

    QActionGroup *navigation = new QActionGroup(this);
    navigation->setExclusive(true);
    const QStringList pageNames = QStringList() << QStringLiteral("传感器") << QStringLiteral("副屏配置")
        << QStringLiteral("首选项") << QStringLiteral("说明") << QStringLiteral("常见问题");
    for (int i = 0; i < pageNames.size(); ++i) {
        QAction *action = new QAction(pageNames.at(i), brandBar);
        action->setCheckable(true);
        navigation->addAction(action);
        QToolButton *button = new QToolButton(brandBar);
        button->setObjectName(QStringLiteral("navButton"));
        button->setDefaultAction(action);
        button->setToolButtonStyle(Qt::ToolButtonTextOnly);
        button->setCursor(Qt::PointingHandCursor);
        button->setSizePolicy(QSizePolicy::Minimum, QSizePolicy::Preferred);
        brandLayout->addWidget(button);
        connect(action, &QAction::triggered, this, [this, i]() {
            m_pages->setCurrentIndex(i);
            if (i == 1) refreshPreview();
        });
    }
    brandLayout->addStretch();
    m_deviceStatus = new QLabel(QStringLiteral("设备未连接"), brandBar);
    m_deviceStatus->setObjectName(QStringLiteral("deviceStatus"));
    brandLayout->addWidget(m_deviceStatus);

    mainLayout->addWidget(brandBar);
    mainLayout->addWidget(m_pages, 1);
    setCentralWidget(central);
    navigation->actions().at(1)->setChecked(true);
    m_pages->setCurrentIndex(1);

    // 硬件工具菜单（体检/参数/评测/驱动）
    {
        QMenu *toolsMenu = menuBar()->addMenu(QStringLiteral("硬件工具"));
        QAction *healthAct = toolsMenu->addAction(QStringLiteral("硬件体检"));
        QAction *infoAct = toolsMenu->addAction(QStringLiteral("硬件参数"));
        QAction *benchAct = toolsMenu->addAction(QStringLiteral("硬件评测"));
        QAction *driverAct = toolsMenu->addAction(QStringLiteral("驱动检测"));
        toolsMenu->addSeparator();
        QAction *diagAct = toolsMenu->addAction(QStringLiteral("导出诊断报告（传感器异常时使用）"));
        connect(healthAct, &QAction::triggered, this, [this]() {
            HealthCheckDialog dlg(m_snapshot, this);
            dlg.exec();
        });
        connect(infoAct, &QAction::triggered, this, [this]() {
            HardwareInfoDialog dlg(m_snapshot, this);
            dlg.exec();
        });
        connect(benchAct, &QAction::triggered, this, [this]() {
            BenchmarkDialog dlg(this);
            dlg.exec();
        });
        connect(driverAct, &QAction::triggered, this, [this]() {
            DriverCheckDialog dlg(this);
            dlg.exec();
        });
        connect(diagAct, &QAction::triggered, this, [this]() {
            const QString defaultPath = QDir::home().absoluteFilePath(
                QStringLiteral("CleverMonitor诊断报告_%1.txt")
                    .arg(QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd_HHmmss"))));
            const QString path = QFileDialog::getSaveFileName(this,
                QStringLiteral("导出诊断报告"), defaultPath,
                QStringLiteral("文本文件 (*.txt)"));
            if (path.isEmpty()) return;
            statusBar()->showMessage(QStringLiteral("正在采集系统信息，请稍候…"));
            QApplication::processEvents();
            const QString saved = DiagnosticReportExporter::exportToFile(m_snapshot, path);
            if (saved.isEmpty()) {
                QMessageBox::warning(this, QStringLiteral("导出失败"),
                    QStringLiteral("无法写入文件：%1").arg(path));
                statusBar()->showMessage(QStringLiteral("导出失败"));
            } else {
                QMessageBox::information(this, QStringLiteral("导出完成"),
                    QStringLiteral("诊断报告已保存到：\n%1\n\n请把此文件随反馈一起发送。").arg(saved));
                statusBar()->showMessage(QStringLiteral("诊断报告已导出：%1").arg(saved));
            }
        });
    }

    statusBar()->setSizeGripEnabled(false);
    statusBar()->showMessage(QStringLiteral("就绪"));
    connect(m_sendQueue, &SendQueue::finished, this, &MainWindow::sendingFinished);
    connect(m_sendQueue, &SendQueue::progress, this, [this](int remaining) {
        statusBar()->showMessage(remaining ? QStringLiteral("正在发送，剩余 %1 包").arg(remaining) : QStringLiteral("发送完成"));
    });
    connect(m_firmwareService, &FirmwareService::statusChanged, this, [this](const QString &status) {
        statusBar()->showMessage(status);
    });
    connect(m_firmwareService, &FirmwareService::finished, this, &MainWindow::firmwareFinished);

    m_dynamicController = new DynamicScreenController(m_sendQueue, this);
    m_sensorProvider = SensorProvider::create(this);
    m_sensorStatus->setText(m_sensorProvider->description());
    connect(m_webMirror, &WebMirrorService::imageRequested, this, [this]() {
        if (m_webMirror->isRunning())
            m_webMirror->setImage(ScreenRenderer::renderWeb(m_document, m_snapshot));
    });
    connect(m_sensorProvider, &SensorProvider::updated, this, [this](const HardwareSnapshot &snapshot) {
        m_snapshot = snapshot;
        // 天气数据是独立获取的，不来自 SensorProvider，需要手动合并回来
        m_snapshot.merge(m_weatherSnapshot);
        updateSensorTable();
        updateMetricCards();
        updateAboutInfo();
        if (m_realPreview->isChecked() && isVisible() && !isMinimized() && m_pages->currentIndex() == 1)
            refreshPreview();
        if (m_webMirror->isRunning() && m_webMirror->hasClients())
            m_webMirror->setImage(ScreenRenderer::renderWeb(m_document, m_snapshot));
        if (!m_firmwareService->isRunning())
            m_dynamicController->update(m_document, m_snapshot);
    });
    connect(m_sensorProvider, &SensorProvider::statusChanged, m_sensorStatus, &QLabel::setText);
    // 缺少 .NET Framework 等运行依赖时，主动给出下载入口，避免用户只看到 SensorBridge 弹窗
    connect(m_sensorProvider, &SensorProvider::dependencyMissing, this,
            [this](const QString &detail, const QString &downloadUrl) {
        QMessageBox box(this);
        box.setWindowTitle(QStringLiteral("缺少运行依赖"));
        box.setIcon(QMessageBox::Warning);
        box.setText(detail);
        box.setInformativeText(QStringLiteral("是否现在前往 Microsoft 官网下载并安装？安装完成后重启本程序即可。"));
        QPushButton *downloadButton = box.addButton(QStringLiteral("前往下载"), QMessageBox::AcceptRole);
        box.addButton(QStringLiteral("稍后再说"), QMessageBox::RejectRole);
        box.exec();
        if (box.clickedButton() == downloadButton && !downloadUrl.isEmpty())
            QDesktopServices::openUrl(QUrl(downloadUrl));
    });

    scanTemplates();
    const int lastTemplateIndex = m_templateList->findData(
        m_settings.value(QStringLiteral("lastTemplate")).toString());
    if (lastTemplateIndex >= 0) m_templateList->setCurrentIndex(lastTemplateIndex);
    if (m_templateList->count() > 0)
        loadSelectedTemplate();
    else
        refreshPreview();
    updateSensorTable();
    refreshPorts();

    m_previewTimer = new QTimer(this);
    m_previewTimer->setInterval(1000);
    connect(m_previewTimer, &QTimer::timeout, this, [this]() {
        if (!isVisible() || isMinimized() || m_pages->currentIndex() != 1 || m_realPreview->isChecked()) return;
        refreshPreview();
    });
    m_previewTimer->start();

    // 图片集合（动画组件）按各自间隔推进帧，使实时预览和网页镜像同步动起来。
    m_animationFrame = 0;
    m_animTimer = new QTimer(this);
    m_animTimer->setTimerType(Qt::PreciseTimer);
    connect(m_animTimer, &QTimer::timeout, this, [this]() {
        ++m_animationFrame;
        if (isVisible() && !isMinimized() && m_pages->currentIndex() == 1)
            refreshPreview();
        if (!m_webMirror->isRunning() || !m_webMirror->hasClients()) return;
        // 动画由网页端本地播放，画面只需低频刷新时间/数据。
        if (m_webMirror->hasAnimation() && m_webClock.isValid() && m_webClock.elapsed() < 1000)
            return;
        m_webMirror->setImage(ScreenRenderer::renderWeb(m_document, m_snapshot));
        m_webClock.start();
    });
    updateAnimationTimer();
    m_sensorProvider->start();

    // ===== 启动时自动获取天气数据（若已填写 Token）=====
    {
        const QString provider = m_settings.value(QStringLiteral("weatherProvider"), QStringLiteral("caiyun")).toString();
        QString key, location;
        if (provider == QStringLiteral("caiyun")) {
            key = m_settings.value(QStringLiteral("caiyunKey")).toString().trimmed();
            location = m_settings.value(QStringLiteral("caiyunLocation")).toString().trimmed();
            if (location.isEmpty())
                location = m_settings.value(QStringLiteral("cityName")).toString().trimmed();
        } else {
            key = m_settings.value(QStringLiteral("weatherKey")).toString().trimmed();
            location = m_settings.value(QStringLiteral("cityName")).toString().trimmed();
        }
        if (!key.isEmpty() && !location.isEmpty()) {
            WeatherFetcher *fetcher = new WeatherFetcher();
            connect(fetcher, &WeatherFetcher::succeeded, this,
                    [this, fetcher, location](double temp, const QString &sky, double humidity, const QString &) {
                // 写入独立的天气快照，避免被 SensorProvider 的更新覆盖
                m_weatherSnapshot.set(QStringLiteral("城市温度"), temp);
                m_weatherSnapshot.set(QStringLiteral("天气情况"), sky);
                m_weatherSnapshot.set(QStringLiteral("城市名称"), location);
                if (humidity >= 0)
                    m_weatherSnapshot.set(QStringLiteral("城市湿度"), humidity * 100.0);
                // 合并到当前 snapshot 并刷新预览
                m_snapshot.merge(m_weatherSnapshot);
                refreshPreview();
                if (m_webMirror->isRunning() && m_webMirror->hasClients())
                    m_webMirror->setImage(ScreenRenderer::renderWeb(m_document, m_snapshot));
                fetcher->deleteLater();
            });
            connect(fetcher, &WeatherFetcher::failed, this,
                    [this, fetcher](const QString &) {
                // 启动时静默失败，不打扰用户
                fetcher->deleteLater();
            });
            fetcher->fetch(provider, key, location);
        }
    }

    updateWebMirror();
    if (m_systemTray->isChecked()) {
        if (QSystemTrayIcon::isSystemTrayAvailable())
            setTrayEnabled(true);
        else
            m_systemTray->setChecked(false);
    }

    m_updateChecker = new UpdateChecker(this);
    connect(m_updateChecker, &UpdateChecker::finished, this,
            [this](bool ok, const QString &version, const QString &downloadUrl,
                   const QString &notes, const QString &error) {
        m_updateBusy = false;
        const QString current = QCoreApplication::applicationVersion();
        if (!ok) {
            if (m_updateManual && m_updateStatus)
                m_updateStatus->setText(QStringLiteral("检查更新失败：%1").arg(error));
            else
                qWarning().noquote() << QStringLiteral("自动检查更新失败：%1").arg(error);
            return;
        }
        if (UpdateChecker::compareVersions(current, version) >= 0) {
            if (m_updateStatus)
                m_updateStatus->setText(QStringLiteral("当前已是最新版本（%1）").arg(current));
            return;
        }
        if (m_updateStatus)
            m_updateStatus->setText(QStringLiteral("发现新版本 %1（当前 %2）").arg(version, current));
        if (!m_updateManual &&
            m_settings.value(QStringLiteral("skippedVersion")).toString() == version)
            return;
        promptUpdate(version, downloadUrl, notes);
    });
    QTimer::singleShot(2000, this, &MainWindow::autoCheckUpdates);
}

MainWindow::~MainWindow()
{
    shutdown();
}

QWidget *MainWindow::createSensorPage()
{
    QWidget *page = new QWidget(this);
    QVBoxLayout *layout = new QVBoxLayout(page);
    layout->setContentsMargins(4, 2, 4, 2);
    layout->setSpacing(12);
    layout->addWidget(createPageHeader(QStringLiteral("TELEMETRY  /  01"),
        QStringLiteral("硬件传感器"),
        QStringLiteral("实时掌握处理器、显卡、内存与游戏性能，所有数据均来自本机采集。"), page));

    QHBoxLayout *cards = new QHBoxLayout();
    cards->setSpacing(12);
    m_cpuCard = new MetricCard(QStringLiteral("CPU"), QStringLiteral("处理器"), QColor(QStringLiteral("#22D3EE")), page);
    m_gpuCard = new MetricCard(QStringLiteral("GPU"), QStringLiteral("显卡"), QColor(QStringLiteral("#A78BFA")), page);
    m_memoryCard = new MetricCard(QStringLiteral("MEM"), QStringLiteral("内存"), QColor(QStringLiteral("#67E8F9")), page);
    m_fpsCard = new MetricCard(QStringLiteral("FPS"), QStringLiteral("游戏性能"), QColor(QStringLiteral("#C4B5FD")), page);
    cards->addWidget(m_cpuCard);
    cards->addWidget(m_gpuCard);
    cards->addWidget(m_memoryCard);
    cards->addWidget(m_fpsCard);
    layout->addLayout(cards);

    QGroupBox *detailBox = new QGroupBox(QStringLiteral("详细传感器"), page);
    QVBoxLayout *detailLayout = new QVBoxLayout(detailBox);
    detailLayout->setContentsMargins(10, 12, 10, 10);
    m_sensorTable = new QTreeWidget(detailBox);
    m_sensorTable->setColumnCount(2);
    m_sensorTable->setHeaderLabels(QStringList() << QStringLiteral("项目") << QStringLiteral("当前值"));
    m_sensorTable->header()->setStretchLastSection(true);
    m_sensorTable->header()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    m_sensorTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_sensorTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_sensorTable->setAlternatingRowColors(true);
    m_sensorTable->setIndentation(18);
    populateSensorTree(m_sensorTable);
    detailLayout->addWidget(m_sensorTable);
    layout->addWidget(detailBox, 1);

    QHBoxLayout *footer = new QHBoxLayout();
    QPushButton *reset = new QPushButton(QStringLiteral("重置最值"), page);
    reset->setToolTip(QStringLiteral("清除 CPU/GPU 历史最值，并从当前值重新统计"));
    connect(reset, &QPushButton::clicked, this, [this]() {
        if (m_sensorProvider) m_sensorProvider->resetExtrema();
    });
    m_sensorStatus = new QLabel(page);
    m_sensorStatus->setObjectName(QStringLiteral("sensorStatus"));
    m_sensorStatus->setWordWrap(true);
    footer->addWidget(reset);
    footer->addWidget(m_sensorStatus, 1);
    layout->addLayout(footer);
    updateMetricCards();
    return page;
}

QWidget *MainWindow::createScreenPage()
{
    QWidget *page = new QWidget(this);
    QVBoxLayout *outer = new QVBoxLayout(page);
    outer->setContentsMargins(4, 2, 4, 2);
    outer->setSpacing(12);
    outer->addWidget(createPageHeader(QStringLiteral("DISPLAY LINK  /  02"),
        QStringLiteral("副屏配置"),
        QStringLiteral("设计模板、预览画面并管理设备连接，让硬件状态延伸到你的第二块屏幕。"), page));

    QScrollArea *scroll = new QScrollArea(page);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    QWidget *workspace = new QWidget(scroll);
    QHBoxLayout *content = new QHBoxLayout(workspace);
    content->setContentsMargins(0, 4, 8, 4);
    content->setSpacing(14);

    QWidget *leftColumn = new QWidget(workspace);
    QVBoxLayout *leftLayout = new QVBoxLayout(leftColumn);
    leftLayout->setContentsMargins(0, 0, 0, 0);
    leftLayout->setSpacing(12);
    QGroupBox *previewBox = new QGroupBox(QStringLiteral("副屏预览"), leftColumn);
    QVBoxLayout *previewLayout = new QVBoxLayout(previewBox);
    m_previewLayout = previewLayout;
    m_preview = new ScreenPreview(previewBox);
    m_preview->setObjectName(QStringLiteral("screenPreview"));
    previewLayout->addWidget(m_preview, 1);
    QHBoxLayout *previewFooter = new QHBoxLayout();
    QLabel *previewMeta = new QLabel(previewBox);
    previewMeta->setProperty("secondary", true);
    previewMeta->setAlignment(Qt::AlignCenter);
    previewFooter->addWidget(previewMeta, 1);
    QPushButton *fullScreenButton = new QPushButton(QStringLiteral("全屏显示"), previewBox);
    fullScreenButton->setToolTip(QStringLiteral("将实时预览全屏显示，按 ESC 退出全屏"));
    previewFooter->addWidget(fullScreenButton);
    m_realPreview = new QCheckBox(QStringLiteral("实时预览"), previewBox);
    m_realPreview->setObjectName(QStringLiteral("realPreviewCheck"));
    m_realPreview->setChecked(true);
    previewFooter->addWidget(m_realPreview);
    previewLayout->addLayout(previewFooter);
    connect(m_realPreview, &QCheckBox::toggled, this, &MainWindow::refreshPreview);
    connect(fullScreenButton, &QPushButton::clicked, this, &MainWindow::enterPreviewFullScreen);
    connect(m_preview, &ScreenPreview::exitFullScreenRequested, this, &MainWindow::exitPreviewFullScreen);
    leftLayout->addWidget(previewBox, 1);

    QGroupBox *templateBox = new QGroupBox(QStringLiteral("模板工作台"), leftColumn);
    QGridLayout *templateLayout = new QGridLayout(templateBox);
    templateLayout->setHorizontalSpacing(8);
    templateLayout->setVerticalSpacing(8);
    m_templateList = new QComboBox(templateBox);
    templateLayout->addWidget(m_templateList, 0, 0, 1, 2);
    QPushButton *saveButton = new QPushButton(QStringLiteral("保存"), templateBox);
    QPushButton *newButton = new QPushButton(QStringLiteral("新建"), templateBox);
    QPushButton *deleteButton = new QPushButton(QStringLiteral("删除"), templateBox);
    QPushButton *editButton = new QPushButton(QStringLiteral("编辑组件"), templateBox);
    QPushButton *marketButton = new QPushButton(QStringLiteral("模板中心"), templateBox);
    editButton->setProperty("accent", true);
    deleteButton->setProperty("danger", true);
    templateLayout->addWidget(editButton, 1, 0, 1, 2);
    templateLayout->addWidget(saveButton, 2, 0);
    templateLayout->addWidget(newButton, 2, 1);
    templateLayout->addWidget(deleteButton, 3, 0);
    templateLayout->addWidget(marketButton, 3, 1);
    leftLayout->addWidget(templateBox);
    content->addWidget(leftColumn, 1);

    QWidget *rightColumn = new QWidget(workspace);
    rightColumn->setMinimumWidth(330);
    rightColumn->setMaximumWidth(390);
    QVBoxLayout *controls = new QVBoxLayout(rightColumn);
    controls->setContentsMargins(0, 0, 0, 0);
    controls->setSpacing(12);

    QGroupBox *screenBox = new QGroupBox(QStringLiteral("副屏参数"), rightColumn);
    QFormLayout *screenForm = new QFormLayout(screenBox);
    screenForm->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    screenForm->setVerticalSpacing(9);
    m_resolution = new QComboBox(screenBox);
    fillResolutionList();
    screenForm->addRow(QStringLiteral("副屏分辨率"), m_resolution);
    m_width = new QSpinBox(screenBox);
    m_height = new QSpinBox(screenBox);
    m_width->setRange(16, 3840);
    m_height->setRange(16, 2160);
    m_width->setValue(m_settings.screenSize().width());
    m_height->setValue(m_settings.screenSize().height());
    screenForm->addRow(QStringLiteral("宽度"), m_width);
    screenForm->addRow(QStringLiteral("高度"), m_height);
    QPushButton *saveResolutionButton = new QPushButton(QStringLiteral("保存当前分辨率"), screenBox);
    saveResolutionButton->setToolTip(QStringLiteral("把当前自定义宽高保存为下拉框中的常用分辨率"));
    screenForm->addRow(saveResolutionButton);
    int resolutionIndex = m_resolution->count() - 1;
    for (int i = 0; i + 1 < m_resolution->count(); ++i) {
        if (m_resolution->itemData(i).toSize() == m_settings.screenSize()) {
            resolutionIndex = i;
            break;
        }
    }
    m_resolution->setCurrentIndex(resolutionIndex);
    m_width->setEnabled(resolutionIndex == m_resolution->count() - 1);
    m_height->setEnabled(resolutionIndex == m_resolution->count() - 1);
    saveResolutionButton->setEnabled(resolutionIndex == m_resolution->count() - 1);
    m_brightness = new QSpinBox(screenBox);
    m_brightness->setRange(0, 100);
    m_brightness->setValue(m_settings.value(QStringLiteral("brightness"), 80).toInt());
    screenForm->addRow(QStringLiteral("亮度 %"), m_brightness);
    m_rotation = new QComboBox(screenBox);
    const int rotationValues[] = {0, 90, 180, 270};
    for (int i = 0; i < 4; ++i)
        m_rotation->addItem(QString::number(rotationValues[i]) + QStringLiteral("°"), rotationValues[i]);
    const int rotation = m_settings.value(QStringLiteral("rotation"), 0).toInt();
    m_rotation->setCurrentIndex(qMax(0, m_rotation->findData(rotation)));
    screenForm->addRow(QStringLiteral("旋转角度"), m_rotation);
    m_firmwareFont = new QComboBox(screenBox);
    m_firmwareFont->addItem(QStringLiteral("默认中文"));
    m_firmwareFont->addItem(QStringLiteral("Orbitron"));
    m_firmwareFont->addItem(QStringLiteral("Roboto"));
    m_firmwareFont->addItem(QStringLiteral("Satisfy"));
    m_firmwareFont->setCurrentIndex(qBound(0, m_settings.value(QStringLiteral("firmwareFont"), 0).toInt(), 3));
    m_firmwareFont->setToolTip(QStringLiteral("英文字体用于下位机启动和状态提示"));
    screenForm->addRow(QStringLiteral("状态字体"), m_firmwareFont);
    controls->addWidget(screenBox);

    QGroupBox *transportBox = new QGroupBox(QStringLiteral("通信与连接"), rightColumn);
    QFormLayout *transportForm = new QFormLayout(transportBox);
    transportForm->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    transportForm->setVerticalSpacing(9);
    m_transportType = new QComboBox(transportBox);
    m_transportType->addItem(QStringLiteral("串口"), QStringLiteral("serial"));
    m_transportType->addItem(QStringLiteral("USB-HID"), QStringLiteral("usb-hid"));
    m_transportType->addItem(QStringLiteral("WiFi（网络）"), QStringLiteral("wifi"));
    const QString savedTransport = m_settings.value(QStringLiteral("transport"), QStringLiteral("serial")).toString();
    const int transportIndex = m_transportType->findData(savedTransport);
    m_transportType->setCurrentIndex(transportIndex >= 0 ? transportIndex : 0);
    transportForm->addRow(QStringLiteral("通信协议"), m_transportType);

    // 协议配置区：用 QStackedWidget 承载三种协议的界面。
    // 切换时整页替换，串口/WiFi 控件互不残留，且高度固定、界面不跳动。
    QStackedWidget *transportStack = new QStackedWidget(transportBox);

    // --- 串口页 ---
    QWidget *serialPage = new QWidget(transportStack);
    QFormLayout *serialForm = new QFormLayout(serialPage);
    serialForm->setContentsMargins(0, 0, 0, 0);
    serialForm->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    serialForm->setVerticalSpacing(9);
    QWidget *serialRow = new QWidget(serialPage);
    QHBoxLayout *serialLayout = new QHBoxLayout(serialRow);
    serialLayout->setContentsMargins(0, 0, 0, 0);
    m_portList = new QComboBox(serialRow);
    m_portList->setEditable(true);
    if (m_portList->lineEdit()) {
        connect(m_portList->lineEdit(), &QLineEdit::editingFinished, this, [this]() {
            m_settings.setValue(QStringLiteral("serialPort"), m_portList->currentText().trimmed());
            m_settings.save();
        });
    }
    QPushButton *refresh = new QPushButton(QStringLiteral("刷新"), serialRow);
    serialLayout->addWidget(m_portList, 1);
    serialLayout->addWidget(refresh);
    serialForm->addRow(QStringLiteral("串口"), serialRow);
    transportStack->addWidget(serialPage);              // index 0 = serial

    // --- USB-HID 页（即插即用，无需配置）---
    QWidget *hidPage = new QWidget(transportStack);
    QVBoxLayout *hidLayout = new QVBoxLayout(hidPage);
    hidLayout->setContentsMargins(0, 0, 0, 0);
    QLabel *hidHint = new QLabel(QStringLiteral("USB-HID 即插即用，无需配置串口或端口"), hidPage);
    hidHint->setStyleSheet(QStringLiteral("color: palette(mid); font-size: 11px;"));
    hidLayout->addWidget(hidHint);
    hidLayout->addStretch();
    transportStack->addWidget(hidPage);                 // index 1 = usb-hid

    // --- WiFi 页 ---
    QWidget *wifiPage = new QWidget(transportStack);
    QFormLayout *wifiForm = new QFormLayout(wifiPage);
    wifiForm->setContentsMargins(0, 0, 0, 0);
    wifiForm->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    wifiForm->setVerticalSpacing(9);
    QWidget *wifiRow = new QWidget(wifiPage);
    QVBoxLayout *wifiLayout = new QVBoxLayout(wifiRow);
    wifiLayout->setContentsMargins(0, 0, 0, 0);
    wifiLayout->setSpacing(2);
    QHBoxLayout *wifiPortRow = new QHBoxLayout();
    m_wifiPort = new QSpinBox(wifiRow);
    m_wifiPort->setRange(1, 65535);
    m_wifiPort->setValue(m_settings.value(QStringLiteral("wifiPort"), 9123).toInt());
    connect(m_wifiPort, static_cast<void (QSpinBox::*)(int)>(&QSpinBox::valueChanged), this, [this](int value) {
        m_settings.setValue(QStringLiteral("wifiPort"), value);
        m_settings.save();
    });
    wifiPortRow->addWidget(m_wifiPort);
    wifiPortRow->addStretch();
    wifiLayout->addLayout(wifiPortRow);
    m_wifiHint = new QLabel(wifiRow);
    m_wifiHint->setStyleSheet(QStringLiteral("color: palette(mid); font-size: 11px;"));
    m_wifiHint->setText(QStringLiteral("ESP32 通过 WiFi 连接 PC 的此端口获取屏幕数据"));
    wifiLayout->addWidget(m_wifiHint);
    wifiForm->addRow(QStringLiteral("WiFi 端口"), wifiRow);
    transportStack->addWidget(wifiPage);                // index 2 = wifi

    transportForm->addRow(transportStack);

    // 固定为三页中的最大高度，切换协议时整行高度不变、下方控件不跳动
    int stackHeight = 0;
    for (int i = 0; i < transportStack->count(); ++i) {
        stackHeight = qMax(stackHeight, transportStack->widget(i)->sizeHint().height());
    }
    transportStack->setFixedHeight(stackHeight);

    // 按已保存的协议选中初始页
    int initialPage = 0;
    if (savedTransport == QStringLiteral("usb-hid")) initialPage = 1;
    else if (savedTransport == QStringLiteral("wifi")) initialPage = 2;
    transportStack->setCurrentIndex(initialPage);

    m_connectButton = new QPushButton(QStringLiteral("连接设备"), transportBox);
    m_connectButton->setProperty("accent", true);
    transportForm->addRow(m_connectButton);
    controls->addWidget(transportBox);

    QGroupBox *actionsBox = new QGroupBox(QStringLiteral("设备与固件"), rightColumn);
    QGridLayout *actionsLayout = new QGridLayout(actionsBox);
    actionsLayout->setSpacing(8);
    QPushButton *queryButton = new QPushButton(QStringLiteral("读取下位机分辨率"), actionsBox);
    m_syncButton = new QPushButton(QStringLiteral("同步静态画面"), actionsBox);
    m_syncButton->setProperty("accent", true);
    QPushButton *firmwareButton = new QPushButton(QStringLiteral("UF2 固件升级"), actionsBox);
    actionsLayout->addWidget(queryButton, 0, 0);
    actionsLayout->addWidget(m_syncButton, 0, 1);
    actionsLayout->addWidget(firmwareButton, 1, 0, 1, 2);
    controls->addWidget(actionsBox);
    controls->addStretch();
    content->addWidget(rightColumn);
    scroll->setWidget(workspace);
    outer->addWidget(scroll, 1);

    const auto updatePreviewMeta = [this, previewMeta]() {
        previewMeta->setText(QStringLiteral("%1 × %2   /   ROTATE %3°")
            .arg(m_width->value()).arg(m_height->value()).arg(m_rotation->currentData().toInt()));
    };
    updatePreviewMeta();
    connect(m_templateList, static_cast<void (QComboBox::*)(int)>(&QComboBox::activated),
            this, &MainWindow::loadSelectedTemplate);
    connect(editButton, &QPushButton::clicked, this, &MainWindow::openEditor);
    connect(saveButton, &QPushButton::clicked, this, &MainWindow::saveTemplate);
    connect(newButton, &QPushButton::clicked, this, &MainWindow::newTemplate);
    connect(deleteButton, &QPushButton::clicked, this, &MainWindow::deleteTemplate);
    connect(marketButton, &QPushButton::clicked, this, &MainWindow::openTemplateMarket);
    connect(m_connectButton, &QPushButton::clicked, this, &MainWindow::connectDevice);
    connect(queryButton, &QPushButton::clicked, this, &MainWindow::queryDeviceInfo);
    connect(m_syncButton, &QPushButton::clicked, this, &MainWindow::syncBackground);
    connect(firmwareButton, &QPushButton::clicked, this, &MainWindow::upgradeFirmware);
    connect(refresh, &QPushButton::clicked, this, &MainWindow::refreshPorts);
    connect(m_resolution, static_cast<void (QComboBox::*)(int)>(&QComboBox::activated), this, [this, saveResolutionButton](int index) {
        const QSize size = m_resolution->itemData(index).toSize();
        const bool custom = !size.isValid();
        m_width->setEnabled(custom);
        m_height->setEnabled(custom);
        saveResolutionButton->setEnabled(custom);
        if (!custom) {
            m_width->setValue(size.width());
            m_height->setValue(size.height());
        }
        scanTemplates();
        persistScreenSettings();
    });
    connect(saveResolutionButton, &QPushButton::clicked, this, [this, saveResolutionButton]() {
        const QSize size(m_width->value(), m_height->value());
        QStringList tokens = m_settings.value(QStringLiteral("customResolutions")).toString()
            .split(QLatin1Char(','), Qt::SkipEmptyParts);
        const QString token = QStringLiteral("%1x%2").arg(size.width()).arg(size.height());
        if (tokens.contains(token)) {
            setStatus(QStringLiteral("分辨率 %1×%2 已保存").arg(size.width()).arg(size.height()));
            return;
        }
        tokens.append(token);
        while (tokens.size() > 8) tokens.removeFirst();
        m_settings.setValue(QStringLiteral("customResolutions"), tokens.join(QLatin1Char(',')));
        m_settings.save();
        fillResolutionList();
        m_resolution->setCurrentIndex(m_resolution->count() - 1);
        m_width->setEnabled(true);
        m_height->setEnabled(true);
        saveResolutionButton->setEnabled(true);
        setStatus(QStringLiteral("已保存自定义分辨率 %1×%2").arg(size.width()).arg(size.height()));
    });
    connect(m_rotation, static_cast<void (QComboBox::*)(int)>(&QComboBox::activated), this, [this](int index) {
        const int degrees = m_rotation->itemData(index).toInt();
        m_settings.setValue(QStringLiteral("rotation"), degrees);
        m_settings.save();
        if (m_transport && m_transport->isOpen())
            m_sendQueue->enqueue(Protocol::encodeRotation(degrees), true, QStringLiteral("control"), true);
    });
    connect(m_firmwareFont, static_cast<void (QComboBox::*)(int)>(&QComboBox::activated), this, [this](int index) {
        m_settings.setValue(QStringLiteral("firmwareFont"), index);
        m_settings.save();
        if (m_transport && m_transport->isOpen())
            m_sendQueue->enqueue(Protocol::encodeFont(index), true, QStringLiteral("control"), true);
    });
    connect(m_width, static_cast<void (QSpinBox::*)(int)>(&QSpinBox::valueChanged), this, [this](int value) {
        m_document.width = value;
        if (m_dynamicController) m_dynamicController->reset();
        scanTemplates();
        refreshPreview();
        persistScreenSettings();
    });
    connect(m_height, static_cast<void (QSpinBox::*)(int)>(&QSpinBox::valueChanged), this, [this](int value) {
        m_document.height = value;
        if (m_dynamicController) m_dynamicController->reset();
        scanTemplates();
        refreshPreview();
        persistScreenSettings();
    });
    connect(m_transportType, static_cast<void (QComboBox::*)(int)>(&QComboBox::activated), this, [this, transportStack](int) {
        m_settings.setValue(QStringLiteral("transport"), m_transportType->currentData());
        m_settings.setValue(QStringLiteral("wifiPort"), m_wifiPort ? m_wifiPort->value() : 9123);
        m_settings.save();
        const QString type = m_transportType->currentData().toString();
        int page = 0;
        if (type == QStringLiteral("usb-hid")) page = 1;
        else if (type == QStringLiteral("wifi")) page = 2;
        if (transportStack) transportStack->setCurrentIndex(page);
    });
    connect(m_portList, static_cast<void (QComboBox::*)(int)>(&QComboBox::activated), this, [this](int) {
        m_settings.setValue(QStringLiteral("serialPort"), m_portList->currentText());
        m_settings.save();
    });
    connect(m_brightness, static_cast<void (QSpinBox::*)(int)>(&QSpinBox::valueChanged), this, [this](int value) {
        m_settings.setValue(QStringLiteral("brightness"), value);
        m_settings.save();
        if (m_transport && m_transport->isOpen())
            m_sendQueue->enqueue(Protocol::encodeBrightness(value), true, QStringLiteral("control"), true);
    });
    connect(m_resolution, static_cast<void (QComboBox::*)(int)>(&QComboBox::currentIndexChanged),
            this, [updatePreviewMeta](int) { updatePreviewMeta(); });
    connect(m_rotation, static_cast<void (QComboBox::*)(int)>(&QComboBox::currentIndexChanged),
            this, [updatePreviewMeta](int) { updatePreviewMeta(); });
    connect(m_width, static_cast<void (QSpinBox::*)(int)>(&QSpinBox::valueChanged),
            this, [updatePreviewMeta](int) { updatePreviewMeta(); });
    connect(m_height, static_cast<void (QSpinBox::*)(int)>(&QSpinBox::valueChanged),
            this, [updatePreviewMeta](int) { updatePreviewMeta(); });
    return page;
}

QWidget *MainWindow::createPreferencesPage()
{
    QWidget *page = new QWidget(this);
    QVBoxLayout *outer = new QVBoxLayout(page);
    outer->setContentsMargins(4, 2, 4, 2);
    outer->setSpacing(12);
    outer->addWidget(createPageHeader(QStringLiteral("CONTROL CENTER  /  03"),
        QStringLiteral("首选项"),
        QStringLiteral("管理启动行为、天气数据和局域网镜像服务，所有设置仍保存在本机。"), page));

    QWidget *content = new QWidget(page);
    QVBoxLayout *layout = new QVBoxLayout(content);
    layout->setContentsMargins(0, 4, 8, 4);
    layout->setSpacing(12);
    QGroupBox *weatherBox = new QGroupBox(QStringLiteral("天气数据"), content);
    QVBoxLayout *weatherOuterLayout = new QVBoxLayout(weatherBox);
    weatherOuterLayout->setContentsMargins(12, 8, 12, 12);
    weatherOuterLayout->setSpacing(10);

    // ===== 第一行：提供商下拉框 + 帮助按钮 =====
    QHBoxLayout *providerRow = new QHBoxLayout;
    providerRow->setSpacing(8);
    QLabel *providerLabel = new QLabel(QStringLiteral("天气接口"), weatherBox);
    providerLabel->setStyleSheet("QLabel { color: #999; font-size: 14px; }");
    m_weatherProvider = new QComboBox(weatherBox);
    m_weatherProvider->addItem(QStringLiteral("和风天气"), QStringLiteral("qweather"));
    m_weatherProvider->addItem(QStringLiteral("彩云天气"), QStringLiteral("caiyun"));
    m_weatherProvider->setCurrentIndex(m_weatherProvider->findData(
        m_settings.value(QStringLiteral("weatherProvider"), QStringLiteral("qweather")).toString()));
    m_weatherHelp = new QPushButton(QStringLiteral("?"), weatherBox);
    m_weatherHelp->setFixedSize(24, 24);
    m_weatherHelp->setToolTip(QStringLiteral("打开天气接口配置教程"));
    m_weatherHelp->setStyleSheet(
        "QPushButton { background: #e5e5e5; border: none; border-radius: 12px; color: #666; font-weight: bold; }"
        "QPushButton:hover { background: #007AFF; color: white; }"
    );
    providerRow->addWidget(providerLabel);
    providerRow->addWidget(m_weatherProvider, 1);
    providerRow->addWidget(m_weatherHelp);
    weatherOuterLayout->addLayout(providerRow);

    // ===== 和风天气行（原本样式）=====
    m_qweatherRow = new QWidget(weatherBox);
    QFormLayout *qweatherForm = new QFormLayout(m_qweatherRow);
    qweatherForm->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    qweatherForm->setContentsMargins(0, 0, 0, 0);
    m_weatherKey = new QLineEdit(m_settings.value(QStringLiteral("weatherKey")).toString(), m_qweatherRow);
    m_weatherKey->setEchoMode(QLineEdit::Password);
    m_city = new QLineEdit(m_settings.value(QStringLiteral("cityName")).toString(), m_qweatherRow);
    qweatherForm->addRow(QStringLiteral("和风天气 Key"), m_weatherKey);
    qweatherForm->addRow(QStringLiteral("城市"), m_city);
    weatherOuterLayout->addWidget(m_qweatherRow);

    // ===== 彩云天气行 =====
    m_caiyunRow = new QWidget(weatherBox);
    QFormLayout *caiyunForm = new QFormLayout(m_caiyunRow);
    caiyunForm->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    caiyunForm->setContentsMargins(0, 0, 0, 0);
    m_caiyunKey = new QLineEdit(m_settings.value(QStringLiteral("caiyunKey")).toString(), m_caiyunRow);
    m_caiyunKey->setEchoMode(QLineEdit::Password);
    m_caiyunKey->setPlaceholderText(QStringLiteral("彩云天气 API Token"));
    // 兼容两种输入：城市名（自动地理编码）或 "经度,纬度" 直查
    m_caiyunLocation = new QLineEdit(m_settings.value(QStringLiteral("caiyunLocation")).toString(), m_caiyunRow);
    m_caiyunLocation->setPlaceholderText(QStringLiteral("城市名 例如 福州；或 经度,纬度 例如 119,26"));
    caiyunForm->addRow(QStringLiteral("彩云 Token"), m_caiyunKey);
    caiyunForm->addRow(QStringLiteral("城市/位置"), m_caiyunLocation);
    weatherOuterLayout->addWidget(m_caiyunRow);

    // ===== 根据当前选择切换可见性 =====
    auto updateWeatherVisibility = [this]() {
        const QString provider = m_weatherProvider->currentData().toString();
        m_qweatherRow->setVisible(provider == QStringLiteral("qweather"));
        m_caiyunRow->setVisible(provider == QStringLiteral("caiyun"));
    };
    updateWeatherVisibility();
    connect(m_weatherProvider, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, [updateWeatherVisibility]() { updateWeatherVisibility(); });

    // ===== 帮助按钮：打开教程 =====
    connect(m_weatherHelp, &QPushButton::clicked, this, [this]() {
        const QString provider = m_weatherProvider->currentData().toString();
        QString url;
        if (provider == QStringLiteral("qweather")) {
            url = QStringLiteral("https://dev.qweather.com/docs/configuration/api-key/");
        } else if (provider == QStringLiteral("caiyun")) {
            url = QStringLiteral("https://caiyunapp.com/h5");
        } else {
            url = QStringLiteral("https://dev.qweather.com/");
        }
        QDesktopServices::openUrl(QUrl(url));
    });

    // ===== 立即获取按钮 =====
    QPushButton *fetchWeatherBtn = new QPushButton(QStringLiteral("立即获取"), weatherBox);
    fetchWeatherBtn->setStyleSheet(
        "QPushButton { background: #007AFF; color: white; padding: 6px 16px; border: none; border-radius: 4px; }"
        "QPushButton:hover { background: #0056CC; }"
    );
    QLabel *weatherStatus = new QLabel(QStringLiteral("未获取"), weatherBox);
    weatherStatus->setStyleSheet("QLabel { color: #999; font-size: 13px; }");
    QHBoxLayout *fetchRow = new QHBoxLayout;
    fetchRow->addWidget(fetchWeatherBtn);
    fetchRow->addWidget(weatherStatus, 1);
    weatherOuterLayout->addLayout(fetchRow);

    connect(fetchWeatherBtn, &QPushButton::clicked, this, [this, weatherStatus, fetchWeatherBtn]() {
        const QString provider = m_weatherProvider->currentData().toString();
        QString key;
        QString location;
        if (provider == QStringLiteral("qweather")) {
            key = m_weatherKey->text().trimmed();
            location = m_city->text().trimmed();
            if (key.isEmpty() || location.isEmpty()) {
                weatherStatus->setText(QStringLiteral("请先填写 Key 和城市"));
                return;
            }
        } else if (provider == QStringLiteral("caiyun")) {
            key = m_caiyunKey->text().trimmed();
            location = m_caiyunLocation->text().trimmed();
            if (key.isEmpty() || location.isEmpty()) {
                weatherStatus->setText(QStringLiteral("请先填写 Token 和经纬度"));
                return;
            }
        }
        weatherStatus->setText(QStringLiteral("获取中..."));
        fetchWeatherBtn->setEnabled(false);

        // 每次点击都新建一个 WeatherFetcher（无 parent），回调里 deleteLater
        // 这样避免 static 指针悬空导致段错误
        WeatherFetcher *fetcher = new WeatherFetcher();
        connect(fetcher, &WeatherFetcher::succeeded, this,
                [this, fetcher, weatherStatus, fetchWeatherBtn, location](double temp, const QString &sky, double humidity, const QString &) {
            weatherStatus->setText(QStringLiteral("✓ %1°C %2 湿度%3%").arg(temp, 0, 'f', 1).arg(sky).arg(humidity * 100.0, 0, 'f', 0));
            fetchWeatherBtn->setEnabled(true);
            // 写入独立天气快照并合并到当前 snapshot
            m_weatherSnapshot.set(QStringLiteral("城市温度"), temp);
            m_weatherSnapshot.set(QStringLiteral("天气情况"), sky);
            m_weatherSnapshot.set(QStringLiteral("城市名称"), location);
            if (humidity >= 0)
                m_weatherSnapshot.set(QStringLiteral("城市湿度"), humidity * 100.0);
            m_snapshot.merge(m_weatherSnapshot);
            refreshPreview();
            if (m_webMirror->isRunning() && m_webMirror->hasClients())
                m_webMirror->setImage(ScreenRenderer::renderWeb(m_document, m_snapshot));
            fetcher->deleteLater();
        });
        connect(fetcher, &WeatherFetcher::failed, this,
                [fetcher, weatherStatus, fetchWeatherBtn](const QString &err) {
            weatherStatus->setText(QStringLiteral("✗ %1").arg(err));
            fetchWeatherBtn->setEnabled(true);
            fetcher->deleteLater();
        });
        fetcher->fetch(provider, key, location);
    });

    layout->addWidget(weatherBox);

    QGroupBox *webBox = new QGroupBox(QStringLiteral("手机查看  /  LAN MIRROR"), content);
    QFormLayout *webForm = new QFormLayout(webBox);
    webForm->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    m_webEnabled = new QCheckBox(QStringLiteral("启用手机查看（局域网网页镜像）"), webBox);
    m_webEnabled->setChecked(m_settings.value(QStringLiteral("webEnabled"), false).toBool());
    webForm->addRow(m_webEnabled);
    m_webPort = new QSpinBox(webBox);
    m_webPort->setRange(1024, 65535);
    m_webPort->setValue(m_settings.value(QStringLiteral("webPort"), 8080).toInt());
    webForm->addRow(QStringLiteral("网页端口"), m_webPort);
    QHBoxLayout *urlRow = new QHBoxLayout();
    m_webUrl = new QLabel(QStringLiteral("已关闭"), webBox);
    m_webUrl->setObjectName(QStringLiteral("webUrl"));
    m_webUrl->setTextInteractionFlags(Qt::TextSelectableByMouse);
    QPushButton *copyUrl = new QPushButton(QStringLiteral("复制地址"), webBox);
    urlRow->addWidget(m_webUrl, 1);
    urlRow->addWidget(copyUrl);
    webForm->addRow(QStringLiteral("查看手机连接"), urlRow);
    m_qrCode = new QLabel(webBox);
    m_qrCode->setFixedSize(168, 168);
    m_qrCode->setAlignment(Qt::AlignCenter);
    m_qrCode->setScaledContents(false);
    m_qrCode->setStyleSheet(QStringLiteral("background: #F8FAFC; border-radius: 8px; padding: 4px;"));
    webForm->addRow(QStringLiteral("扫码访问"), m_qrCode);
    QLabel *webTip = new QLabel(QStringLiteral("手机与电脑连接同一 WiFi 后，扫码或输入网址即可查看副屏画面；Windows 防火墙需放行所选端口。"), webBox);
    webTip->setProperty("secondary", true);
    webTip->setWordWrap(true);
    webForm->addRow(webTip);
    layout->addWidget(webBox);

    QGroupBox *generalBox = new QGroupBox(QStringLiteral("常规"), content);
    QVBoxLayout *generalLayout = new QVBoxLayout(generalBox);
    m_systemTray = new QCheckBox(QStringLiteral("关闭窗口时最小化到系统托盘"), generalBox);
    m_systemTray->setChecked(m_settings.value(QStringLiteral("systemTray"), false).toBool());
    m_autoStart = new QCheckBox(QStringLiteral("登录后自动启动"), generalBox);
    m_autoStart->setChecked(AutoStart::isEnabled());
    generalLayout->addWidget(m_systemTray);
    generalLayout->addWidget(m_autoStart);
    layout->insertWidget(0, generalBox);

    QGroupBox *updateBox = new QGroupBox(QStringLiteral("软件更新"), content);
    QHBoxLayout *updateLayout = new QHBoxLayout(updateBox);
    m_updateStatus = new QLabel(QStringLiteral("当前版本 %1")
        .arg(QCoreApplication::applicationVersion()), updateBox);
    m_updateStatus->setWordWrap(true);
    QPushButton *checkUpdateButton = new QPushButton(QStringLiteral("检查更新"), updateBox);
    updateLayout->addWidget(m_updateStatus, 1);
    updateLayout->addWidget(checkUpdateButton);
    layout->addWidget(updateBox);

    layout->addStretch();
    connect(checkUpdateButton, &QPushButton::clicked, this, &MainWindow::checkForUpdates);
    connect(m_systemTray, &QCheckBox::clicked, this, &MainWindow::applyPreferences);
    connect(m_autoStart, &QCheckBox::clicked, this, &MainWindow::applyPreferences);
    connect(m_weatherKey, &QLineEdit::editingFinished, this, &MainWindow::applyPreferences);
    connect(m_city, &QLineEdit::editingFinished, this, &MainWindow::applyPreferences);
    connect(m_caiyunKey, &QLineEdit::editingFinished, this, &MainWindow::applyPreferences);
    connect(m_caiyunLocation, &QLineEdit::editingFinished, this, &MainWindow::applyPreferences);
    connect(m_weatherProvider, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &MainWindow::applyPreferences);
    connect(copyUrl, &QPushButton::clicked, this, &MainWindow::copyWebUrl);
    connect(m_webEnabled, &QCheckBox::toggled, this, [this](bool) { updateWebMirror(); });
    connect(m_webPort, static_cast<void (QSpinBox::*)(int)>(&QSpinBox::valueChanged),
            this, [this](int) { updateWebMirror(); });

    QScrollArea *scroll = new QScrollArea(page);
    scroll->setWidget(content);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    outer->addWidget(scroll, 1);
    return page;
}

QWidget *MainWindow::createAboutPage()
{
    QWidget *page = new QWidget(this);
    QVBoxLayout *layout = new QVBoxLayout(page);
    layout->setContentsMargins(4, 2, 4, 2);
    layout->setSpacing(12);
    layout->addWidget(createPageHeader(QStringLiteral("SYSTEM IDENTITY  /  04"),
        QStringLiteral("关于 CleverMonitor"),
        QStringLiteral("C++/Qt 2.0  ·  为电脑副屏打造的本地硬件监控与模板控制中心。"), page));

    QGroupBox *productBox = new QGroupBox(QStringLiteral("CLEVER MONITOR  /  QT EDITION"), page);
    QVBoxLayout *productLayout = new QVBoxLayout(productBox);
    QLabel *desc = new QLabel(QStringLiteral("基于 C++/Qt 的电脑副屏上位机，功能参考 CleverMonitor 开源版（v1.1.0）重实现。传感器、网页镜像和副屏输出使用真实数据，无法获取的指标明确显示为 --。"), productBox);
    desc->setProperty("secondary", true);
    desc->setWordWrap(true);
    productLayout->addWidget(desc);
    layout->addWidget(productBox);

    QGroupBox *pcBox = new QGroupBox(QStringLiteral("电脑配置  /  LIVE SYSTEM INFO"), page);
    QVBoxLayout *pcLayout = new QVBoxLayout(pcBox);
    m_aboutPcInfo = new QLabel(pcBox);
    m_aboutPcInfo->setWordWrap(true);
    m_aboutPcInfo->setTextInteractionFlags(Qt::TextSelectableByMouse);
    pcLayout->addWidget(m_aboutPcInfo);
    layout->addWidget(pcBox);

    QGroupBox *otherBox = new QGroupBox(QStringLiteral("社区与支持"), page);
    QVBoxLayout *supportLayout = new QVBoxLayout(otherBox);
    QLabel *supportTip = new QLabel(QStringLiteral("获取使用帮助、副屏硬件或支持项目持续开发。"), otherBox);
    supportTip->setProperty("secondary", true);
    supportLayout->addWidget(supportTip);
    QHBoxLayout *otherLayout = new QHBoxLayout();
    QPushButton *contactButton = new QPushButton(QStringLiteral("联系我们"), otherBox);
    QPushButton *buyButton = new QPushButton(QStringLiteral("购买副屏"), otherBox);
    QPushButton *donateButton = new QPushButton(QStringLiteral("捐赠支持"), otherBox);
    contactButton->setProperty("accent", true);
    contactButton->setToolTip(QStringLiteral("QQ 交流群：1136390372"));
    otherLayout->addWidget(contactButton);
    otherLayout->addWidget(buyButton);
    otherLayout->addWidget(donateButton);
    supportLayout->addLayout(otherLayout);
    layout->addWidget(otherBox);
    connect(contactButton, &QPushButton::clicked, this, &MainWindow::contactUs);
    connect(buyButton, &QPushButton::clicked, this, &MainWindow::buyScreen);
    connect(donateButton, &QPushButton::clicked, this, &MainWindow::donate);
    layout->addStretch();
    updateAboutInfo();
    return page;
}

void MainWindow::updateAboutInfo()
{
    if (!m_aboutPcInfo) return;
    const QString cpu = m_snapshot.contains(QStringLiteral("cpu名称"))
        ? m_snapshot.text(QStringLiteral("cpu名称")) : QStringLiteral("尚未采集");
    const QString gpu = m_snapshot.contains(QStringLiteral("显卡名称"))
        ? m_snapshot.text(QStringLiteral("显卡名称")) : QStringLiteral("尚未采集");
    QString memory = QStringLiteral("尚未采集");
    if (m_snapshot.contains(QStringLiteral("memory.total"))) {
        memory = QStringLiteral("%1 MB").arg(m_snapshot.number(QStringLiteral("memory.total")), 0, 'f', 0);
        const QString name = m_snapshot.text(QStringLiteral("内存名称"));
        if (!name.isEmpty()) memory += QStringLiteral("（%1）").arg(name);
    }
    const QStringList lines = QStringList()
        << QStringLiteral("操作系统：%1").arg(QSysInfo::prettyProductName())
        << QStringLiteral("系统架构：%1").arg(QSysInfo::currentCpuArchitecture())
        << QStringLiteral("处理器：%1").arg(cpu)
        << QStringLiteral("显卡：%1").arg(gpu)
        << QStringLiteral("内存：%1").arg(memory)
        << QStringLiteral("Qt 版本：%1").arg(QString::fromLatin1(qVersion()))
        << QStringLiteral("程序版本：2.0.0")
        << QStringLiteral("程序目录：%1").arg(QCoreApplication::applicationDirPath());
    m_aboutPcInfo->setText(lines.join(QStringLiteral("\n")));
}

QWidget *MainWindow::createFaqPage()
{
    // 与原项目 MainController.FAQ_ITEMS 对应；# 开头为分组标题，其余为问题/答案，
    // 第三列为可选插图（资源路径），为空则不显示。
    static const char *items[][3] = {
        {"#软件使用", 0},
        {"Q1. 双击图标没反应，或提示“CleverMonitor 已在运行”？",
         "A：请检查任务栏和任务管理器，确认之前启动的 CleverMonitor 已完全退出后，再重新打开。"},
        {"Q2. 打开模板时提示“模板文件损坏”？",
         "A：说明该模板的组件数据与当前程序版本不匹配。请在“副屏配置”中删除该模板后重新创建；若是默认模板损坏，请重新解压一份完整软件包。"},
        {"Q3. 提示“默认模板不允许删除”“默认模板无法增加组件”？",
         "A：默认模板是软件自带的基准模板，禁止删除和增删组件，请新建自己的模板。"},
        {"Q4. 保存模板时提示“组件超出屏幕 / 尺寸过大 / 与其他组件重叠”？",
         "A：副屏分辨率可在“副屏配置”中选择（480×320 / 1920×1080 / 2560×1440），也可以选择“自定义分辨率”手动输入宽高。模板按分辨率区分，请调整组件的坐标和尺寸，使其在所选分辨率范围内并且互不重叠后再保存。"},
        {"Q5. 解决关机后 USB 仍然有电",
         "A：开机后连按 Del 键进入 BIOS，然后找到电源选项，开启 ERP，这样在电脑关机后，USB 就会停止供电。"},
        {"Q6. 解决开机无法自启动",
         "A：在“首选项 - 常规”中勾选“登录后自动启动”。Windows 下写入当前用户 Run 注册表项；若被安全软件拦截，请允许后再试。"},
        {"Q7. 软件运行一段时间后卡住？",
         "A：请确认传感器桥接程序 sensor-bridge 与主程序在同一目录；也可尝试以管理员权限运行，部分硬件传感器需要管理员权限。"},
        {"Q8. 支持哪些系统？",
         "A：本程序为 Qt/C++ 版本。Windows 10/11 已验证可运行；Windows 7/8 理论可运行但未实测；Windows XP 需要 Qt 5.6 专用构建；Linux、macOS 尚未实测。高级传感器（CPU 温度、显卡详情）仅 Windows 支持，其它平台缺失指标显示 --。"},
        {"#串口连接与副屏显示", 0},
        {"Q9. 端口列表里找不到设备？",
         "A：请确认副屏已上电、数据线已接好，并安装对应的 USB 转串口驱动；然后在“首选项”中点击“刷新”重新扫描端口。"},
        {"Q10. 提示“连接端口失败”，或副屏一直不显示？",
         "A：请确认选择的 COM 口与设备一致。串口被串口调试助手等其它软件占用时也会连接失败，请先关闭占用程序。通信波特率固定为 115200。"},
        {"Q11. 使用 USB-HID 连接时，默认的 VID 和 PID 是多少？",
         "A：默认 VID 为 0x2E8A（十进制 11914），PID 为 0x000A（十进制 10）。这两个值已固定在程序中，无需也不能手动填写。"},
        {"Q12. 同步副屏时提示“副屏端口尚未连接”？",
         "A：请先在“副屏配置”中连接设备，再执行同步。"},
        {"Q13. 能不能支持其他的分辨率？",
         "A：这个下位机暂时只支持 3.5 寸的副屏，不支持 4 寸的副屏。太大的屏幕 PICO 也无法支持。"},
        {"Q14. 接 USB 有时候会闪屏或者副屏死机？",
         "A：常见原因是电脑电源策略会不定时断开 USB 集线器以节能。请在电源选项中关闭 USB 选择性暂停，或更换主机后置 USB 接口。"},
        {"#手机查看", 0},
        {"Q15. 手机打不开查看网页？",
         "A：请确认手机与电脑连接的是同一个 WiFi；Windows 防火墙需要放行网页端口（默认 8080）；也可以直接在手机浏览器输入“首选项”中显示的网址。"},
        {"Q16. 扫描二维码后打不开？",
         "A：请确认手机与电脑在同一网段；若仍然打不开，手动输入网址访问即可。"},
        {"Q17. 手机查看服务启动失败（端口被占用）？",
         "A：在“首选项 - 手机查看”中把网页端口改成其它端口（例如 8081），保存后重试。"},
        {"#数据与天气", 0},
        {"Q18. CPU / 显卡数据不显示？",
         "A：现已支持 Intel / AMD 处理器和 NVIDIA / AMD 显卡。部分老旧或特殊型号可能没有可用的温度、功耗等传感器；请使用管理员权限运行软件，并确认硬件驱动安装正常。游戏帧率由内置的 PresentMon（基于 ETW）采集，需要以管理员身份运行 CleverMonitor。"},
        {"Q19. 天气信息不显示？",
         "A：需要先在“首选项 - 天气”中填写和风天气 KEY 并绑定城市，保存后才会显示天气。"},
        {"#模板与字体", 0},
        {"Q20. 如何添加并使用自己的字体？",
         "A：方式一：在 Windows 中安装字体并重启软件，然后进入“副屏配置 - 编辑组件 - 样式 - 字体名”，从下拉列表选择，或输入关键字搜索。方式二：把 .ttf/.otf/.ttc/.otc 字体文件放入当前模板的 fonts 文件夹，在“字体名”中手动输入不含扩展名的完整文件名（例如 digital.ttf 输入 digital），再点击“应用并关闭”，返回后保存模板。模板自带的字体文件需随模板一起保留。"},
        {"#AI 与 MCP 模板制作", 0},
        {"Q21. 怎样让 AI 帮我制作或修改副屏模板？",
         "A：程序目录下的 aiSupport 文件夹提供了通用文档：README.md 是入口与速查，AI-Template-Guide.md 是完整模板规范（组件字段、坐标语义、颜色格式、传感器数据键、校验清单、上传接口）。方式一：把 AI-Template-Guide.md 作为上下文交给任意 AI，让它输出 template.json 和图片资源，再把整个文件夹放到 程序目录/data/templates/<模板名>/ 下，重新选择该模板即可。方式二（推荐）：接入 aiSupport/mcp 中的 MCP 服务器，让 AI 直接创建、修改并校验模板，见 Q22。注意：模板的宽高必须与当前副屏分辨率完全一致，否则模板列表里看不到它。",
         ":/images/ai-template-demo.png"},
        {"Q22. 怎样把模板工具（MCP）接入 AI 客户端？",
         "A：aiSupport/mcp/server.js 是零依赖的 MCP 服务器，只需要 Node.js（16 及以上），不用安装任何依赖。按 aiSupport/mcp/mcp-config.example.json 的示例，在 AI 客户端的 mcpServers 配置里添加一项：command 填 node，args 填 server.js 的绝对路径，可选环境变量 CLEVER_MONITOR_TEMPLATES 指向程序目录的 data/templates（不填则使用程序自带目录）。重启客户端后会出现八个工具：list_templates、read_template、create_template、apply_ops、write_template、validate_template、list_data_keys、package_template。之后直接用自然语言描述想要的效果即可，AI 在保存前会自动校验，报错会先修再存；完成后回到“副屏配置”重新选择该模板即可生效。上传模板中心可用 package_template 打包，也可照旧在软件里点“上传本地模板”。",
         ":/images/ai-template-steps.png"},
        {"#其它", 0},
        {"Q23. 如何联系作者？",
         "A：在“首选项 - 其他”中点击“联系我们”，即可加入 QQ 交流群（1136390372）。"}
    };
    QWidget *page = new QWidget(this);
    QVBoxLayout *outer = new QVBoxLayout(page);
    outer->setContentsMargins(4, 2, 4, 2);
    outer->setSpacing(12);
    outer->addWidget(createPageHeader(QStringLiteral("KNOWLEDGE BASE  /  05"),
        QStringLiteral("常见问题"),
        QStringLiteral("从软件使用、设备连接到传感器与天气，快速定位常见问题。"), page));
    QScrollArea *scroll = new QScrollArea(page);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    QWidget *content = new QWidget(scroll);
    QVBoxLayout *layout = new QVBoxLayout(content);
    layout->setContentsMargins(0, 4, 8, 4);
    layout->setSpacing(8);
    for (unsigned int i = 0; i < sizeof(items) / sizeof(items[0]); ++i) {
        const QString first = QString::fromUtf8(items[i][0]);
        if (first.startsWith(QLatin1Char('#'))) {
            QLabel *group = new QLabel(first.mid(1), content);
            group->setObjectName(QStringLiteral("faqGroup"));
            layout->addWidget(group);
            continue;
        }
        QFrame *item = new QFrame(content);
        item->setObjectName(QStringLiteral("faqItem"));
        QVBoxLayout *itemLayout = new QVBoxLayout(item);
        itemLayout->setContentsMargins(14, 11, 14, 11);
        itemLayout->setSpacing(6);
        QLabel *question = new QLabel(first, item);
        question->setObjectName(QStringLiteral("faqQuestion"));
        question->setWordWrap(true);
        QLabel *answer = new QLabel(QString::fromUtf8(items[i][1]), item);
        answer->setObjectName(QStringLiteral("faqAnswer"));
        answer->setWordWrap(true);
        answer->setTextInteractionFlags(Qt::TextSelectableByMouse);
        itemLayout->addWidget(question);
        itemLayout->addWidget(answer);
        if (items[i][2] && *items[i][2]) {
            const QPixmap shot(QString::fromUtf8(items[i][2]));
            if (!shot.isNull()) {
                QLabel *image = new QLabel(item);
                image->setObjectName(QStringLiteral("faqImage"));
                image->setPixmap(shot.scaledToWidth(qMin(600, shot.width()), Qt::SmoothTransformation));
                image->setAlignment(Qt::AlignLeft);
                itemLayout->addWidget(image);
            }
        }
        layout->addWidget(item);
    }
    layout->addStretch();
    scroll->setWidget(content);
    outer->addWidget(scroll, 1);
    return page;
}

void MainWindow::queryDeviceInfo()
{
    if (!m_transport || !m_transport->isOpen()) {
        QMessageBox::information(this, QStringLiteral("读取下位机"), QStringLiteral("请先连接副屏。"));
        return;
    }
    QByteArray received;
    QMetaObject::Connection connection = connect(m_transport, &ITransport::bytesReceived,
        this, [&received](const QByteArray &bytes) { received += bytes; });
    QString error;
    const bool sent = m_transport->write(Protocol::encodeQueryInfo(), &error);
    if (sent) {
        QEventLoop loop;
        QTimer::singleShot(1500, &loop, &QEventLoop::quit);
        loop.exec();
    }
    disconnect(connection);
    if (!sent) {
        QMessageBox::warning(this, QStringLiteral("读取下位机"), error);
        return;
    }
    const QString text = QString::fromLatin1(received).trimmed();
    if (text.isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("读取下位机"), QStringLiteral("等待下位机回复超时（1.5 秒）。"));
        return;
    }
    // 固件回复格式为 ROW,COL,VERSION。
    const QRegularExpressionMatch match = QRegularExpression(QStringLiteral("(\\d+)\\s*,\\s*(\\d+)\\s*,\\s*(\\S+)")).match(text);
    if (!match.hasMatch()) {
        QMessageBox::information(this, QStringLiteral("下位机信息"),
            QStringLiteral("原始回复：%1\n十六进制：%2").arg(text, QString::fromLatin1(received.toHex(' '))));
        return;
    }
    const int rows = match.captured(1).toInt();
    const int cols = match.captured(2).toInt();
    const QString version = match.captured(3);
    const QString info = QStringLiteral("分辨率：%1 × %2\n固件版本：%3").arg(cols).arg(rows).arg(version);
    if (QMessageBox::question(this, QStringLiteral("下位机信息"),
            info + QStringLiteral("\n\n是否将副屏分辨率设置为该值？")) == QMessageBox::Yes) {
        m_resolution->setCurrentIndex(m_resolution->count() - 1);
        m_width->setEnabled(true);
        m_height->setEnabled(true);
        m_width->setValue(cols);
        m_height->setValue(rows);
    }
}

void MainWindow::openTemplateMarket()
{
    TemplateMarketDialog dialog(&m_settings, this);
    dialog.exec();
    scanTemplates();
}

void MainWindow::updateWebMirror()
{
    // 如果首选项对话框控件存在，先把控件值写回设置
    if (m_webEnabled) {
        m_settings.setValue(QStringLiteral("webEnabled"), m_webEnabled->isChecked());
        m_settings.setValue(QStringLiteral("webPort"), m_webPort->value());
        m_settings.save();
    }

    // 从设置读取（支持首选项对话框未打开时也能启动 WebMirror）
    const bool enabled = m_webEnabled ? m_webEnabled->isChecked()
                                      : m_settings.value(QStringLiteral("webEnabled"), false).toBool();
    const quint16 port = static_cast<quint16>(m_webEnabled ? m_webPort->value()
                                      : m_settings.value(QStringLiteral("webPort"), 8080).toInt());

    if (!enabled) {
        m_webMirror->stop();
        if (m_webUrl) m_webUrl->setText(QStringLiteral("已关闭"));
        if (m_qrCode) m_qrCode->clear();
        return;
    }
    if (!m_webMirror->isRunning() || m_webMirror->port() != port) {
        m_webMirror->stop();
        QString error;
        if (!m_webMirror->start(port, &error)) {
            qWarning().noquote() << QStringLiteral("网页服务启动失败，端口 %1：%2").arg(port).arg(error);
            if (m_webUrl) m_webUrl->setText(QStringLiteral("启动失败"));
            if (m_qrCode) m_qrCode->clear();
            QMessageBox::warning(this, QStringLiteral("手机查看"), error);
            return;
        }
    }
    updateWebAnimation();
    m_webMirror->setImage(ScreenRenderer::renderWeb(m_document, m_snapshot));
    const QString url = m_webMirror->accessUrl();
    if (m_webUrl) m_webUrl->setText(url);
    const QImage qr = QrCodeGenerator::generate(url);
    if (!qr.isNull() && m_qrCode)
        m_qrCode->setPixmap(QPixmap::fromImage(qr).scaled(160, 160, Qt::KeepAspectRatio, Qt::FastTransformation));
}

void MainWindow::copyWebUrl()
{
    if (!m_webMirror->isRunning()) return;
    QApplication::clipboard()->setText(m_webMirror->accessUrl());
    setStatus(QStringLiteral("手机查看地址已复制到剪贴板"));
}

void MainWindow::contactUs()
{
    if (!QDesktopServices::openUrl(QUrl(QStringLiteral("https://qm.qq.com/cgi-bin/qm/qr?groupcode=1136390372"))))
        QMessageBox::information(this, QStringLiteral("联系我们"), QStringLiteral("请手动添加 QQ 交流群：1136390372"));
}

void MainWindow::buyScreen()
{
    if (!QDesktopServices::openUrl(QUrl(QStringLiteral("https://item.taobao.com/item.htm?abbucket=0&id=952520778751"))))
        QMessageBox::warning(this, QStringLiteral("购买副屏"), QStringLiteral("打开淘宝页面失败，请手动在浏览器访问淘宝购买页面。"));
}

void MainWindow::donate()
{
    QMessageBox box(this);
    box.setWindowTitle(QStringLiteral("捐赠支持"));
    box.setText(QStringLiteral("感谢你的支持，扫码捐赠作者~"));
    const QPixmap pixmap(QStringLiteral(":/images/donate.jpg"));
    if (!pixmap.isNull())
        box.setIconPixmap(pixmap.scaledToWidth(300, Qt::SmoothTransformation));
    else
        box.setInformativeText(QStringLiteral("捐赠二维码图片缺失，也可通过 QQ 群 1136390372 联系作者。"));
    box.exec();
}

void MainWindow::updateMetricCards()
{
    if (!m_cpuCard) return;
    setMetricValue(m_cpuCard, m_snapshot, QStringLiteral("cpu使用率"), QStringLiteral("%"),
        QStringLiteral("温度 %1  ·  频率 %2\n功耗 %3")
            .arg(sensorValueText(m_snapshot, QStringLiteral("cpu温度")),
                 sensorValueText(m_snapshot, QStringLiteral("cpu频率")),
                 sensorValueText(m_snapshot, QStringLiteral("cpu功耗"))));
    setMetricValue(m_gpuCard, m_snapshot, QStringLiteral("显卡使用率"), QStringLiteral("%"),
        QStringLiteral("温度 %1  ·  频率 %2\n功耗 %3")
            .arg(sensorValueText(m_snapshot, QStringLiteral("显卡温度")),
                 sensorValueText(m_snapshot, QStringLiteral("显卡频率")),
                 sensorValueText(m_snapshot, QStringLiteral("显卡功耗"))));
    setMetricValue(m_memoryCard, m_snapshot, QStringLiteral("内存使用率"), QStringLiteral("%"),
        QStringLiteral("已用 %1 / 总量 %2\n规格 %3  ·  频率 %4")
            .arg(sensorValueText(m_snapshot, QStringLiteral("memory.used")),
                 sensorValueText(m_snapshot, QStringLiteral("memory.total")),
                 sensorValueText(m_snapshot, QStringLiteral("内存名称")),
                 sensorValueText(m_snapshot, QStringLiteral("内存频率"))));
    QString fpsDetail = QStringLiteral("PresentMon 未检测到数据\n启动游戏或视频后自动显示");
    if (!m_snapshot.contains(QStringLiteral("游戏帧率")) &&
        PresentMonFps::statusText().contains(QStringLiteral("管理员")))
        fpsDetail = QStringLiteral("需要管理员权限\n请以管理员身份运行");
    setMetricValue(m_fpsCard, m_snapshot, QStringLiteral("游戏帧率"), QStringLiteral("FPS"),
        m_snapshot.contains(QStringLiteral("游戏帧率"))
            ? QStringLiteral("PresentMon 实时数据源\n游戏与视频帧率采样")
            : fpsDetail, 1);
}

void MainWindow::updateSensorTable()
{
    if (!m_sensorTable) return;
    for (int g = 0; g < m_sensorTable->topLevelItemCount(); ++g) {
        QTreeWidgetItem *group = m_sensorTable->topLevelItem(g);
        for (int i = 0; i < group->childCount(); ++i) {
            QTreeWidgetItem *item = group->child(i);
            const QString key = item->data(0, Qt::UserRole).toString();
            item->setText(1, sensorValueText(m_snapshot, key));
        }
    }
}

void MainWindow::refreshPreview()
{
    if (!m_preview) return;
    const bool realPreview = m_realPreview && m_realPreview->isChecked();
    const QImage image = realPreview
        ? ScreenRenderer::render(m_document, m_snapshot, false, m_animationFrame)
        : ScreenRenderer::render(m_document, HardwareSnapshot::mock(), true, m_animationFrame);
    m_preview->setImage(image);
}

void MainWindow::enterPreviewFullScreen()
{
    if (!m_preview || !m_previewLayout || m_preview->isFullScreen())
        return;

    // 以主窗口当前所在的屏幕作为全屏目标屏幕，而不是固定使用主屏幕
    QScreen *targetScreen = QGuiApplication::screenAt(mapToGlobal(rect().center()));
    if (!targetScreen)
        targetScreen = screen();
    if (!targetScreen)
        targetScreen = QGuiApplication::primaryScreen();

    // 将预览组件从布局中取出，提升为独立顶层窗口
    m_previewLayout->removeWidget(m_preview);
    m_preview->setParent(0, Qt::Window | Qt::FramelessWindowHint);
    m_preview->setWindowTitle(QStringLiteral("副屏预览 - 按 ESC 退出全屏"));

    // 先创建原生窗口并绑定到目标屏幕，再把窗口移动到该屏幕区域。
    // 这样在双屏且两块屏幕分辨率/缩放比例不同时，全屏仍落在当前屏幕上并铺满。
    m_preview->winId();
    if (QWindow *handle = m_preview->windowHandle()) {
        if (targetScreen)
            handle->setScreen(targetScreen);
    }
    if (targetScreen) {
        m_preview->setGeometry(targetScreen->geometry());
    }

    m_preview->showFullScreen();
    m_preview->raise();
    m_preview->activateWindow();
    m_preview->setFocus();
}

void MainWindow::exitPreviewFullScreen()
{
    if (!m_preview || !m_previewLayout || !m_preview->isFullScreen())
        return;
    // 还原为副屏预览区内的嵌入组件
    m_preview->hide();
    m_preview->setParent(m_previewLayout->parentWidget());
    m_previewLayout->addWidget(m_preview, 1);
    m_preview->show();
}

void MainWindow::updateAnimationTimer()
{
    if (!m_animTimer) return;
    int interval = 0;
    for (int i = 0; i < m_document.components.size(); ++i) {
        const Component &component = m_document.components.at(i);
        if (component.type != Component::Anim || component.frames.size() < 2) continue;
        const int candidate = component.interval > 0 ? component.interval : 100;
        if (interval == 0 || candidate < interval) interval = candidate;
    }
    if (interval == 0) {
        m_animTimer->stop();
        return;
    }
    m_animTimer->setInterval(qBound(20, interval, 1000));
    m_animTimer->start();
}

void MainWindow::persistScreenSettings()
{
    m_settings.setScreenSize(QSize(m_width->value(), m_height->value()));
    m_settings.save();
}

QList<QSize> MainWindow::savedResolutions() const
{
    QList<QSize> sizes;
    const QStringList tokens = m_settings.value(QStringLiteral("customResolutions")).toString()
        .split(QLatin1Char(','), Qt::SkipEmptyParts);
    for (int i = 0; i < tokens.size(); ++i) {
        const QStringList parts = tokens.at(i).split(QLatin1Char('x'));
        if (parts.size() != 2) continue;
        bool okWidth = false;
        bool okHeight = false;
        const int width = parts.at(0).toInt(&okWidth);
        const int height = parts.at(1).toInt(&okHeight);
        if (okWidth && okHeight && width >= 16 && height >= 16)
            sizes.append(QSize(width, height));
    }
    return sizes;
}

void MainWindow::fillResolutionList()
{
    m_resolution->clear();
    m_resolution->addItem(QStringLiteral("480×320"), QSize(480, 320));
    m_resolution->addItem(QStringLiteral("1920×1080"), QSize(1920, 1080));
    m_resolution->addItem(QStringLiteral("2560×1440"), QSize(2560, 1440));
    const QList<QSize> saved = savedResolutions();
    for (int i = 0; i < saved.size(); ++i) {
        const QSize size = saved.at(i);
        m_resolution->addItem(QStringLiteral("自定义 %1×%2").arg(size.width()).arg(size.height()), size);
    }
    m_resolution->addItem(QStringLiteral("自定义分辨率"), QSize());
}

void MainWindow::updateWebAnimation()
{
    if (!m_webMirror) return;
    const Component *animation = 0;
    int count = 0;
    for (int i = 0; i < m_document.components.size(); ++i) {
        const Component &component = m_document.components.at(i);
        if (component.type == Component::Anim && component.frames.size() >= 2) {
            animation = &component;
            ++count;
        }
    }
    if (count != 1 || !animation) {
        m_webMirror->setAnimation(QRect(), 0, QStringList());
        return;
    }
    QStringList files;
    for (int i = 0; i < animation->frames.size(); ++i) {
        const QString path = m_document.resolvedPath(animation->frames.at(i));
        if (!path.isEmpty()) files.append(path);
    }
    m_webMirror->setAnimation(QRect(animation->x, animation->y,
                                    animation->width, animation->height),
                              animation->interval > 0 ? animation->interval : 100, files);
}

void MainWindow::scanTemplates()
{
    if (!m_templateList) return;
    const QString previousDirectory = m_templateList->currentData().toString();
    const QSize screenSize(m_width->value(), m_height->value());
    m_templateList->clear();
    QDir root(m_settings.templatesRoot());
    const QFileInfoList directories = root.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name);
    bool buildingTemplate = false;
    for (int i = 0; i < directories.size(); ++i) {
        const QString directory = directories.at(i).absoluteFilePath();
        const QSize size = TemplateDocument::readSize(directory);
        if (size == screenSize)
            m_templateList->addItem(directories.at(i).fileName(), directory);
        else if (size.isEmpty())
            buildingTemplate = true;  // 目录已建但 template.json 还没写完，稍后补扫
    }
    const int previousIndex = m_templateList->findData(previousDirectory);
    if (previousIndex >= 0) m_templateList->setCurrentIndex(previousIndex);
    qInfo().noquote() << QStringLiteral("[模板] 目录扫描完成：匹配 %1 套 / 共 %2 个目录")
                             .arg(m_templateList->count())
                             .arg(directories.size());
    m_templateSignature = templateDirectorySignature();
    checkTemplateChanges();
    if (buildingTemplate && m_templateRetries < 3) {
        ++m_templateRetries;
        QTimer::singleShot(1200, this, &MainWindow::scanTemplates);
    } else {
        m_templateRetries = 0;
    }
}

// 模板目录签名：目录数量 + 每个模板目录及其 template.json、back.png 的修改时间与大小
// 覆盖新增/删除模板目录，以及 AI 改写已有模板内容的情况
QString MainWindow::templateDirectorySignature() const
{
    const QDir root(m_settings.templatesRoot());
    const QFileInfoList directories = root.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name);
    QString signature = QString::number(directories.size());
    for (int i = 0; i < directories.size(); ++i) {
        const QDir directory(directories.at(i).absoluteFilePath());
        const QFileInfo json(directory.absoluteFilePath(QStringLiteral("template.json")));
        const QFileInfo back(directory.absoluteFilePath(QStringLiteral("back.png")));
        signature += QLatin1Char('|');
        signature += QString::number(directories.at(i).lastModified().toMSecsSinceEpoch());
        signature += QLatin1Char(':');
        signature += QString::number(json.lastModified().toMSecsSinceEpoch());
        signature += QLatin1Char(':');
        signature += QString::number(json.size());
        signature += QLatin1Char(':');
        signature += QString::number(back.lastModified().toMSecsSinceEpoch());
        signature += QLatin1Char(':');
        signature += QString::number(back.size());
    }
    return signature;
}

void MainWindow::checkTemplateChanges()
{
    if (!m_templatePollTimer) {
        m_templatePollTimer = new QTimer(this);
        m_templatePollTimer->setInterval(3000);
        connect(m_templatePollTimer, &QTimer::timeout, this, &MainWindow::checkTemplateChanges);
        m_templatePollTimer->start();
        m_templateSignature = templateDirectorySignature();
        return;
    }
    if (templateDirectorySignature() == m_templateSignature) return;
    qInfo().noquote() << QStringLiteral("[模板] 检测到目录变化，重新扫描");
    scanTemplates();
}

bool MainWindow::loadTemplateDirectory(const QString &directory)
{
    TemplateDocument loaded;
    QString error;
    if (!loaded.load(directory, &error)) {
        QMessageBox::warning(this, QStringLiteral("打开模板"), error);
        return false;
    }
    m_document = loaded;
    m_animationFrame = 0;
    if (m_dynamicController) m_dynamicController->reset();
    m_width->setValue(loaded.width);
    m_height->setValue(loaded.height);
    updateAnimationTimer();
    updateWebAnimation();
    refreshPreview();
    m_settings.setValue(QStringLiteral("lastTemplate"), directory);
    m_settings.save();
    setStatus(QStringLiteral("已打开模板 %1").arg(loaded.name));
    return true;
}

void MainWindow::loadSelectedTemplate()
{
    if (m_templateList->currentIndex() >= 0)
        loadTemplateDirectory(m_templateList->currentData().toString());
}

void MainWindow::saveTemplate()
{
    QString directory = m_document.directory();
    if (directory.isEmpty()) {
        if (m_templateList->currentIndex() < 0) {
            newTemplate();
            return;
        }
        directory = m_templateList->currentData().toString();
    }
    QString error;
    if (!m_document.save(directory, &error)) {
        QMessageBox::warning(this, QStringLiteral("保存模板"), error);
        return;
    }
    const QImage preview = ScreenRenderer::render(m_document, HardwareSnapshot::mock(), true);
    preview.save(QDir(directory).absoluteFilePath(QStringLiteral("total.png")));
    preview.save(QDir(directory).absoluteFilePath(QStringLiteral("preview.png")));
    m_settings.setScreenSize(m_preview->image().size());
    m_settings.save();
    scanTemplates();
    setStatus(QStringLiteral("模板已保存"));
}

void MainWindow::newTemplate()
{
    bool accepted = false;
    const QString name = QInputDialog::getText(this, QStringLiteral("新建模板"), QStringLiteral("模板名称"),
                                               QLineEdit::Normal, QStringLiteral("新模板"), &accepted).trimmed();
    if (!accepted || name.isEmpty()) return;
    if (name.contains(QRegExp(QStringLiteral("[\\/:*?\"<>|]")))) {
        QMessageBox::warning(this, QStringLiteral("新建模板"), QStringLiteral("名称包含无效字符。"));
        return;
    }
    QDir root(m_settings.templatesRoot());
    const QString directory = root.absoluteFilePath(name);
    if (QFile::exists(directory)) {
        QMessageBox::warning(this, QStringLiteral("新建模板"), QStringLiteral("同名模板已存在。"));
        return;
    }
    m_document = TemplateDocument::createDefault(name);
    m_document.width = m_width->value();
    m_document.height = m_height->value();
    QImage background(m_document.width, m_document.height, QImage::Format_ARGB32);
    background.fill(QColor(12, 20, 30));
    m_document.setBackground(background);
    QString error;
    if (!m_document.save(directory, &error)) {
        QMessageBox::warning(this, QStringLiteral("新建模板"), error);
        return;
    }
    scanTemplates();
    m_templateList->setCurrentIndex(m_templateList->findText(name));
    loadSelectedTemplate();
}

void MainWindow::openEditor()
{
    EditorDialog dialog(&m_document, this);
    if (dialog.exec() == QDialog::Accepted) {
        m_dynamicController->reset();
        updateAnimationTimer();
        updateWebAnimation();
        refreshPreview();
    }
}

void MainWindow::deleteTemplate()
{
    if (m_templateList->currentIndex() < 0) return;
    const QString directory = m_templateList->currentData().toString();
    if (QMessageBox::question(this, QStringLiteral("删除模板"), QStringLiteral("确定删除当前模板及其资源吗？")) != QMessageBox::Yes)
        return;
    const QString root = QDir::cleanPath(m_settings.templatesRoot()) + QLatin1Char('/');
    if (!QDir::cleanPath(directory).startsWith(root, Qt::CaseInsensitive) || !QDir(directory).removeRecursively()) {
        QMessageBox::warning(this, QStringLiteral("删除模板"), QStringLiteral("模板删除失败。"));
        return;
    }
    m_document = TemplateDocument::createDefault();
    m_dynamicController->reset();
    updateWebAnimation();
    scanTemplates();
    refreshPreview();
}

void MainWindow::refreshPorts()
{
    if (!m_portList) return;
    const QString previous = m_settings.value(QStringLiteral("serialPort")).toString();
    m_portList->clear();
    const QList<QSerialPortInfo> ports = SerialTransport::availablePorts();
    for (int i = 0; i < ports.size(); ++i)
        m_portList->addItem(ports.at(i).portName());
    if (!previous.isEmpty()) m_portList->setCurrentText(previous);
}

void MainWindow::connectDevice()
{
    if (m_firmwareService->isRunning()) {
        QMessageBox::information(this, QStringLiteral("连接设备"), QStringLiteral("固件升级正在进行，请等待升级完成。"));
        return;
    }
    m_dynamicController->reset();
    TcpTransport *existingTcp = qobject_cast<TcpTransport *>(m_transport);
    if (m_transport && (m_transport->isOpen() || (existingTcp && existingTcp->isListening()))) {
        m_sendQueue->setTransport(0);
        m_transport->close();
        delete m_transport;
        m_transport = 0;
        m_deviceStatus->setText(QStringLiteral("设备未连接"));
        if (m_connectButton) m_connectButton->setText(QStringLiteral("连接设备"));
        qInfo().noquote() << QStringLiteral("设备已断开连接");
        return;
    }
    if (m_transport) {
        m_sendQueue->setTransport(0);
        m_transport->close();
        delete m_transport;
        m_transport = 0;
    }
    const QString transportType = m_transportType->currentData().toString();
    if (transportType == QStringLiteral("wifi"))
        m_transport = new TcpTransport(static_cast<quint16>(m_wifiPort->value()), this);
    else if (transportType == QStringLiteral("usb-hid"))
        m_transport = new HidTransport(0x2e8a, 0x000a, this);
    else
        m_transport = new SerialTransport(m_portList->currentText(), this);
    const QString target = m_transport->description();
    QString error;
    if (!m_transport->open(&error)) {
        qWarning().noquote() << QStringLiteral("设备连接失败，%1：%2").arg(target, error);
        QMessageBox::warning(this, QStringLiteral("连接设备"), error);
        delete m_transport;
        m_transport = 0;
        m_deviceStatus->setText(QStringLiteral("设备未连接"));
        if (m_connectButton) m_connectButton->setText(QStringLiteral("连接设备"));
        return;
    }
    m_sendQueue->setTransport(m_transport);
    m_deviceStatus->setText(m_transport->description());
    if (m_connectButton) m_connectButton->setText(QStringLiteral("断开设备"));
    qInfo().noquote() << QStringLiteral("设备连接成功：%1").arg(m_transport->description());

    if (transportType == QStringLiteral("wifi")) {
        TcpTransport *tcp = static_cast<TcpTransport *>(m_transport);
        connect(tcp, &TcpTransport::clientConnected, this, [this](const QString &peer) {
            m_deviceStatus->setText(QStringLiteral("WiFi 已连接：%1").arg(peer));
            qInfo().noquote() << QStringLiteral("[WiFi] 设备已连接：%1").arg(peer);
            if (m_dynamicController) m_dynamicController->reset();
            applyPreferences();
            syncBackground();
        });
        connect(tcp, &TcpTransport::clientDisconnected, this, [this]() {
            if (m_transport)
                m_deviceStatus->setText(m_transport->description());
            qWarning().noquote() << QStringLiteral("[WiFi] 设备断开，等待重连");
        });
    } else {
        applyPreferences();
    }
}

void MainWindow::syncBackground()
{
    if (!m_transport || !m_transport->isOpen()) {
        QMessageBox::information(this, QStringLiteral("同步"), QStringLiteral("请先连接副屏。"));
        return;
    }
    m_dynamicController->synchronize(m_document, m_snapshot);
}

void MainWindow::upgradeFirmware()
{
    if (m_firmwareService->isRunning()) {
        QMessageBox::information(this, QStringLiteral("固件升级"), QStringLiteral("固件升级已经在进行。"));
        return;
    }
    if (!m_transport || !m_transport->isOpen()) {
        QMessageBox::information(this, QStringLiteral("固件升级"), QStringLiteral("请先连接副屏。"));
        return;
    }
    const QString firmwareFile = QFileDialog::getOpenFileName(
        this, QStringLiteral("选择 UF2 固件"), QString(), QStringLiteral("UF2 固件 (*.uf2)"));
    if (firmwareFile.isEmpty()) return;

    m_dynamicController->reset();
    m_firmwareService->start(m_transport, firmwareFile);
    if (m_transport && !m_transport->isOpen()) {
        m_sendQueue->setTransport(0);
        if (m_firmwareService->isRunning())
            m_deviceStatus->setText(QStringLiteral("正在等待 RPI-RP2 启动盘"));
    }
}

void MainWindow::firmwareFinished(bool success, const QString &message)
{
    if (m_transport && !m_transport->isOpen()) {
        m_sendQueue->setTransport(0);
        m_deviceStatus->setText(success ? QStringLiteral("固件已复制，请重新连接设备")
                                       : QStringLiteral("设备未连接"));
    }
    setStatus(message);
    if (success)
        QMessageBox::information(this, QStringLiteral("固件升级"), message);
    else {
        qWarning().noquote() << QStringLiteral("固件升级失败：%1").arg(message);
        QMessageBox::warning(this, QStringLiteral("固件升级"), message);
    }
}

void MainWindow::applyPreferences()
{
    QString error;
    if (!TemplateDocument::validateSize(m_width->value(), m_height->value(), &error)) {
        QMessageBox::warning(this, QStringLiteral("首选项"), error);
        return;
    }
    if (m_autoStart->isChecked() != AutoStart::isEnabled()) {
        QString autoStartError;
        if (!AutoStart::setEnabled(m_autoStart->isChecked(), &autoStartError)) {
            QMessageBox::warning(this, QStringLiteral("开机自启动"), autoStartError);
            m_autoStart->setChecked(AutoStart::isEnabled());
        }
    }
    if (m_systemTray->isChecked() && !QSystemTrayIcon::isSystemTrayAvailable()) {
        QMessageBox::warning(this, QStringLiteral("系统托盘"), QStringLiteral("当前系统没有可用的通知区域。"));
        m_systemTray->setChecked(false);
    }
    setTrayEnabled(m_systemTray->isChecked());

    m_settings.setValue(QStringLiteral("transport"), m_transportType->currentData());
    m_settings.setValue(QStringLiteral("serialPort"), m_portList->currentText());
    m_settings.setValue(QStringLiteral("brightness"), m_brightness->value());
    m_settings.setValue(QStringLiteral("weatherKey"), m_weatherKey->text());
    m_settings.setValue(QStringLiteral("cityName"), m_city->text());
    m_settings.setValue(QStringLiteral("weatherProvider"), m_weatherProvider->currentData());
    m_settings.setValue(QStringLiteral("caiyunKey"), m_caiyunKey->text());
    m_settings.setValue(QStringLiteral("caiyunLocation"), m_caiyunLocation->text());
    m_settings.setValue(QStringLiteral("systemTray"), m_systemTray->isChecked());
    m_settings.setValue(QStringLiteral("autoStart"), m_autoStart->isChecked());
    m_settings.setScreenSize(QSize(m_width->value(), m_height->value()));
    if (!m_settings.save(&error))
        QMessageBox::warning(this, QStringLiteral("首选项"), error);
    else
        setStatus(QStringLiteral("首选项已保存"));
}

QString MainWindow::updateServerUrl() const
{
    QString url = m_settings.value(QStringLiteral("forumServerUrl"),
                                   QStringLiteral("https://pcbneo.com/cleverMonitor"))
                      .toString().trimmed();
    while (url.endsWith(QLatin1Char('/'))) url.chop(1);
    return url;
}

void MainWindow::checkForUpdates()
{
    startUpdateCheck(true);
}

void MainWindow::autoCheckUpdates()
{
    startUpdateCheck(false);
}

void MainWindow::startUpdateCheck(bool manual)
{
    if (m_updateBusy) return;
    m_updateBusy = true;
    m_updateManual = manual;
    if (manual && m_updateStatus)
        m_updateStatus->setText(QStringLiteral("正在检查更新..."));
    m_updateChecker->check(updateServerUrl(), QCoreApplication::applicationVersion());
}

void MainWindow::promptUpdate(const QString &version, const QString &downloadUrl,
                              const QString &notes)
{
    QMessageBox box(this);
    box.setWindowTitle(QStringLiteral("检查更新"));
    box.setIcon(QMessageBox::Information);
    QString text = QStringLiteral("发现新版本 %1（当前版本 %2）。")
                       .arg(version, QCoreApplication::applicationVersion());
    if (!notes.trimmed().isEmpty())
        text += QStringLiteral("\n\n更新内容：\n%1").arg(notes.trimmed());
    box.setText(text);
    QPushButton *downloadButton = box.addButton(QStringLiteral("下载更新"), QMessageBox::AcceptRole);
    QPushButton *skipButton = box.addButton(QStringLiteral("跳过此版本"), QMessageBox::RejectRole);
    box.exec();

    if (box.clickedButton() == downloadButton) {
        if (!downloadUrl.isEmpty()) {
            QDesktopServices::openUrl(QUrl(downloadUrl));
        } else {
            QMessageBox::information(this, QStringLiteral("检查更新"),
                QStringLiteral("服务器未提供下载地址，请前往论坛查看最新版本。"));
        }
    } else if (box.clickedButton() == skipButton) {
        m_settings.setValue(QStringLiteral("skippedVersion"), version);
        m_settings.save();
    }
}

void MainWindow::sendingFinished(bool success, const QString &message)
{
    statusBar()->showMessage(message, 5000);
    if (!success) {
        qWarning().noquote() << QStringLiteral("数据发送失败：%1").arg(message);
        m_deviceStatus->setText(QStringLiteral("发送失败"));
    }
}

void MainWindow::setStatus(const QString &text)
{
    statusBar()->showMessage(text, 4000);
}

void MainWindow::setTrayEnabled(bool enabled)
{
    if (!enabled) {
        if (m_trayIcon) m_trayIcon->hide();
        return;
    }
    if (!QSystemTrayIcon::isSystemTrayAvailable()) return;
    if (!m_trayIcon) {
        m_trayIcon = new QSystemTrayIcon(QIcon(QStringLiteral(":/images/logo.png")), this);
        m_trayIcon->setToolTip(QStringLiteral("CleverMonitor"));
        QMenu *menu = new QMenu(this);
        QAction *showAction = menu->addAction(QStringLiteral("显示主窗口"));
        QAction *quitAction = menu->addAction(QStringLiteral("退出"));
        m_trayIcon->setContextMenu(menu);
        connect(showAction, &QAction::triggered, this, [this]() {
            showNormal();
            raise();
            activateWindow();
        });
        connect(quitAction, &QAction::triggered, this, &MainWindow::quitApplication);
        connect(m_trayIcon, &QSystemTrayIcon::activated, this,
                [this](QSystemTrayIcon::ActivationReason reason) {
            if (reason == QSystemTrayIcon::Trigger || reason == QSystemTrayIcon::DoubleClick) {
                showNormal();
                raise();
                activateWindow();
            }
        });
    }
    m_trayIcon->show();
}

void MainWindow::quitApplication()
{
    m_quitting = true;
    if (isVisible())
        close();
    else
        shutdown();
    QApplication::quit();
}

void MainWindow::shutdown()
{
    if (m_shutdown) return;
    m_shutdown = true;
    if (m_previewTimer) m_previewTimer->stop();
    if (m_webMirror) m_webMirror->stop();
    if (m_firmwareService) m_firmwareService->cancel();
    if (m_sensorProvider) m_sensorProvider->stop();
    if (m_sendQueue) {
        m_sendQueue->cancel();
        m_sendQueue->setTransport(0);
    }
    m_settings.save();
    if (m_transport) m_transport->close();
    if (m_trayIcon) m_trayIcon->hide();
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    if (!m_quitting && m_systemTray && m_systemTray->isChecked()
        && m_trayIcon && m_trayIcon->isVisible()) {
        hide();
        event->ignore();
        if (!m_trayNoticeShown) {
            m_trayNoticeShown = true;
            m_trayIcon->showMessage(QStringLiteral("CleverMonitor"),
                                    QStringLiteral("程序仍在后台运行，可从托盘菜单退出。"),
                                    QSystemTrayIcon::Information, 3000);
        }
        return;
    }
    shutdown();
    QMainWindow::closeEvent(event);
}
