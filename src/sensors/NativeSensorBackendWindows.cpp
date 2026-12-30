#include "NativeSensorBackend.h"

#include <QByteArray>
#include <QDebug>
#include <QElapsedTimer>
#include <QProcess>
#include <QSettings>
#include <QStringList>

#if !defined(WINVER) || WINVER < 0x0600
#undef WINVER
#define WINVER 0x0600
#endif
#if !defined(_WIN32_WINNT) || _WIN32_WINNT < 0x0600
#undef _WIN32_WINNT
#define _WIN32_WINNT 0x0600
#endif
#if !defined(NTDDI_VERSION) || NTDDI_VERSION < 0x06000000
#undef NTDDI_VERSION
#define NTDDI_VERSION 0x06000000
#endif
#include <winsock2.h>
#include <ws2ipdef.h>
#include <windows.h>
#include <iphlpapi.h>

#include "SensorParsers.h"

namespace {
quint64 fileTimeValue(const FILETIME &value)
{
    return (static_cast<quint64>(value.dwHighDateTime) << 32) | value.dwLowDateTime;
}

// 旧版 WinRing0 驱动可能已安装但未启动；新版 LHM 改用 PawnIO 后不会启动它。
// 需要读取 MSR 时按需启动该服务，让 MSR 成为独立的 CPU 采集通道。
bool ensureWinRing0DriverStarted()
{
    static int state = -1; // -1 未尝试，0 失败，1 成功
    if (state >= 0) return state == 1;
    state = 0;
    SC_HANDLE manager = OpenSCManagerW(nullptr, nullptr, SC_MANAGER_CONNECT);
    if (manager == nullptr) return false;
    SC_HANDLE service = OpenServiceW(manager, L"WinRing0_1_2_0", SERVICE_START | SERVICE_QUERY_STATUS);
    if (service != nullptr) {
        SERVICE_STATUS status = {};
        bool running = QueryServiceStatus(service, &status) != FALSE &&
                       status.dwCurrentState == SERVICE_RUNNING;
        if (!running && StartServiceW(service, 0, nullptr) != FALSE)
            running = true;
        if (!running && GetLastError() == ERROR_SERVICE_ALREADY_RUNNING)
            running = true;
        if (running) state = 1;
        CloseServiceHandle(service);
    }
    CloseServiceHandle(manager);
    qWarning().noquote() << (state == 1
        ? QStringLiteral("[MSR] WinRing0 驱动服务已就绪，启用 MSR 采集通道")
        : QStringLiteral("[MSR] WinRing0 驱动服务不可用，跳过 MSR 采集通道"));
    return state == 1;
}

// 通过已安装的 WinRing0 驱动直接读取 Intel MSR，作为传感器桥接不可用时的兜底。
class WinRing0Msr
{
public:
    WinRing0Msr()
        : m_handle(INVALID_HANDLE_VALUE), m_openAttempted(false), m_intel(false),
          m_tjMax(0), m_energyUnitFactor(0), m_haveEnergy(false), m_previousEnergy(0)
    {
    }

    ~WinRing0Msr() { close(); }

    void setVendor(const QString &vendor)
    {
        m_intel = vendor.compare(QStringLiteral("GenuineIntel"), Qt::CaseInsensitive) == 0;
    }

    bool readTemperature(double &celsius)
    {
        if (!prepare()) return false;
        quint32 eax = 0;
        quint32 edx = 0;
        if (m_tjMax == 0) {
            if (!readMsr(0x1A2, eax, edx)) return false;
            const quint32 target = (eax >> 16) & 0xFF;
            m_tjMax = (target >= 50 && target <= 120) ? static_cast<int>(target) : -1;
        }
        if (m_tjMax <= 0) return false;
        if (!readMsr(0x19C, eax, edx)) return false;
        const quint32 readout = (eax >> 16) & 0x7F;
        if (readout == 0 || readout > 100) return false;
        celsius = static_cast<double>(m_tjMax - static_cast<int>(readout));
        return true;
    }

    bool readClock(double &mhz)
    {
        if (!prepare()) return false;
        quint32 eax = 0;
        quint32 edx = 0;
        if (!readMsr(0x198, eax, edx)) return false;
        const quint32 ratio = (eax >> 8) & 0xFF;
        if (ratio == 0 || ratio > 100) return false;
        mhz = static_cast<double>(ratio) * 100.0;
        return true;
    }

    bool readPower(double &watts)
    {
        if (!prepare()) return false;
        quint32 eax = 0;
        quint32 edx = 0;
        if (m_energyUnitFactor == 0.0) {
            if (!readMsr(0x606, eax, edx)) return false;
            const quint32 unit = (eax >> 8) & 0x1F;
            if (unit == 0 || unit > 20) return false;
            m_energyUnitFactor = 1.0 / static_cast<double>(1u << unit);
        }
        if (!readMsr(0x611, eax, edx)) return false;
        const quint64 energy = eax;
        if (!m_haveEnergy) {
            m_haveEnergy = true;
            m_previousEnergy = energy;
            m_energyClock.start();
            return false;
        }
        const qint64 elapsed = m_energyClock.restart();
        if (elapsed <= 0) return false;
        const quint64 delta = energy >= m_previousEnergy
            ? energy - m_previousEnergy
            : (static_cast<quint64>(1) << 32) + energy - m_previousEnergy;
        m_previousEnergy = energy;
        watts = static_cast<double>(delta) * m_energyUnitFactor * 1000.0 / static_cast<double>(elapsed);
        return watts > 0.1 && watts < 500;
    }

private:
    bool prepare()
    {
        if (!m_intel) return false;
        if (!m_openAttempted) {
            m_openAttempted = true;
            if (ensureWinRing0DriverStarted())
                m_handle = CreateFileW(L"\\\\.\\WinRing0_1_2_0", GENERIC_READ | GENERIC_WRITE,
                                       FILE_SHARE_READ | FILE_SHARE_WRITE, 0, OPEN_EXISTING, 0, 0);
        }
        return m_handle != INVALID_HANDLE_VALUE;
    }

    bool readMsr(quint32 index, quint32 &eax, quint32 &edx)
    {
        DWORD returned = 0;
        quint64 output = 0;
        if (!DeviceIoControl(m_handle, 0x9C402084, &index, sizeof(index),
                             &output, sizeof(output), &returned, 0) ||
            returned < sizeof(output))
            return false;
        eax = static_cast<quint32>(output & 0xFFFFFFFF);
        edx = static_cast<quint32>(output >> 32);
        return true;
    }

    void close()
    {
        if (m_handle != INVALID_HANDLE_VALUE) {
            CloseHandle(m_handle);
            m_handle = INVALID_HANDLE_VALUE;
        }
    }

    HANDLE m_handle;
    bool m_openAttempted;
    bool m_intel;
    int m_tjMax;
    double m_energyUnitFactor;
    bool m_haveEnergy;
    quint64 m_previousEnergy;
    QElapsedTimer m_energyClock;
};

class WindowsSensorBackend : public NativeSensorBackend
{
public:
    WindowsSensorBackend()
        : m_haveCpuTicks(false), m_haveNetworkCounters(false), m_memoryInfoQueried(false),
          m_previousRx(0), m_previousTx(0), m_haveAcpi(false), m_acpiCelsius(0)
    {
    }

    void poll(HardwareSnapshot &snapshot)
    {
        pollCpu(snapshot);
        pollMemory(snapshot);
        pollNetwork(snapshot);
    }

private:
    void pollCpu(HardwareSnapshot &snapshot)
    {
        FILETIME idle = FILETIME();
        FILETIME kernel = FILETIME();
        FILETIME user = FILETIME();
        if (GetSystemTimes(&idle, &kernel, &user)) {
            const quint64 idleTicks = fileTimeValue(idle);
            const quint64 kernelTicks = fileTimeValue(kernel);
            const quint64 userTicks = fileTimeValue(user);
            if (m_haveCpuTicks) {
                const quint64 idleDelta = idleTicks - m_previousIdle;
                const quint64 totalDelta = (kernelTicks - m_previousKernel) + (userTicks - m_previousUser);
                if (totalDelta > 0)
                    snapshot.set(QStringLiteral("cpu使用率"), qBound(0.0, 100.0 * (totalDelta - idleDelta) / totalDelta, 100.0));
            }
            m_previousIdle = idleTicks;
            m_previousKernel = kernelTicks;
            m_previousUser = userTicks;
            m_haveCpuTicks = true;
        }

        QSettings cpuRegistry(QStringLiteral("HKEY_LOCAL_MACHINE\\HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0"),
                              QSettings::NativeFormat);
        const QString name = cpuRegistry.value(QStringLiteral("ProcessorNameString")).toString().trimmed();
        if (!name.isEmpty()) snapshot.set(QStringLiteral("cpu名称"), name);
        bool clockOk = false;
        const int clock = cpuRegistry.value(QStringLiteral("~MHz")).toInt(&clockOk);
        if (clockOk && clock > 0 && !snapshot.contains(QStringLiteral("cpu频率")))
            snapshot.set(QStringLiteral("cpu频率"), clock);

        // 采集通道二：WinRing0 直读 MSR（桥接不可用时补齐 CPU 温度/频率/功耗）。
        m_msr.setVendor(cpuRegistry.value(QStringLiteral("VendorIdentifier")).toString());
        double temperature = 0;
        if (!snapshot.contains(QStringLiteral("cpu温度")) && m_msr.readTemperature(temperature))
            snapshot.set(QStringLiteral("cpu温度"), temperature);
        // 采集通道三：ACPI 热区温度，仅在 MSR 也拿不到时兜底（精度较低）。
        if (!snapshot.contains(QStringLiteral("cpu温度"))) {
            double acpi = 0;
            if (readAcpiTemperature(acpi))
                snapshot.set(QStringLiteral("cpu温度"), acpi);
        }
        double currentClock = 0;
        if (m_msr.readClock(currentClock))
            snapshot.set(QStringLiteral("cpu频率"), currentClock);
        double power = 0;
        if (!snapshot.contains(QStringLiteral("cpu功耗")) && m_msr.readPower(power))
            snapshot.set(QStringLiteral("cpu功耗"), power);
    }

    // ACPI 热区温度（wmic 输出单位为十分之一开尔文），最多每 10 秒查询一次。
    bool readAcpiTemperature(double &celsius)
    {
        if (m_acpiClock.isValid() && m_acpiClock.elapsed() < 10000) {
            if (!m_haveAcpi) return false;
            celsius = m_acpiCelsius;
            return true;
        }
        m_acpiClock.restart();
        m_haveAcpi = false;
        QProcess process;
        process.setProgram(QStringLiteral("wmic"));
        process.setArguments(QStringList()
            << QStringLiteral("/namespace:\\\\root\\wmi")
            << QStringLiteral("path") << QStringLiteral("MSAcpi_ThermalZoneTemperature")
            << QStringLiteral("get") << QStringLiteral("CurrentTemperature"));
        process.start(QIODevice::ReadOnly);
        if (!process.waitForStarted(1000)) return false;
        if (!process.waitForFinished(3000)) {
            process.kill();
            process.waitForFinished(200);
            return false;
        }
        if (process.exitCode() != 0) return false;
        const QStringList lines = QString::fromLocal8Bit(process.readAllStandardOutput())
            .split(QLatin1Char('\n'), Qt::SkipEmptyParts);
        double best = 0;
        for (int i = 0; i < lines.size(); ++i) {
            bool ok = false;
            const double raw = lines.at(i).trimmed().toDouble(&ok);
            if (!ok || raw < 2000 || raw > 5000) continue;
            const double value = raw / 10.0 - 273.15;
            if (value > 0 && value < 120 && value > best) best = value;
        }
        if (best <= 0) return false;
        m_acpiCelsius = best;
        m_haveAcpi = true;
        celsius = best;
        return true;
    }

    void pollMemory(HardwareSnapshot &snapshot)
    {
        if (!m_memoryInfoQueried) {
            m_memoryInfoQueried = true;
            queryMemoryInfo(snapshot);
        }
        MEMORYSTATUSEX status;
        status.dwLength = sizeof(status);
        if (!GlobalMemoryStatusEx(&status)) return;
        snapshot.set(QStringLiteral("内存使用率"), static_cast<int>(status.dwMemoryLoad));
        const double totalMiB = static_cast<double>(status.ullTotalPhys) / (1024.0 * 1024.0);
        const double availableMiB = static_cast<double>(status.ullAvailPhys) / (1024.0 * 1024.0);
        snapshot.set(QStringLiteral("memory.total"), totalMiB);
        snapshot.set(QStringLiteral("memory.used"), qMax(0.0, totalMiB - availableMiB));
        if (!snapshot.contains(QStringLiteral("内存名称")))
            snapshot.set(QStringLiteral("内存名称"), QStringLiteral("%1 GB RAM").arg(totalMiB / 1024.0, 0, 'f', 1));
    }

    void queryMemoryInfo(HardwareSnapshot &snapshot)
    {
        QProcess process;
        process.setProgram(QStringLiteral("wmic"));
        process.setArguments(QStringList()
            << QStringLiteral("memorychip")
            << QStringLiteral("get")
            << QStringLiteral("Capacity,ConfiguredClockSpeed,Manufacturer,PartNumber,SMBIOSMemoryType,Speed")
            << QStringLiteral("/format:csv"));
        process.start(QIODevice::ReadOnly);
        if (!process.waitForStarted(1000)) return;
        if (!process.waitForFinished(3000)) {
            process.kill();
            process.waitForFinished(200);
            return;
        }
        if (process.exitCode() == 0)
            SensorParsers::applyMemoryChipCsv(process.readAllStandardOutput(), snapshot);
    }

    void pollNetwork(HardwareSnapshot &snapshot)
    {
        MIB_IF_TABLE2 *table = 0;
        if (GetIfTable2(&table) != NO_ERROR || !table) {
            snapshot.remove(QStringLiteral("网络下行速度"));
            snapshot.remove(QStringLiteral("网络上行速度"));
            m_haveNetworkCounters = false;
            return;
        }
        quint64 received = 0;
        quint64 sent = 0;
        for (ULONG i = 0; i < table->NumEntries; ++i) {
            const MIB_IF_ROW2 &row = table->Table[i];
            if (row.Type == IF_TYPE_SOFTWARE_LOOPBACK || row.OperStatus != IfOperStatusUp ||
                row.InterfaceAndOperStatusFlags.FilterInterface ||
                !row.InterfaceAndOperStatusFlags.HardwareInterface)
                continue;
            received += row.InOctets;
            sent += row.OutOctets;
        }
        FreeMibTable(table);
        if (m_haveNetworkCounters) {
            const qint64 elapsed = m_networkClock.elapsed();
            double down = 0;
            double up = 0;
            if (SensorParsers::counterRate(received, m_previousRx, elapsed, 0, down))
                snapshot.set(QStringLiteral("网络下行速度"), down);
            else
                snapshot.remove(QStringLiteral("网络下行速度"));
            if (SensorParsers::counterRate(sent, m_previousTx, elapsed, 0, up))
                snapshot.set(QStringLiteral("网络上行速度"), up);
            else
                snapshot.remove(QStringLiteral("网络上行速度"));
        } else {
            snapshot.remove(QStringLiteral("网络下行速度"));
            snapshot.remove(QStringLiteral("网络上行速度"));
            m_networkClock.start();
        }
        m_previousRx = received;
        m_previousTx = sent;
        m_haveNetworkCounters = true;
    }

    bool m_haveCpuTicks;
    quint64 m_previousIdle;
    quint64 m_previousKernel;
    quint64 m_previousUser;
    bool m_haveNetworkCounters;
    bool m_memoryInfoQueried;
    quint64 m_previousRx;
    quint64 m_previousTx;
    QElapsedTimer m_networkClock;
    QElapsedTimer m_acpiClock;
    bool m_haveAcpi;
    double m_acpiCelsius;
    WinRing0Msr m_msr;
};
}

NativeSensorBackend *createNativeSensorBackend()
{
    return new WindowsSensorBackend;
}
