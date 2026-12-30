#include "FirmwareService.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>

#include "../core/Protocol.h"
#include "../transport/ITransport.h"

#ifdef Q_OS_WIN
#include <windows.h>
#endif

namespace {
quint32 littleEndian32(const QByteArray &bytes, int offset)
{
    return static_cast<quint32>(static_cast<unsigned char>(bytes.at(offset)))
        | (static_cast<quint32>(static_cast<unsigned char>(bytes.at(offset + 1))) << 8)
        | (static_cast<quint32>(static_cast<unsigned char>(bytes.at(offset + 2))) << 16)
        | (static_cast<quint32>(static_cast<unsigned char>(bytes.at(offset + 3))) << 24);
}

bool validateUf2(const QString &path, QString *error)
{
    QFile file(path);
    if (!file.exists() || !file.open(QIODevice::ReadOnly)) {
        if (error) *error = QStringLiteral("固件文件不存在或无法读取");
        return false;
    }
    if (QFileInfo(path).suffix().compare(QStringLiteral("uf2"), Qt::CaseInsensitive) != 0
        || file.size() < 512 || file.size() % 512 != 0) {
        if (error) *error = QStringLiteral("请选择符合 UF2 格式的 .uf2 固件");
        return false;
    }
    const QByteArray header = file.read(512);
    if (header.size() != 512 || littleEndian32(header, 0) != 0x0A324655U
        || littleEndian32(header, 4) != 0x9E5D5157U
        || littleEndian32(header, 508) != 0x0AB16F30U) {
        if (error) *error = QStringLiteral("UF2 固件头或块校验标记无效");
        return false;
    }
    return true;
}
}

FirmwareService::FirmwareService(QObject *parent)
    : QObject(parent), m_running(false)
{
    m_timer.setInterval(500);
    connect(&m_timer, &QTimer::timeout, this, &FirmwareService::pollBootDrive);
}

void FirmwareService::start(ITransport *transport, const QString &firmwareFile)
{
    if (m_running) return;
    QString error;
    if (!validateUf2(firmwareFile, &error)) {
        emit finished(false, error);
        return;
    }
    if (!transport || !transport->isOpen()) {
        emit finished(false, QStringLiteral("请先连接并打开副屏串口或 USB-HID"));
        return;
    }
    if (!transport->write(Protocol::encodeEnterBootloader(), &error)) {
        emit finished(false, QStringLiteral("进入 bootloader 指令发送失败：%1").arg(error));
        return;
    }
    transport->close();
    m_firmwareFile = firmwareFile;
    m_running = true;
    m_elapsed.start();
    emit statusChanged(QStringLiteral("正在等待 RPI-RP2 启动盘，请不要断开设备"));
    pollBootDrive();
    if (m_running) m_timer.start();
}

void FirmwareService::cancel()
{
    if (!m_running) return;
    m_running = false;
    m_timer.stop();
    m_firmwareFile.clear();
}

bool FirmwareService::isRunning() const
{
    return m_running;
}

void FirmwareService::pollBootDrive()
{
    if (!m_running) return;
    const QString drive = findBootDrive();
    if (drive.isEmpty()) {
        if (m_elapsed.elapsed() < 15000) return;
        m_running = false;
        m_timer.stop();
        emit finished(false, QStringLiteral("未检测到 RPI-RP2 启动盘，请手动进入 BOOTSEL 模式后重试"));
        return;
    }

    m_timer.stop();
    emit statusChanged(QStringLiteral("正在复制固件到 %1").arg(drive));
    QString error;
    const bool success = copyFirmware(m_firmwareFile, drive, &error);
    m_running = false;
    m_firmwareFile.clear();
    emit finished(success, success ? QStringLiteral("固件已发送，设备正在重启并完成升级")
                                   : QStringLiteral("复制固件失败：%1").arg(error));
}

QString FirmwareService::findBootDrive()
{
#ifdef Q_OS_WIN
    const DWORD drives = GetLogicalDrives();
    for (int i = 0; i < 26; ++i) {
        if (!(drives & (1U << i))) continue;
        WCHAR root[] = { static_cast<WCHAR>(L'A' + i), L':', L'\\', 0 };
        const UINT type = GetDriveTypeW(root);
        if (type == DRIVE_NO_ROOT_DIR || type == DRIVE_CDROM || type == DRIVE_REMOTE) continue;
        WCHAR label[MAX_PATH + 1] = { 0 };
        if (!GetVolumeInformationW(root, label, MAX_PATH, 0, 0, 0, 0, 0)) continue;
        if (QString::fromWCharArray(label).contains(QStringLiteral("RPI-RP2"), Qt::CaseInsensitive))
            return QDir::fromNativeSeparators(QString::fromWCharArray(root));
    }
    return QString();
#else
    QStringList candidates;
#ifdef Q_OS_MAC
    candidates << QStringLiteral("/Volumes/RPI-RP2");
#else
    const QString user = QString::fromLocal8Bit(qgetenv("USER"));
    candidates << QStringLiteral("/media/RPI-RP2")
               << QStringLiteral("/mnt/RPI-RP2")
               << QDir(QStringLiteral("/media")).absoluteFilePath(user + QStringLiteral("/RPI-RP2"))
               << QDir(QStringLiteral("/run/media")).absoluteFilePath(user + QStringLiteral("/RPI-RP2"));
#endif
    for (int i = 0; i < candidates.size(); ++i)
        if (QFileInfo(candidates.at(i)).isDir()) return candidates.at(i);
    return QString();
#endif
}

bool FirmwareService::copyFirmware(const QString &firmwareFile, const QString &bootDrive,
                                   QString *error)
{
    if (!validateUf2(firmwareFile, error)) return false;
    if (!QFileInfo(bootDrive).isDir()) {
        if (error) *error = QStringLiteral("RPI-RP2 启动盘不存在");
        return false;
    }
    QFile source(firmwareFile);
    if (!source.open(QIODevice::ReadOnly)) {
        if (error) *error = source.errorString();
        return false;
    }
    const QString destinationPath = QDir(bootDrive).absoluteFilePath(QFileInfo(firmwareFile).fileName());
    QFile destination(destinationPath);
    if (!destination.open(QIODevice::WriteOnly)) {
        if (error) *error = destination.errorString();
        return false;
    }
    while (!source.atEnd()) {
        const QByteArray block = source.read(64 * 1024);
        if (block.isEmpty() || destination.write(block) != block.size()) {
            if (error) *error = destination.errorString();
            destination.close();
            QFile::remove(destinationPath);
            return false;
        }
    }
    if (!destination.flush()) {
        if (error) *error = destination.errorString();
        destination.close();
        QFile::remove(destinationPath);
        return false;
    }
    destination.close();
    return true;
}
