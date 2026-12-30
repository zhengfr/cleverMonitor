#include "SensorParsers.h"

#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonObject>
#include <QJsonParseError>
#include <QStringList>
#include <QtMath>

namespace {
bool finiteValue(const QJsonObject &object, const QString &key, double &value)
{
    const QJsonValue found = object.value(key);
    if (!found.isDouble()) return false;
    const double candidate = found.toDouble();
    if (!qIsFinite(candidate)) return false;
    value = candidate;
    return true;
}

void setNumber(const QJsonObject &object, const QString &source,
               HardwareSnapshot &snapshot, const QString &target, bool &changed)
{
    double value = 0;
    if (!finiteValue(object, source, value)) return;
    snapshot.set(target, value);
    changed = true;
}

void setName(const QJsonObject &object, HardwareSnapshot &snapshot,
             const QString &target, bool &changed)
{
    const QString name = object.value(QStringLiteral("name")).toString().trimmed();
    if (name.isEmpty()) return;
    snapshot.set(target, name);
    changed = true;
}

QStringList csvFields(const QString &line)
{
    QStringList fields;
    QString field;
    bool quoted = false;
    for (int i = 0; i < line.size(); ++i) {
        const QChar ch = line.at(i);
        if (ch == QLatin1Char('"')) {
            if (quoted && i + 1 < line.size() && line.at(i + 1) == QLatin1Char('"')) {
                field.append(ch);
                ++i;
            } else {
                quoted = !quoted;
            }
        } else if (ch == QLatin1Char(',') && !quoted) {
            fields.append(field.trimmed());
            field.clear();
        } else {
            field.append(ch);
        }
    }
    fields.append(field.trimmed());
    return fields;
}

bool csvNumber(const QStringList &fields, int index, double &value)
{
    if (index < 0 || index >= fields.size()) return false;
    QString text = fields.at(index).trimmed();
    if (text.isEmpty() || text.compare(QStringLiteral("N/A"), Qt::CaseInsensitive) == 0 ||
        text.compare(QStringLiteral("[N/A]"), Qt::CaseInsensitive) == 0 ||
        text == QLatin1Char('-'))
        return false;
    text.remove(QStringLiteral(" MiB"), Qt::CaseInsensitive);
    text.remove(QStringLiteral(" W"), Qt::CaseInsensitive);
    text.remove(QStringLiteral(" MHz"), Qt::CaseInsensitive);
    text.remove(QLatin1Char('%'));
    bool ok = false;
    const double parsed = text.trimmed().toDouble(&ok);
    if (!ok || !qIsFinite(parsed)) return false;
    value = parsed;
    return true;
}
}

namespace SensorParsers {

bool applySensorBridgeJson(const QByteArray &json, HardwareSnapshot &snapshot, QString *error)
{
    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(json, &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
        if (error) *error = QStringLiteral("传感器桥接 JSON 无效：%1").arg(parseError.errorString());
        return false;
    }
    bool changed = false;
    const QJsonObject root = document.object();
    const QJsonValue cpuValue = root.value(QStringLiteral("cpu"));
    if (cpuValue.isObject()) {
        const QJsonObject cpu = cpuValue.toObject();
        setName(cpu, snapshot, QStringLiteral("cpu名称"), changed);
        setNumber(cpu, QStringLiteral("temperature"), snapshot, QStringLiteral("cpu温度"), changed);
        setNumber(cpu, QStringLiteral("usage"), snapshot, QStringLiteral("cpu使用率"), changed);
        setNumber(cpu, QStringLiteral("power"), snapshot, QStringLiteral("cpu功耗"), changed);
        setNumber(cpu, QStringLiteral("clock"), snapshot, QStringLiteral("cpu频率"), changed);
    }
    const QJsonValue gpuValue = root.value(QStringLiteral("gpu"));
    if (gpuValue.isObject()) {
        const QJsonObject gpu = gpuValue.toObject();
        setName(gpu, snapshot, QStringLiteral("显卡名称"), changed);
        setNumber(gpu, QStringLiteral("temperature"), snapshot, QStringLiteral("显卡温度"), changed);
        setNumber(gpu, QStringLiteral("usage"), snapshot, QStringLiteral("显卡使用率"), changed);
        setNumber(gpu, QStringLiteral("clock"), snapshot, QStringLiteral("显卡频率"), changed);
        setNumber(gpu, QStringLiteral("power"), snapshot, QStringLiteral("显卡功耗"), changed);
        setNumber(gpu, QStringLiteral("usedMemory"), snapshot, QStringLiteral("gpu.memory.used"), changed);
        setNumber(gpu, QStringLiteral("freeMemory"), snapshot, QStringLiteral("gpu.memory.free"), changed);
        setNumber(gpu, QStringLiteral("totalMemory"), snapshot, QStringLiteral("gpu.memory.total"), changed);
        double fan = 0;
        if (finiteValue(gpu, QStringLiteral("fanSpeed"), fan) && fan >= 0 && fan <= 100) {
            snapshot.set(QStringLiteral("显卡风扇转速"), fan);
            changed = true;
        }
    }
    // 主板（SuperIO 温度/电压 + WMI 型号）
    const QJsonValue mbValue = root.value(QStringLiteral("motherboard"));
    if (mbValue.isObject()) {
        const QJsonObject mb = mbValue.toObject();
        // 主板名称：优先用 WMI Product（真正型号如 "PRIME Z370-A"）
        const QString mbProduct = mb.value(QStringLiteral("product")).toString().trimmed();
        if (!mbProduct.isEmpty()) {
            snapshot.set(QStringLiteral("主板名称"), mbProduct);
            changed = true;
        } else {
            setName(mb, snapshot, QStringLiteral("主板名称"), changed);
        }
        setNumber(mb, QStringLiteral("temperature"), snapshot, QStringLiteral("主板温度"), changed);
        setNumber(mb, QStringLiteral("voltage"), snapshot, QStringLiteral("主板电压"), changed);
        // WMI 字段
        const QString mbMfr = mb.value(QStringLiteral("manufacturer")).toString().trimmed();
        if (!mbMfr.isEmpty()) { snapshot.set(QStringLiteral("主板厂商"), mbMfr); changed = true; }
        const QString mbVer = mb.value(QStringLiteral("version")).toString().trimmed();
        if (!mbVer.isEmpty()) { snapshot.set(QStringLiteral("主板版本"), mbVer); changed = true; }
        const QString mbSn = mb.value(QStringLiteral("serialNumber")).toString().trimmed();
        if (!mbSn.isEmpty()) { snapshot.set(QStringLiteral("主板序列号"), mbSn); changed = true; }
        const QString biosMfr = mb.value(QStringLiteral("biosManufacturer")).toString().trimmed();
        if (!biosMfr.isEmpty()) { snapshot.set(QStringLiteral("BIOS制造商"), biosMfr); changed = true; }
        const QString biosVer = mb.value(QStringLiteral("biosVersion")).toString().trimmed();
        if (!biosVer.isEmpty()) { snapshot.set(QStringLiteral("BIOS版本"), biosVer); changed = true; }
        const QString biosDate = mb.value(QStringLiteral("biosReleaseDate")).toString().trimmed();
        if (!biosDate.isEmpty()) { snapshot.set(QStringLiteral("BIOS日期"), biosDate); changed = true; }
    }
    // 内存
    const QJsonValue memValue = root.value(QStringLiteral("memory"));
    if (memValue.isObject()) {
        const QJsonObject mem = memValue.toObject();
        setNumber(mem, QStringLiteral("load"), snapshot, QStringLiteral("内存使用率"), changed);
        setNumber(mem, QStringLiteral("used"), snapshot, QStringLiteral("memory.used"), changed);
        setNumber(mem, QStringLiteral("available"), snapshot, QStringLiteral("memory.available"), changed);
        setNumber(mem, QStringLiteral("clock"), snapshot, QStringLiteral("内存频率"), changed);
    }
    // 硬盘（多块）
    // 兼容旧字段 storage（单块）+ 新字段 storages（数组）
    const QJsonValue stOld = root.value(QStringLiteral("storage"));
    if (stOld.isObject()) {
        const QJsonObject st = stOld.toObject();
        setName(st, snapshot, QStringLiteral("硬盘名称"), changed);
        setNumber(st, QStringLiteral("temperature"), snapshot, QStringLiteral("硬盘温度"), changed);
        setNumber(st, QStringLiteral("load"), snapshot, QStringLiteral("硬盘使用率"), changed);
    }
    const QJsonValue stArray = root.value(QStringLiteral("storages"));
    if (stArray.isArray()) {
        const QJsonArray arr = stArray.toArray();
        // 写入总块数
        snapshot.set(QStringLiteral("disks.count"), arr.size());
        changed = true;
        // 第 0 块：兼容旧字段（硬盘名称/温度/使用率）
        // 每块：disks.N.name / disks.N.temperature / disks.N.load / disks.N.available
        for (int i = 0; i < arr.size(); ++i) {
            const QJsonObject st = arr.at(i).toObject();
            const QString keyPrefix = QStringLiteral("disks.%1.").arg(i);
            const QString name = st.value(QStringLiteral("name")).toString().trimmed();
            if (!name.isEmpty()) {
                snapshot.set(keyPrefix + QStringLiteral("name"), name);
                if (i == 0) {
                    snapshot.set(QStringLiteral("硬盘名称"), name);
                }
                changed = true;
            }
            double tmpVal = 0;
            if (finiteValue(st, QStringLiteral("temperature"), tmpVal)) {
                snapshot.set(keyPrefix + QStringLiteral("temperature"), tmpVal);
                if (i == 0) { snapshot.set(QStringLiteral("硬盘温度"), tmpVal); changed = true; }
            }
            double loadVal = 0;
            if (finiteValue(st, QStringLiteral("load"), loadVal)) {
                snapshot.set(keyPrefix + QStringLiteral("load"), loadVal);
                if (i == 0) { snapshot.set(QStringLiteral("硬盘使用率"), loadVal); changed = true; }
            }
            double availVal = 0;
            if (finiteValue(st, QStringLiteral("available"), availVal)) {
                snapshot.set(keyPrefix + QStringLiteral("available"), availVal);
                if (i == 0) { snapshot.set(QStringLiteral("disk.available"), availVal); changed = true; }
            }
        }
    }
    // 风扇（全局最高转速）
    const QJsonValue fanValue = root.value(QStringLiteral("fan"));
    if (fanValue.isObject()) {
        const QJsonObject fan = fanValue.toObject();
        setNumber(fan, QStringLiteral("speed"), snapshot, QStringLiteral("风扇转速"), changed);
    }
    // 网络
    const QJsonValue netValue = root.value(QStringLiteral("network"));
    if (netValue.isObject()) {
        const QJsonObject net = netValue.toObject();
        // 同时写两个键：带 _桥接 后缀（向后兼容旧）和不带后缀（兼容模板）
        // 模板里的 "网络上行速度" / "网络下行速度" 组件靠不带后缀的键才能找到值
        setNumber(net, QStringLiteral("download"), snapshot, QStringLiteral("网络下行速度_桥接"), changed);
        setNumber(net, QStringLiteral("upload"), snapshot, QStringLiteral("网络上行速度_桥接"), changed);
        setNumber(net, QStringLiteral("download"), snapshot, QStringLiteral("网络下行速度"), changed);
        setNumber(net, QStringLiteral("upload"), snapshot, QStringLiteral("网络上行速度"), changed);
        const QString netName = net.value(QStringLiteral("name")).toString();
        if (!netName.isEmpty()) {
            snapshot.set(QStringLiteral("网卡名称"), netName);
            changed = true;
        }
        const QString mac = net.value(QStringLiteral("macAddress")).toString();
        if (!mac.isEmpty()) snapshot.set(QStringLiteral("网卡MAC"), mac);
        const QString ip = net.value(QStringLiteral("ipAddress")).toString();
        if (!ip.isEmpty()) snapshot.set(QStringLiteral("网卡IP"), ip);
        const QString subnet = net.value(QStringLiteral("subnetMask")).toString();
        if (!subnet.isEmpty()) snapshot.set(QStringLiteral("网卡子网掩码"), subnet);
        const QString gateway = net.value(QStringLiteral("gateway")).toString();
        if (!gateway.isEmpty()) snapshot.set(QStringLiteral("网卡网关"), gateway);
        const QString dns = net.value(QStringLiteral("dnsServers")).toString();
        if (!dns.isEmpty()) snapshot.set(QStringLiteral("网卡DNS"), dns);
        const QString mtu = net.value(QStringLiteral("mtu")).toString();
        if (!mtu.isEmpty()) snapshot.set(QStringLiteral("网卡MTU"), mtu);
        const QString linkSpeed = net.value(QStringLiteral("linkSpeed")).toString();
        if (!linkSpeed.isEmpty()) snapshot.set(QStringLiteral("网卡连接速度"), linkSpeed);
        const QString nicType = net.value(QStringLiteral("nicType")).toString();
        if (!nicType.isEmpty()) snapshot.set(QStringLiteral("网卡类型"), nicType);
    }
    // 声卡
    const QJsonValue soundValue = root.value(QStringLiteral("sound"));
    if (soundValue.isObject()) {
        const QString soundName = soundValue.toObject().value(QStringLiteral("name")).toString();
        if (!soundName.isEmpty()) {
            snapshot.set(QStringLiteral("声卡名称"), soundName);
            changed = true;
        }
    }
    // 显示器列表（数组）
    const QJsonValue monitorsValue = root.value(QStringLiteral("monitors"));
    if (monitorsValue.isArray()) {
        const QJsonArray monitorsArr = monitorsValue.toArray();
        // 清掉旧显示器数据，避免残留
        const QList<QString> keys = snapshot.all().keys();
        for (const QString &k : keys) {
            if (k.startsWith(QStringLiteral("monitors."))) snapshot.set(k, QVariant());
        }
        int index = 0;
        for (const QJsonValue &mv : monitorsArr) {
            if (!mv.isObject()) continue;
            const QJsonObject mo = mv.toObject();
            const QString prefix = QStringLiteral("monitors.%1.").arg(index);
            const QString name = mo.value(QStringLiteral("name")).toString();
            if (!name.isEmpty()) {
                snapshot.set(prefix + QStringLiteral("name"), name);
                changed = true;
            }
            const QString mfr = mo.value(QStringLiteral("manufacturer")).toString();
            if (!mfr.isEmpty()) {
                snapshot.set(prefix + QStringLiteral("manufacturer"), mfr);
            }
            const QString serial = mo.value(QStringLiteral("serial")).toString();
            if (!serial.isEmpty()) {
                snapshot.set(prefix + QStringLiteral("serial"), serial);
            }
            const QString week = mo.value(QStringLiteral("weekOfManufacture")).toString();
            const QString year = mo.value(QStringLiteral("yearOfManufacture")).toString();
            if (!year.isEmpty()) {
                snapshot.set(prefix + QStringLiteral("manufactDate"),
                             QStringLiteral("%1 年 %2 周").arg(year).arg(week));
            }
            const QString wmm = mo.value(QStringLiteral("screenWidthMm")).toString();
            const QString hmm = mo.value(QStringLiteral("screenHeightMm")).toString();
            if (!wmm.isEmpty() && !hmm.isEmpty()) {
                snapshot.set(prefix + QStringLiteral("physicalSize"),
                             QStringLiteral("%1 毫米 x %2 毫米").arg(wmm).arg(hmm));
            }
            const QString inches = mo.value(QStringLiteral("screenSizeInches")).toString();
            if (!inches.isEmpty()) {
                snapshot.set(prefix + QStringLiteral("sizeInches"), inches);
            }
            const QString aspect = mo.value(QStringLiteral("aspectRatio")).toString();
            if (!aspect.isEmpty()) snapshot.set(prefix + QStringLiteral("aspectRatio"), aspect);
            const QString gamma = mo.value(QStringLiteral("gamma")).toString();
            if (!gamma.isEmpty()) snapshot.set(prefix + QStringLiteral("gamma"), gamma);
            const QString res = mo.value(QStringLiteral("maxResolution")).toString();
            if (!res.isEmpty()) snapshot.set(prefix + QStringLiteral("maxResolution"), res);
            const QString pm = mo.value(QStringLiteral("powerManagement")).toString();
            if (!pm.isEmpty()) snapshot.set(prefix + QStringLiteral("powerManagement"), pm);
            const QString primary = mo.value(QStringLiteral("isPrimary")).toString();
            if (!primary.isEmpty()) snapshot.set(prefix + QStringLiteral("isPrimary"), primary);
            ++index;
        }
        snapshot.set(QStringLiteral("monitors.count"), index);
    }
    // 键盘列表（数组）
    const QJsonValue kbValue = root.value(QStringLiteral("keyboards"));
    if (kbValue.isArray()) {
        const QJsonArray kbArr = kbValue.toArray();
        int index = 0;
        for (const QJsonValue &kv : kbArr) {
            if (!kv.isObject()) continue;
            const QString name = kv.toObject().value(QStringLiteral("name")).toString();
            if (!name.isEmpty()) {
                snapshot.set(QStringLiteral("keyboards.%1.name").arg(index), name);
                changed = true;
            }
            ++index;
        }
        snapshot.set(QStringLiteral("keyboards.count"), index);
    }
    // 鼠标列表（数组）
    const QJsonValue mouseValue = root.value(QStringLiteral("mice"));
    if (mouseValue.isArray()) {
        const QJsonArray mouseArr = mouseValue.toArray();
        int index = 0;
        for (const QJsonValue &mv : mouseArr) {
            if (!mv.isObject()) continue;
            const QString name = mv.toObject().value(QStringLiteral("name")).toString();
            if (!name.isEmpty()) {
                snapshot.set(QStringLiteral("mice.%1.name").arg(index), name);
                changed = true;
            }
            ++index;
        }
        snapshot.set(QStringLiteral("mice.count"), index);
    }
    if (!changed && error) *error = QStringLiteral("传感器桥接快照没有可用字段");
    return changed;
}

bool applyNvidiaSmiCsv(const QByteArray &csv, HardwareSnapshot &snapshot, QString *error)
{
    const QStringList lines = QString::fromUtf8(csv).split(QRegExp(QStringLiteral("[\\r\\n]+")), QString::SkipEmptyParts);
    if (lines.isEmpty()) {
        if (error) *error = QStringLiteral("nvidia-smi 没有输出");
        return false;
    }
    const QStringList fields = csvFields(lines.first());
    if (fields.size() < 9) {
        if (error) *error = QStringLiteral("nvidia-smi 输出字段不足");
        return false;
    }
    bool changed = false;
    if (!fields.at(0).trimmed().isEmpty()) {
        snapshot.set(QStringLiteral("显卡名称"), fields.at(0).trimmed());
        changed = true;
    }
    const QStringList keys = QStringList() << QStringLiteral("显卡温度") << QStringLiteral("显卡使用率")
        << QStringLiteral("显卡频率") << QStringLiteral("显卡功耗") << QStringLiteral("显卡风扇转速")
        << QStringLiteral("gpu.memory.used") << QStringLiteral("gpu.memory.free") << QStringLiteral("gpu.memory.total");
    for (int i = 0; i < keys.size(); ++i) {
        double value = 0;
        if (!csvNumber(fields, i + 1, value)) continue;
        if (keys.at(i) == QStringLiteral("显卡风扇转速") && (value < 0 || value > 100)) continue;
        snapshot.set(keys.at(i), value);
        changed = true;
    }
    if (!changed && error) *error = QStringLiteral("nvidia-smi 输出没有可用字段");
    return changed;
}

bool applyMemoryChipCsv(const QByteArray &csv, HardwareSnapshot &snapshot, QString *error)
{
    QString text;
    if (csv.size() >= 2 && static_cast<unsigned char>(csv.at(0)) == 0xFF &&
        static_cast<unsigned char>(csv.at(1)) == 0xFE) {
        text = QString::fromUtf16(reinterpret_cast<const ushort *>(csv.constData() + 2), (csv.size() - 2) / 2);
    } else {
        text = QString::fromLocal8Bit(csv);
    }
    const QStringList lines = text.split(QRegExp(QStringLiteral("[\\r\\n]+")), QString::SkipEmptyParts);
    if (lines.isEmpty()) {
        if (error) *error = QStringLiteral("内存信息没有输出");
        return false;
    }

    const QStringList headers = csvFields(lines.first());
    const int capacityIndex = headers.indexOf(QStringLiteral("Capacity"));
    const int configuredClockIndex = headers.indexOf(QStringLiteral("ConfiguredClockSpeed"));
    const int manufacturerIndex = headers.indexOf(QStringLiteral("Manufacturer"));
    const int partNumberIndex = headers.indexOf(QStringLiteral("PartNumber"));
    const int memoryTypeIndex = headers.indexOf(QStringLiteral("SMBIOSMemoryType"));
    const int speedIndex = headers.indexOf(QStringLiteral("Speed"));
    if (capacityIndex < 0 || manufacturerIndex < 0 || partNumberIndex < 0) {
        if (error) *error = QStringLiteral("内存信息字段不足");
        return false;
    }

    quint64 totalBytes = 0;
    int moduleCount = 0;
    int clock = 0;
    int memoryType = 0;
    QString manufacturer;
    QString partNumber;
    for (int i = 1; i < lines.size(); ++i) {
        const QStringList fields = csvFields(lines.at(i));
        const int requiredCount = qMax(capacityIndex, qMax(manufacturerIndex, partNumberIndex)) + 1;
        if (fields.size() < requiredCount) continue;
        bool capacityOk = false;
        const quint64 capacity = fields.at(capacityIndex).toULongLong(&capacityOk);
        if (!capacityOk || capacity == 0) continue;
        totalBytes += capacity;
        ++moduleCount;
        if (manufacturer.isEmpty()) manufacturer = fields.at(manufacturerIndex).trimmed();
        if (partNumber.isEmpty()) partNumber = fields.at(partNumberIndex).trimmed();
        if (clock <= 0) {
            if (configuredClockIndex >= 0 && configuredClockIndex < fields.size())
                clock = fields.at(configuredClockIndex).toInt();
            if (clock <= 0 && speedIndex >= 0 && speedIndex < fields.size())
                clock = fields.at(speedIndex).toInt();
        }
        if (memoryType <= 0 && memoryTypeIndex >= 0 && memoryTypeIndex < fields.size())
            memoryType = fields.at(memoryTypeIndex).toInt();
    }
    if (moduleCount == 0) {
        if (error) *error = QStringLiteral("内存信息没有有效内存条");
        return false;
    }

    QString generation;
    switch (memoryType) {
    case 20: generation = QStringLiteral("DDR"); break;
    case 21: generation = QStringLiteral("DDR2"); break;
    case 24: generation = QStringLiteral("DDR3"); break;
    case 26: generation = QStringLiteral("DDR4"); break;
    case 34: generation = QStringLiteral("DDR5"); break;
    default: break;
    }
    const double totalGiB = static_cast<double>(totalBytes) / (1024.0 * 1024.0 * 1024.0);
    const QString capacityText = QString::number(totalGiB, 'f', qAbs(totalGiB - qRound64(totalGiB)) < 0.05 ? 0 : 1);
    QString model = (manufacturer + QLatin1Char(' ') + partNumber).trimmed();
    if (model.isEmpty()) model = QStringLiteral("RAM");
    snapshot.set(QStringLiteral("内存名称"), QStringLiteral("%1 %2 %3 GB × %4")
        .arg(model, generation, capacityText).arg(moduleCount).replace(QRegExp(QStringLiteral("\\s+")), QStringLiteral(" ")));
    if (clock > 0) snapshot.set(QStringLiteral("内存频率"), clock);
    return true;
}

void updateDate(HardwareSnapshot &snapshot, const QDateTime &dateTime)
{
    snapshot.set(QStringLiteral("年"), dateTime.toString(QStringLiteral("yyyy")));
    snapshot.set(QStringLiteral("月"), dateTime.toString(QStringLiteral("MM")));
    snapshot.set(QStringLiteral("日"), dateTime.toString(QStringLiteral("dd")));
    snapshot.set(QStringLiteral("时"), dateTime.toString(QStringLiteral("HH")));
    snapshot.set(QStringLiteral("分"), dateTime.toString(QStringLiteral("mm")));
    snapshot.set(QStringLiteral("秒"), dateTime.toString(QStringLiteral("ss")));
    const QStringList weeks = QStringList() << QStringLiteral("周一") << QStringLiteral("周二")
        << QStringLiteral("周三") << QStringLiteral("周四") << QStringLiteral("周五")
        << QStringLiteral("周六") << QStringLiteral("周日");
    snapshot.set(QStringLiteral("星期"), weeks.value(dateTime.date().dayOfWeek() - 1));
}

bool counterRate(quint64 current, quint64 previous, qint64 elapsedMs,
                 quint64 counterModulus, double &kilobytesPerSecond)
{
    if (elapsedMs <= 0) return false;
    quint64 delta = 0;
    if (current >= previous) {
        delta = current - previous;
    } else {
        if (counterModulus == 0 || previous >= counterModulus || current >= counterModulus)
            return false;
        delta = counterModulus - previous + current;
    }
    kilobytesPerSecond = static_cast<double>(delta) * 1000.0 / 1024.0 / static_cast<double>(elapsedMs);
    return qIsFinite(kilobytesPerSecond);
}

}
