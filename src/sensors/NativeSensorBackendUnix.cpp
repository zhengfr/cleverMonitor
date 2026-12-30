#include "NativeSensorBackend.h"

#include <QByteArray>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfoList>
#include <QHash>
#include <QStringList>

#include "SensorParsers.h"

#if defined(Q_OS_MAC)
#include <mach/mach.h>
#include <mach/mach_host.h>
#include <mach/processor_info.h>
#include <mach/vm_statistics.h>
#include <net/if.h>
#include <net/if_dl.h>
#include <ifaddrs.h>
#include <sys/sysctl.h>
#endif

namespace {
QByteArray readSmallFile(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) return QByteArray();
    return file.read(1024 * 1024);
}

class UnixSensorBackend : public NativeSensorBackend
{
public:
    UnixSensorBackend()
        : m_haveCpuTicks(false), m_previousCpuIdle(0), m_previousCpuTotal(0),
          m_haveNetworkCounters(false), m_previousRx(0), m_previousTx(0)
    {
    }

    void poll(HardwareSnapshot &snapshot)
    {
        pollCpu(snapshot);
        pollMemory(snapshot);
        pollNetwork(snapshot);
    }

private:
#ifdef Q_OS_LINUX
    void pollCpu(HardwareSnapshot &snapshot)
    {
        const QByteArray stat = readSmallFile(QStringLiteral("/proc/stat"));
        const QList<QByteArray> fields = stat.left(stat.indexOf('\n')).simplified().split(' ');
        if (fields.size() >= 5 && fields.at(0) == "cpu") {
            quint64 total = 0;
            for (int i = 1; i < fields.size(); ++i) total += fields.at(i).toULongLong();
            const quint64 idle = fields.at(4).toULongLong() + (fields.size() > 5 ? fields.at(5).toULongLong() : 0);
            if (m_haveCpuTicks && total > m_previousCpuTotal) {
                const quint64 totalDelta = total - m_previousCpuTotal;
                const quint64 idleDelta = idle - m_previousCpuIdle;
                snapshot.set(QStringLiteral("cpu使用率"), qBound(0.0, 100.0 * (totalDelta - idleDelta) / totalDelta, 100.0));
            }
            m_previousCpuIdle = idle;
            m_previousCpuTotal = total;
            m_haveCpuTicks = true;
        }
        if (!snapshot.contains(QStringLiteral("cpu名称"))) {
            const QList<QByteArray> lines = readSmallFile(QStringLiteral("/proc/cpuinfo")).split('\n');
            for (int i = 0; i < lines.size(); ++i) {
                const QByteArray key = lines.at(i).section(':', 0, 0).trimmed();
                if (key == "model name" || key == "Hardware" || key == "Processor") {
                    const QString name = QString::fromUtf8(lines.at(i).section(':', 1).trimmed());
                    if (!name.isEmpty()) {
                        snapshot.set(QStringLiteral("cpu名称"), name);
                        break;
                    }
                }
            }
        }
        bool clockOk = false;
        const double clockKHz = readSmallFile(QStringLiteral("/sys/devices/system/cpu/cpu0/cpufreq/scaling_cur_freq"))
            .trimmed().toDouble(&clockOk);
        if (clockOk && clockKHz > 0) snapshot.set(QStringLiteral("cpu频率"), clockKHz / 1000.0);

        const QDir thermalRoot(QStringLiteral("/sys/class/thermal"));
        const QFileInfoList zones = thermalRoot.entryInfoList(QStringList() << QStringLiteral("thermal_zone*"),
                                                              QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name);
        for (int i = 0; i < zones.size(); ++i) {
            bool ok = false;
            double temperature = readSmallFile(QDir(zones.at(i).absoluteFilePath()).absoluteFilePath(QStringLiteral("temp")))
                .trimmed().toDouble(&ok);
            if (!ok) continue;
            if (temperature > 1000) temperature /= 1000.0;
            if (temperature > -50 && temperature < 150) {
                snapshot.set(QStringLiteral("cpu温度"), temperature);
                break;
            }
        }
    }

    void pollMemory(HardwareSnapshot &snapshot)
    {
        QHash<QString, quint64> values;
        const QList<QByteArray> lines = readSmallFile(QStringLiteral("/proc/meminfo")).split('\n');
        for (int i = 0; i < lines.size(); ++i) {
            const QByteArray key = lines.at(i).section(':', 0, 0);
            const QByteArray value = lines.at(i).section(':', 1).simplified().split(' ').value(0);
            values.insert(QString::fromLatin1(key), value.toULongLong());
        }
        const quint64 total = values.value(QStringLiteral("MemTotal"));
        if (total == 0) return;
        quint64 available = values.value(QStringLiteral("MemAvailable"));
        if (available == 0)
            available = values.value(QStringLiteral("MemFree")) + values.value(QStringLiteral("Buffers")) + values.value(QStringLiteral("Cached"));
        available = qMin(available, total);
        snapshot.set(QStringLiteral("内存使用率"), 100.0 * (total - available) / total);
        snapshot.set(QStringLiteral("memory.total"), total / 1024.0);
        snapshot.set(QStringLiteral("memory.used"), (total - available) / 1024.0);
        snapshot.set(QStringLiteral("内存名称"), QStringLiteral("%1 GiB RAM").arg(total / 1048576.0, 0, 'f', 1));
    }

    void pollNetwork(HardwareSnapshot &snapshot)
    {
        quint64 received = 0;
        quint64 sent = 0;
        const QList<QByteArray> lines = readSmallFile(QStringLiteral("/proc/net/dev")).split('\n');
        for (int i = 0; i < lines.size(); ++i) {
            if (!lines.at(i).contains(':')) continue;
            const QByteArray interfaceName = lines.at(i).section(':', 0, 0).trimmed();
            if (interfaceName == "lo") continue;
            const QList<QByteArray> fields = lines.at(i).section(':', 1).simplified().split(' ');
            if (fields.size() < 9) continue;
            received += fields.at(0).toULongLong();
            sent += fields.at(8).toULongLong();
        }
        updateNetworkSpeed(snapshot, received, sent);
    }
#elif defined(Q_OS_MAC)
    void pollCpu(HardwareSnapshot &snapshot)
    {
        processor_cpu_load_info_t load = 0;
        mach_msg_type_number_t count = PROCESSOR_CPU_LOAD_INFO_COUNT;
        if (host_processor_info(mach_host_self(), PROCESSOR_CPU_LOAD_INFO,
                                reinterpret_cast<host_info_t>(&load), &count) == KERN_SUCCESS) {
            quint64 total = 0;
            quint64 idle = 0;
            const natural_t cpuCount = count / CPU_STATE_MAX;
            for (natural_t cpu = 0; cpu < cpuCount; ++cpu) {
                for (int state = 0; state < CPU_STATE_MAX; ++state)
                    total += load[cpu].cpu_ticks[state];
                idle += load[cpu].cpu_ticks[CPU_STATE_IDLE];
            }
            if (m_haveCpuTicks && total > m_previousCpuTotal) {
                const quint64 totalDelta = total - m_previousCpuTotal;
                const quint64 idleDelta = idle - m_previousCpuIdle;
                snapshot.set(QStringLiteral("cpu使用率"), qBound(0.0, 100.0 * (totalDelta - idleDelta) / totalDelta, 100.0));
            }
            m_previousCpuTotal = total;
            m_previousCpuIdle = idle;
            m_haveCpuTicks = true;
            vm_deallocate(mach_task_self(), reinterpret_cast<vm_address_t>(load), count * sizeof(natural_t));
        }
        char name[256] = {0};
        size_t size = sizeof(name);
        if (sysctlbyname("machdep.cpu.brand_string", name, &size, 0, 0) == 0 ||
            sysctlbyname("hw.model", name, &size, 0, 0) == 0)
            snapshot.set(QStringLiteral("cpu名称"), QString::fromUtf8(name));
        quint64 frequency = 0;
        size = sizeof(frequency);
        if (sysctlbyname("hw.cpufrequency", &frequency, &size, 0, 0) == 0 && frequency > 0)
            snapshot.set(QStringLiteral("cpu频率"), frequency / 1000000.0);
    }

    void pollMemory(HardwareSnapshot &snapshot)
    {
        quint64 total = 0;
        size_t size = sizeof(total);
        if (sysctlbyname("hw.memsize", &total, &size, 0, 0) != 0 || total == 0) return;
        vm_size_t pageSize = 0;
        host_page_size(mach_host_self(), &pageSize);
        vm_statistics64_data_t statistics;
        mach_msg_type_number_t count = HOST_VM_INFO64_COUNT;
        if (host_statistics64(mach_host_self(), HOST_VM_INFO64,
                              reinterpret_cast<host_info64_t>(&statistics), &count) != KERN_SUCCESS)
            return;
        const quint64 used = static_cast<quint64>(statistics.active_count + statistics.wire_count) * pageSize;
        snapshot.set(QStringLiteral("内存使用率"), qMin(100.0, 100.0 * used / total));
        snapshot.set(QStringLiteral("memory.total"), total / 1048576.0);
        snapshot.set(QStringLiteral("memory.used"), used / 1048576.0);
        snapshot.set(QStringLiteral("内存名称"), QStringLiteral("%1 GB RAM").arg(total / 1073741824.0, 0, 'f', 1));
    }

    void pollNetwork(HardwareSnapshot &snapshot)
    {
        struct ifaddrs *addresses = 0;
        if (getifaddrs(&addresses) != 0) return;
        quint64 received = 0;
        quint64 sent = 0;
        for (struct ifaddrs *item = addresses; item; item = item->ifa_next) {
            if (!item->ifa_addr || item->ifa_addr->sa_family != AF_LINK || (item->ifa_flags & IFF_LOOPBACK)) continue;
            const struct if_data *data = reinterpret_cast<const struct if_data *>(item->ifa_data);
            if (!data) continue;
            received += data->ifi_ibytes;
            sent += data->ifi_obytes;
        }
        freeifaddrs(addresses);
        updateNetworkSpeed(snapshot, received, sent);
    }
#else
    void pollCpu(HardwareSnapshot &) {}
    void pollMemory(HardwareSnapshot &) {}
    void pollNetwork(HardwareSnapshot &) {}
#endif

    void updateNetworkSpeed(HardwareSnapshot &snapshot, quint64 received, quint64 sent)
    {
        if (m_haveNetworkCounters) {
            const qint64 elapsed = m_networkClock.elapsed();
            double down = 0;
            double up = 0;
            if (SensorParsers::counterRate(received, m_previousRx, elapsed, 0, down))
                snapshot.set(QStringLiteral("网络下行速度"), down);
            if (SensorParsers::counterRate(sent, m_previousTx, elapsed, 0, up))
                snapshot.set(QStringLiteral("网络上行速度"), up);
        } else {
            m_networkClock.start();
        }
        m_previousRx = received;
        m_previousTx = sent;
        m_haveNetworkCounters = true;
    }

    bool m_haveCpuTicks;
    quint64 m_previousCpuIdle;
    quint64 m_previousCpuTotal;
    bool m_haveNetworkCounters;
    quint64 m_previousRx;
    quint64 m_previousTx;
    QElapsedTimer m_networkClock;
};
}

NativeSensorBackend *createNativeSensorBackend()
{
    return new UnixSensorBackend;
}
