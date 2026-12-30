#ifndef DIAGNOSTICREPORTEDEXPORTER_H
#define DIAGNOSTICREPORTEDEXPORTER_H

#include <QString>

class HardwareSnapshot;

// 一键导出诊断报告（当用户拿不到传感器数据时反馈用）
// 包含：系统/CPU/主板/内存/显卡/硬盘/网卡/驱动状态/软件版本/当前 snapshot 全量
class DiagnosticReportExporter
{
public:
    // 异步（阻塞式）采集并写入文件，返回保存路径，失败返回空
    static QString exportToFile(const HardwareSnapshot &snapshot, const QString &suggestedPath);

private:
    static QString runCommand(const QString &program, const QStringList &args);
    static QString collectSystem();
    static QString collectCpu();
    static QString collectMotherboard();
    static QString collectMemory();
    static QString collectGpu();
    static QString collectDisk();
    static QString collectNetwork();
    static QString collectDrivers();
    static QString collectSnapshot(const HardwareSnapshot &snapshot);
};

#endif
