#include "SensorProvider.h"

#include <QCoreApplication>
#include <QDebug>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QTextStream>
#include <QProcess>
#include <QSettings>
#include <QStandardPaths>
#include <QSysInfo>
#include <QTimer>
#include <QVector>

#ifdef Q_OS_WIN
#include <windows.h>
#endif

#include <functional>

#include "NativeSensorBackend.h"
#include "PresentMonFps.h"
#include "SensorParsers.h"

namespace {
const char *const statisticKeys[] = {
    "cpu温度", "cpu使用率", "cpu频率", "cpu功耗",
    "显卡温度", "显卡使用率", "显卡频率", "显卡功耗"
};

// 多源采集：每个渠道（LHM 桥接 / 原生+MSR / nvidia-smi）各自保留一份快照，
// 再由这里做一致性校验后融合，避免单一路径失效或抖动导致读数不可信。
struct MergeSource {
    const HardwareSnapshot *snapshot;
    int priority;
};

#ifdef Q_OS_WIN
// SensorBridge 是 .NET 程序，缺 .NET Framework 4.x 时会弹「.NET Framework 初始化错误」。
// 这里通过注册表判断 4.x 运行库是否存在，缺失时交给界面引导用户下载安装。
bool isDotNetFramework4Installed()
{
    QSettings full(QStringLiteral("HKEY_LOCAL_MACHINE\\SOFTWARE\\Microsoft\\NET Framework Setup\\NDP\\v4\\Full"),
                   QSettings::NativeFormat);
    if (full.contains(QStringLiteral("Release"))) return true;
    QSettings client(QStringLiteral("HKEY_LOCAL_MACHINE\\SOFTWARE\\Microsoft\\NET Framework Setup\\NDP\\v4\\Client"),
                     QSettings::NativeFormat);
    return client.contains(QStringLiteral("Install")) || client.contains(QStringLiteral("Version"));
}
#endif

bool isNumericVariant(const QVariant &value)
{
    switch (value.type()) {
    case QVariant::Int:
    case QVariant::UInt:
    case QVariant::LongLong:
    case QVariant::ULongLong:
    case QVariant::Double:
        return true;
    default:
        return false;
    }
}

// 不同指标允许的源间偏差：差值在容差内视为一致，取加权平均；超出则只采用高优先源。
double metricTolerance(const QString &key, double reference)
{
    if (key.contains(QStringLiteral("温度"))) return 5.0;
    if (key.contains(QStringLiteral("功耗"))) return qMax(5.0, qAbs(reference) * 0.15);
    if (key.contains(QStringLiteral("使用率")) || key.contains(QStringLiteral("占用率"))) return 5.0;
    if (key.contains(QStringLiteral("频率")) || key.contains(QStringLiteral("clock"), Qt::CaseInsensitive))
        return 500.0;
    if (key.contains(QStringLiteral("风扇"))) return 10.0;
    if (key.contains(QStringLiteral("memory"), Qt::CaseInsensitive) || key.contains(QStringLiteral("内存")))
        return qMax(64.0, qAbs(reference) * 0.05);
    return qMax(1.0, qAbs(reference) * 0.1);
}

void mergeSnapshots(const QVector<MergeSource> &sources, HardwareSnapshot &output)
{
    QStringList keys;
    for (int s = 0; s < sources.size(); ++s) {
        const QHash<QString, QVariant> &values = sources.at(s).snapshot->all();
        for (QHash<QString, QVariant>::const_iterator it = values.constBegin();
             it != values.constEnd(); ++it) {
            if (!keys.contains(it.key())) keys.append(it.key());
        }
    }

    struct Candidate {
        int priority;
        QVariant value;
    };

    for (int k = 0; k < keys.size(); ++k) {
        const QString &key = keys.at(k);
        QVector<Candidate> candidates;
        for (int s = 0; s < sources.size(); ++s) {
            const HardwareSnapshot *snapshot = sources.at(s).snapshot;
            if (!snapshot->contains(key)) continue;
            const QVariant value = snapshot->value(key);
            if (!isNumericVariant(value) && value.toString().trimmed().isEmpty()) continue;
            Candidate candidate;
            candidate.priority = sources.at(s).priority;
            candidate.value = value;
            candidates.append(candidate);
        }
        if (candidates.isEmpty()) continue;

        // 文本类（型号/名称等）：采用优先级最高的源
        if (!isNumericVariant(candidates.first().value)) {
            output.set(key, candidates.first().value);
            continue;
        }

        const double primary = candidates.first().value.toDouble();
        const double tolerance = metricTolerance(key, primary);
        double weight = 0.0;
        double sum = 0.0;
        for (int c = 0; c < candidates.size(); ++c) {
            const double value = candidates.at(c).value.toDouble();
            if (qAbs(value - primary) > tolerance) continue; // 偏差过大，判定为异常源并丢弃
            const double w = static_cast<double>(candidates.at(c).priority);
            weight += w;
            sum += value * w;
        }
        output.set(key, weight > 0.0 ? sum / weight : primary);
    }
}

#ifdef Q_OS_WIN
// PawnIO 是 LibreHardwareMonitor 0.9.6 读取 CPU MSR 所需的内核驱动。
// 官方下载仅提供海外地址（GitHub），pawnio.eu 的下载按钮也只是跳转到该地址。
bool isPawnIoInstalled()
{
    QSettings uninstall(QStringLiteral("HKEY_LOCAL_MACHINE\\SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\PawnIO"),
                        QSettings::NativeFormat);
    if (!uninstall.value(QStringLiteral("InstallLocation")).toString().isEmpty())
        return true;
    SC_HANDLE manager = OpenSCManagerW(nullptr, nullptr, SC_MANAGER_CONNECT);
    if (manager == nullptr) return false;
    SC_HANDLE service = OpenServiceW(manager, L"PawnIO", SERVICE_QUERY_STATUS);
    const bool installed = service != nullptr;
    if (service != nullptr) CloseServiceHandle(service);
    CloseServiceHandle(manager);
    return installed;
}

// 运行时发现缺少 PawnIO 时自动下载并静默安装，完成后回调重启传感器桥接。
class PawnIoProvisioner : public QObject
{
public:
    explicit PawnIoProvisioner(const std::function<void()> &onInstalled, QObject *parent = 0)
        : QObject(parent), m_urlIndex(0), m_active(false), m_onInstalled(onInstalled)
    {
    }

    ~PawnIoProvisioner()
    {
        if (m_download.state() != QProcess::NotRunning) {
            m_download.kill();
            m_download.waitForFinished(300);
        }
        // 安装程序不打断，避免驱动安装到一半
        if (m_installer.state() != QProcess::NotRunning)
            m_installer.waitForFinished(3000);
    }

    void ensureInstalled()
    {
        if (m_active) return;
        if (isPawnIoInstalled()) {
            qWarning().noquote() << QStringLiteral("[PawnIO] 驱动已安装");
            return;
        }
        m_active = true;

        // 允许完全离线：把 PawnIO_setup.exe 放在程序目录即可优先使用
        const QString local = QDir(QCoreApplication::applicationDirPath())
                                  .absoluteFilePath(QStringLiteral("PawnIO_setup.exe"));
        if (QFileInfo(local).isFile()) {
            qWarning().noquote() << QStringLiteral("[PawnIO] 使用随包安装程序");
            install(local);
            return;
        }

        const QString official = QStringLiteral(
            "https://github.com/namazso/PawnIO.Setup/releases/latest/download/PawnIO_setup.exe");
        m_urls.clear();
        const QString custom = QString::fromLocal8Bit(qgetenv("CLEVER_MONITOR_PAWNIO_URL"));
        if (!custom.isEmpty()) m_urls.append(custom);
        m_urls << official
               << QStringLiteral("https://gh-proxy.com/") + official   // 大陆可用镜像（备用）
               << QStringLiteral("https://ghfast.top/") + official;
        m_urlIndex = 0;
        tryNextUrl();
    }

private:
    void tryNextUrl()
    {
        if (m_urlIndex >= m_urls.size()) {
            qWarning().noquote() << QStringLiteral("[PawnIO] 下载失败，CPU 温度/功耗回退到 MSR 或 ACPI 通道");
            m_active = false;
            return;
        }
        const QString url = m_urls.at(m_urlIndex++);
        QDir().mkpath(downloadDir());
        m_target = QDir(downloadDir()).absoluteFilePath(QStringLiteral("PawnIO_setup.exe"));
        QFile::remove(m_target);
        qWarning().noquote() << QStringLiteral("[PawnIO] 下载驱动安装程序：%1").arg(url);

        const QString curl = QStandardPaths::findExecutable(QStringLiteral("curl"));
        QString program;
        QStringList arguments;
        if (!curl.isEmpty()) {
            program = curl;
            arguments << QStringLiteral("-L") << QStringLiteral("--fail")
                      << QStringLiteral("--connect-timeout") << QStringLiteral("15")
                      << QStringLiteral("--max-time") << QStringLiteral("300")
                      << QStringLiteral("-o") << m_target << url;
        } else {
            program = QStringLiteral("powershell");
            arguments << QStringLiteral("-NoProfile") << QStringLiteral("-NonInteractive")
                      << QStringLiteral("-Command")
                      << QStringLiteral("Invoke-WebRequest -UseBasicParsing -TimeoutSec 120 -Uri '%1' -OutFile '%2'")
                             .arg(url, m_target);
        }
        m_download.disconnect(this);
        m_download.setProgram(program);
        m_download.setArguments(arguments);
        m_download.start(QIODevice::ReadOnly);
        if (!m_download.waitForStarted(3000)) {
            tryNextUrl();
            return;
        }
        connect(&m_download, static_cast<void (QProcess::*)(int, QProcess::ExitStatus)>(&QProcess::finished),
                this, [this](int exitCode, QProcess::ExitStatus) {
            const QFileInfo info(m_target);
            if (exitCode == 0 && info.isFile() && info.size() > 1024 * 1024)
                install(m_target);
            else
                tryNextUrl();
        });
    }

    void install(const QString &path)
    {
        qWarning().noquote() << QStringLiteral("[PawnIO] 静默安装驱动：%1").arg(path);
        m_installer.disconnect(this);
        m_installer.setProgram(path);
        m_installer.setArguments(QStringList() << QStringLiteral("-install") << QStringLiteral("-silent"));
        m_installer.setWorkingDirectory(QFileInfo(path).absolutePath());
        m_installer.start(QIODevice::ReadOnly);
        if (!m_installer.waitForStarted(5000)) {
            qWarning().noquote() << QStringLiteral("[PawnIO] 无法启动安装程序（需要管理员权限）");
            m_active = false;
            return;
        }
        connect(&m_installer, static_cast<void (QProcess::*)(int, QProcess::ExitStatus)>(&QProcess::finished),
                this, [this](int exitCode, QProcess::ExitStatus) {
            const bool ok = isPawnIoInstalled();
            qWarning().noquote() << (ok
                ? QStringLiteral("[PawnIO] 驱动安装完成")
                : QStringLiteral("[PawnIO] 驱动安装失败，退出码 %1").arg(exitCode));
            m_active = false;
            if (ok && m_onInstalled) m_onInstalled();
        });
    }

    static QString downloadDir()
    {
        return QDir(QStandardPaths::writableLocation(QStandardPaths::TempLocation))
            .absoluteFilePath(QStringLiteral("CleverMonitor"));
    }

    QStringList m_urls;
    int m_urlIndex;
    bool m_active;
    std::function<void()> m_onInstalled;
    QProcess m_download;
    QProcess m_installer;
    QString m_target;
};
#endif

class SystemSensorProvider : public SensorProvider
{
public:
    explicit SystemSensorProvider(QObject *parent = 0)
        : SensorProvider(parent), m_backend(createNativeSensorBackend()), m_running(false),
          m_intentionalBridgeRestart(false), m_bridgeDependencyWarned(false)
    {
        m_timer.setInterval(1500);
        connect(&m_timer, &QTimer::timeout, this, [this]() { poll(); });
        m_bridgeRestart.setSingleShot(true);
        m_bridgeRestart.setInterval(5000);
        connect(&m_bridgeRestart, &QTimer::timeout, this, [this]() { startBridge(); });
        m_nvidiaTimeout.setSingleShot(true);
        m_nvidiaTimeout.setInterval(5000);
        connect(&m_nvidiaTimeout, &QTimer::timeout, this, [this]() {
            if (m_nvidia.state() != QProcess::NotRunning) m_nvidia.kill();
        });
        m_nvidiaTimer.setInterval(3000);
        connect(&m_nvidiaTimer, &QTimer::timeout, this, [this]() { startNvidiaQuery(); });
#ifdef Q_OS_WIN
        m_pawnIo = new PawnIoProvisioner([this]() { restartBridgeAfterInstall(); }, this);
#endif
        connect(&m_bridge, &QProcess::readyReadStandardOutput, this, [this]() { readBridge(); });
        connect(&m_bridge, static_cast<void (QProcess::*)(int, QProcess::ExitStatus)>(&QProcess::finished),
                this, [this](int exitCode, QProcess::ExitStatus) {
            if (!m_running) return;
            if (m_intentionalBridgeRestart) {
                m_intentionalBridgeRestart = false;
                m_bridgeRestart.start();
                return;
            }
            if (exitCode != 0) {
                qWarning().noquote() << QStringLiteral("高级传感器桥接非零退出，退出码 %1").arg(exitCode);
                emit statusChanged(QStringLiteral("高级传感器桥接已退出，基础采集继续运行"));
            }
            m_bridgeRestart.start();
        });
        connect(&m_nvidia, static_cast<void (QProcess::*)(int, QProcess::ExitStatus)>(&QProcess::finished),
                this, [this](int exitCode, QProcess::ExitStatus) {
            m_nvidiaTimeout.stop();
            if (m_running && exitCode == 0 &&
                SensorParsers::applyNvidiaSmiCsv(m_nvidia.readAllStandardOutput(), m_nvidiaSnapshot))
                m_nvidiaClock.restart();        });
    }

    ~SystemSensorProvider()
    {
        stop();
        delete m_backend;
    }

    void start()
    {
        if (m_running) return;
        m_running = true;
        if (qgetenv("CLEVER_MONITOR_DISABLE_EXTERNAL_SENSORS") != "1") {
            startBridge();
            startNvidiaQuery();
            m_nvidiaTimer.start();
#ifdef Q_OS_WIN
            // 运行时发现缺少 PawnIO（LHM 读取 CPU MSR 所需）则自动下载安装
            m_pawnIo->ensureInstalled();
#endif
        }
        poll();
        m_timer.start();
    }

    void stop()
    {
        if (!m_running) return;
        m_running = false;
        m_timer.stop();
        m_bridgeRestart.stop();
        m_nvidiaTimer.stop();
        m_nvidiaTimeout.stop();
        if (m_bridge.state() != QProcess::NotRunning) {
            m_bridge.terminate();
            if (!m_bridge.waitForFinished(200)) m_bridge.kill();
        }
        if (m_nvidia.state() != QProcess::NotRunning) {
            m_nvidia.kill();
            m_nvidia.waitForFinished(200);
        }
        // 停止后清空各源快照，避免下次启动时旧数据参与融合
        m_bridgeSnapshot = HardwareSnapshot();
        m_nvidiaSnapshot = HardwareSnapshot();
        m_bridgeClock.invalidate();
        m_nvidiaClock.invalidate();
        PresentMonFps::shutdown();
    }

    HardwareSnapshot snapshot() const { return m_snapshot; }

    QString description() const
    {
#ifdef Q_OS_WIN
        return QStringLiteral("多源融合采集：原生性能计数器 + WinRing0 MSR 直读 + ACPI 热区兜底；LibreHardwareMonitor 与 nvidia-smi 可用时交叉校验后取更可信值；PresentMon 提供帧率");
#elif defined(Q_OS_LINUX)
        return QStringLiteral("Linux /proc、/sys 与 nvidia-smi 采集");
#elif defined(Q_OS_MAC)
        return QStringLiteral("macOS 原生 CPU、内存与网络采集；高级 GPU 指标降级");
#else
        return QStringLiteral("当前平台提供基础日期数据");
#endif
    }

    void resetExtrema()
    {
        m_extrema.clear();
        for (size_t i = 0; i < sizeof(statisticKeys) / sizeof(statisticKeys[0]); ++i) {
            const QString key = QString::fromUtf8(statisticKeys[i]);
            m_snapshot.remove(key + QStringLiteral(".min"));
            m_snapshot.remove(key + QStringLiteral(".max"));
        }
        emit updated(m_snapshot);
    }

private:
    void poll()
    {
        if (!m_running) return;
        m_backend->poll(m_nativeSnapshot);

        // 多源融合：桥接与 nvidia-smi 的数据有各自刷新周期，超时未更新则不再参与。
        // 持续模式下 SensorBridge 首次输出需 15-20 秒（LibreHardwareMonitor 初始化），
        // 有效期设置为 30 秒，确保初始化期间和刷新间隙数据仍可参与合并。
        QVector<MergeSource> sources;
        if (m_bridgeClock.isValid() && m_bridgeClock.elapsed() < 30000) {
            MergeSource source = { &m_bridgeSnapshot, 3 };
            sources.append(source);
        }
        if (m_nvidiaClock.isValid() && m_nvidiaClock.elapsed() < 9000) {
            MergeSource source = { &m_nvidiaSnapshot, 3 };
            sources.append(source);
        }
        MergeSource nativeSource = { &m_nativeSnapshot, 2 };
        sources.append(nativeSource);

        m_snapshot = HardwareSnapshot();
        mergeSnapshots(sources, m_snapshot);

        SensorParsers::updateDate(m_snapshot, QDateTime::currentDateTime());
        const double fps = PresentMonFps::readFps();
        if (fps > 0)
            m_snapshot.set(QStringLiteral("游戏帧率"), fps);
        updateExtrema();
        emit updated(m_snapshot);
    }

    void updateExtrema()
    {
        for (size_t i = 0; i < sizeof(statisticKeys) / sizeof(statisticKeys[0]); ++i) {
            const QString key = QString::fromUtf8(statisticKeys[i]);
            bool ok = false;
            const double value = m_snapshot.number(key, &ok);
            if (!ok) continue;
            if (!m_extrema.contains(key)) {
                m_extrema.insert(key, QPair<double, double>(value, value));
            } else {
                QPair<double, double> &range = m_extrema[key];
                range.first = qMin(range.first, value);
                range.second = qMax(range.second, value);
            }
            const QPair<double, double> range = m_extrema.value(key);
            m_snapshot.set(key + QStringLiteral(".min"), range.first);
            m_snapshot.set(key + QStringLiteral(".max"), range.second);
        }
    }

    QString bridgePath() const
    {
        const QString configured = QString::fromLocal8Bit(qgetenv("CLEVER_MONITOR_SENSOR_BRIDGE"));
        QStringList candidates;
        if (!configured.isEmpty()) candidates.append(configured);
        const QString appDir = QCoreApplication::applicationDirPath();
        candidates << QDir(appDir).absoluteFilePath(QStringLiteral("sensor-bridge/SensorBridge.exe"))
                   << QDir(appDir).absoluteFilePath(QStringLiteral("../sensor-bridge/SensorBridge.exe"))
                   << QDir(appDir).absoluteFilePath(QStringLiteral("../../clever-monitor-src/sensor-bridge/SensorBridge.exe"))
                   << QDir::current().absoluteFilePath(QStringLiteral("sensor-bridge/SensorBridge.exe"));
        for (int i = 0; i < candidates.size(); ++i)
            if (QFileInfo(candidates.at(i)).isFile()) return QFileInfo(candidates.at(i)).absoluteFilePath();
        return QString();
    }

#ifdef Q_OS_WIN
    // PawnIO 安装完成后重启桥接，让 LibreHardwareMonitor 重新初始化并读取 CPU MSR
    void restartBridgeAfterInstall()
    {
        if (!m_running) return;
        emit statusChanged(QStringLiteral("PawnIO 驱动已安装，正在重启传感器桥接"));
        m_intentionalBridgeRestart = true;
        if (m_bridge.state() != QProcess::NotRunning) {
            m_bridge.terminate();
            if (!m_bridge.waitForFinished(500)) m_bridge.kill();
        }
        m_bridgeRestart.start();
    }
#endif

    void startBridge()
    {
#ifdef Q_OS_WIN
        if (!m_running || m_bridge.state() != QProcess::NotRunning || QSysInfo::windowsVersion() < QSysInfo::WV_VISTA)
            return;
        const QString executable = bridgePath();
        if (executable.isEmpty()) {
            qWarning().noquote() << QStringLiteral("未找到高级传感器桥接程序，跳过高级指标采集");
            return;
        }
        if (!isDotNetFramework4Installed()) {
            // 缺 .NET Framework 4.x 时 SensorBridge 会直接弹初始化错误，反复启动没有意义
            if (!m_bridgeDependencyWarned) {
                m_bridgeDependencyWarned = true;
                qWarning().noquote() << QStringLiteral("未安装 .NET Framework 4.x，SensorBridge 无法运行");
                emit statusChanged(QStringLiteral("缺少 .NET Framework 4.x，高级传感器指标不可用"));
                emit dependencyMissing(
                    QStringLiteral("高级传感器桥接 SensorBridge 需要 .NET Framework 4.x，"
                                   "当前系统未安装，CPU 温度/功耗、显卡占用率等高级指标将显示为 --。"),
                    QStringLiteral("https://go.microsoft.com/fwlink/?linkid=2088631"));
            }
            return;
        }
        m_bridgeBuffer.clear();
        m_bridge.setProgram(executable);
        m_bridge.setWorkingDirectory(QFileInfo(executable).absolutePath());
        m_bridge.start(QIODevice::ReadWrite);
#else
        return;
#endif
    }

    void readBridge()
    {
        m_bridgeBuffer.append(m_bridge.readAllStandardOutput());
        if (m_bridgeBuffer.size() > 1024 * 1024) {
            m_bridgeBuffer.clear();
            return;
        }
        int newline = -1;
        while ((newline = m_bridgeBuffer.indexOf('\n')) >= 0) {
            QByteArray rawLine = m_bridgeBuffer.left(newline).trimmed();
            m_bridgeBuffer.remove(0, newline + 1);
            if (rawLine.isEmpty()) continue;

            // 先尝试直接 UTF-8 解析；失败则按 GBK(CP936) 解码再重解析
            // （SensorBridge 设置了 UTF-8 输出但管道中文编码可能不匹配）
            QJsonParseError parseError;
            QJsonDocument::fromJson(rawLine, &parseError);
            if (parseError.error != QJsonParseError::NoError) {
                QString gbkStr = QString::fromLocal8Bit(rawLine);
                rawLine = gbkStr.toUtf8();
            }

            if (SensorParsers::applySensorBridgeJson(rawLine, m_bridgeSnapshot))
                m_bridgeClock.restart();
        }
    }

    void startNvidiaQuery()
    {
        if (!m_running || m_nvidia.state() != QProcess::NotRunning) return;
        const QString executable = QStandardPaths::findExecutable(QStringLiteral("nvidia-smi"));
        if (executable.isEmpty()) return;
        m_nvidia.setProgram(executable);
        m_nvidia.setArguments(QStringList()
            << QStringLiteral("--query-gpu=name,temperature.gpu,utilization.gpu,clocks.sm,power.draw,fan.speed,memory.used,memory.free,memory.total")
            << QStringLiteral("--format=csv,noheader,nounits"));
        m_nvidia.start(QIODevice::ReadOnly);
        m_nvidiaTimeout.start();
    }

    NativeSensorBackend *m_backend;
#ifdef Q_OS_WIN
    PawnIoProvisioner *m_pawnIo;
#endif
    HardwareSnapshot m_snapshot;
    HardwareSnapshot m_nativeSnapshot;
    HardwareSnapshot m_bridgeSnapshot;
    HardwareSnapshot m_nvidiaSnapshot;
    QElapsedTimer m_bridgeClock;
    QElapsedTimer m_nvidiaClock;
    QHash<QString, QPair<double, double> > m_extrema;
    QTimer m_timer;
    bool m_running;
    bool m_intentionalBridgeRestart;
    bool m_bridgeDependencyWarned;
    QProcess m_bridge;
    QByteArray m_bridgeBuffer;
    QTimer m_bridgeRestart;
    QProcess m_nvidia;
    QTimer m_nvidiaTimeout;
    QTimer m_nvidiaTimer;
};
}

SensorProvider *SensorProvider::create(QObject *parent)
{
    return new SystemSensorProvider(parent);
}
