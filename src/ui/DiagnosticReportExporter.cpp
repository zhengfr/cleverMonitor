#include "DiagnosticReportExporter.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QStandardPaths>
#include <QSysInfo>
#include <QTextStream>

#include "../core/HardwareSnapshot.h"

QString DiagnosticReportExporter::runCommand(const QString &program, const QStringList &args)
{
    QProcess proc;
    proc.start(program, args);
    if (!proc.waitForStarted(3000)) return QStringLiteral("(启动失败: %1)").arg(program);
    if (!proc.waitForFinished(8000)) {
        proc.kill();
        return QStringLiteral("(超时)");
    }
    const QByteArray out = proc.readAllStandardOutput();
    const QByteArray err = proc.readAllStandardError();
    QString result = QString::fromLocal8Bit(out).trimmed();
    if (!err.trimmed().isEmpty()) {
        result += QStringLiteral("\n[stderr] ") + QString::fromLocal8Bit(err).trimmed();
    }
    return result;
}

QString DiagnosticReportExporter::collectSystem()
{
    QString s;
    QTextStream ts(&s);
    ts << "== 系统信息 ==\n";
    ts << "操作系统: " << QSysInfo::prettyProductName() << "\n";
    ts << "内核版本: " << QSysInfo::kernelType() << " " << QSysInfo::kernelVersion() << "\n";
    ts << "架构: " << QSysInfo::buildAbi() << "\n";
    ts << "机器主机名: " << QSysInfo::machineHostName() << "\n";
    ts << "\n[wmic os]\n" << runCommand("wmic", {"os", "get", "Caption,Version,BuildNumber,OSArchitecture,InstallDate,SerialNumber", "/format:list"});
    ts << "\n[wmic computersystem]\n" << runCommand("wmic", {"computersystem", "get", "Manufacturer,Model,TotalPhysicalMemory,SystemType", "/format:list"});
    return s;
}

QString DiagnosticReportExporter::collectCpu()
{
    QString s;
    QTextStream ts(&s);
    ts << "\n== CPU ==\n";
    ts << runCommand("wmic", {"cpu", "get", "Name,Manufacturer,NumberOfCores,NumberOfLogicalProcessors,MaxClockSpeed,CurrentClockSpeed,ProcessorId", "/format:list"});
    return s;
}

QString DiagnosticReportExporter::collectMotherboard()
{
    QString s;
    QTextStream ts(&s);
    ts << "\n== 主板 / BIOS ==\n";
    ts << "[baseboard]\n" << runCommand("wmic", {"baseboard", "get", "Manufacturer,Product,Version,SerialNumber", "/format:list"});
    ts << "\n[bios]\n" << runCommand("wmic", {"bios", "get", "Manufacturer,SMBIOSBIOSVersion,ReleaseDate,SerialNumber", "/format:list"});
    return s;
}

QString DiagnosticReportExporter::collectMemory()
{
    QString s;
    QTextStream ts(&s);
    ts << "\n== 内存 ==\n";
    ts << runCommand("wmic", {"memorychip", "get", "BankLabel,Capacity,Speed,Manufacturer,PartNumber,SerialNumber", "/format:list"});
    return s;
}

QString DiagnosticReportExporter::collectGpu()
{
    QString s;
    QTextStream ts(&s);
    ts << "\n== 显卡 ==\n";
    ts << runCommand("wmic", {"path", "win32_VideoController", "get", "Name,AdapterCompatibility,AdapterRAM,DriverVersion,DriverDate,CurrentHorizontalResolution,CurrentVerticalResolution,CurrentRefreshRate", "/format:list"});
    return s;
}

QString DiagnosticReportExporter::collectDisk()
{
    QString s;
    QTextStream ts(&s);
    ts << "\n== 硬盘 ==\n";
    ts << "[diskdrive]\n" << runCommand("wmic", {"diskdrive", "get", "Model,Manufacturer,Size,InterfaceType,MediaType,SerialNumber,FirmwareRevision", "/format:list"});
    ts << "\n[logicaldisk]\n" << runCommand("wmic", {"logicaldisk", "get", "DeviceID,VolumeName,FileSystem,Size,FreeSpace,DriveType", "/format:list"});
    return s;
}

QString DiagnosticReportExporter::collectNetwork()
{
    QString s;
    QTextStream ts(&s);
    ts << "\n== 网卡 ==\n";
    ts << runCommand("wmic", {"nic", "get", "Name,Manufacturer,MACNumber,Speed,NetEnabled", "/format:list"});
    ts << "\n[ipconfig /all]\n" << runCommand("ipconfig", {"/all"});
    return s;
}

QString DiagnosticReportExporter::collectDrivers()
{
    QString s;
    QTextStream ts(&s);
    ts << "\n== 驱动程序（关键设备）==\n";
    ts << runCommand("driverquery", {"/v", "/fo", "list"});
    return s;
}

QString DiagnosticReportExporter::collectSnapshot(const HardwareSnapshot &snapshot)
{
    QString s;
    QTextStream ts(&s);
    ts << "\n== 当前传感器快照 (HardwareSnapshot) ==\n";
    const QHash<QString, QVariant> &all = snapshot.all();
    if (all.isEmpty()) {
        ts << "(空 - 说明传感器采集失败)\n";
    } else {
        for (QHash<QString, QVariant>::const_iterator it = all.constBegin(); it != all.constEnd(); ++it) {
            ts << it.key() << " = " << it.value().toString() << "\n";
        }
    }
    return s;
}

QString DiagnosticReportExporter::exportToFile(const HardwareSnapshot &snapshot, const QString &suggestedPath)
{
    QString path = suggestedPath;
    if (path.isEmpty()) {
        const QString desktop = QStandardPaths::writableLocation(QStandardPaths::DesktopLocation);
        const QString stamp = QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd_HHmmss"));
        path = QDir(desktop).absoluteFilePath(QStringLiteral("CleverMonitor诊断报告_%1.txt").arg(stamp));
    }

    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        return QString();
    }
    QTextStream out(&file);
    out.setCodec("UTF-8");
    out << "CleverMonitor 诊断报告\n";
    out << "生成时间: " << QDateTime::currentDateTime().toString(Qt::ISODate) << "\n";
    out << "========================================\n";

    out << collectSystem();
    out << collectCpu();
    out << collectMotherboard();
    out << collectMemory();
    out << collectGpu();
    out << collectDisk();
    out << collectNetwork();
    out << collectDrivers();
    out << collectSnapshot(snapshot);

    out << "\n========================================\n";
    out << "报告结束。请把此文件随反馈一起发送。\n";
    file.close();
    return QFileInfo(path).absoluteFilePath();
}
