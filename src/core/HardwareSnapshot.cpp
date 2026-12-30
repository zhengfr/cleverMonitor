#include "HardwareSnapshot.h"

#include <QDateTime>

void HardwareSnapshot::set(const QString &key, const QVariant &value)
{
    m_values.insert(key, value);
}

void HardwareSnapshot::remove(const QString &key)
{
    m_values.remove(key);
}

void HardwareSnapshot::merge(const HardwareSnapshot &other)
{
    for (QHash<QString, QVariant>::const_iterator it = other.m_values.constBegin();
         it != other.m_values.constEnd(); ++it)
        m_values.insert(it.key(), it.value());
}

QVariant HardwareSnapshot::value(const QString &key) const
{
    return m_values.value(key);
}

bool HardwareSnapshot::contains(const QString &key) const
{
    return m_values.contains(key) && m_values.value(key).isValid();
}

double HardwareSnapshot::number(const QString &key, bool *ok) const
{
    bool converted = false;
    const double result = m_values.value(key).toDouble(&converted);
    if (ok)
        *ok = contains(key) && converted;
    return result;
}

QString HardwareSnapshot::text(const QString &key) const
{
    return contains(key) ? m_values.value(key).toString() : QStringLiteral("--");
}

const QHash<QString, QVariant> &HardwareSnapshot::all() const
{
    return m_values;
}

HardwareSnapshot HardwareSnapshot::mock()
{
    HardwareSnapshot s;
    s.set(QStringLiteral("cpu名称"), QStringLiteral("Intel Core i7-13700K"));
    s.set(QStringLiteral("cpu温度"), 52);
    s.set(QStringLiteral("cpu使用率"), 37);
    s.set(QStringLiteral("cpu频率"), 3200);
    s.set(QStringLiteral("cpu功耗"), 65.0);
    s.set(QStringLiteral("显卡名称"), QStringLiteral("NVIDIA RTX 4070"));
    s.set(QStringLiteral("显卡温度"), 61);
    s.set(QStringLiteral("显卡使用率"), 52);
    s.set(QStringLiteral("显卡频率"), 1800);
    s.set(QStringLiteral("显卡功耗"), 120.0);
    s.set(QStringLiteral("显卡风扇转速"), 62);
    s.set(QStringLiteral("游戏帧率"), 144.0);
    s.set(QStringLiteral("内存名称"), QStringLiteral("DDR4 16GB"));
    s.set(QStringLiteral("内存使用率"), 68);
    s.set(QStringLiteral("内存频率"), 2400);
    s.set(QStringLiteral("网络上行速度"), 1228.8);
    s.set(QStringLiteral("网络下行速度"), 12902.4);
    s.set(QStringLiteral("城市温度"), 26);
    s.set(QStringLiteral("城市湿度"), 55);
    s.set(QStringLiteral("城市名称"), QStringLiteral("深圳"));
    s.set(QStringLiteral("空气指数"), 35);
    s.set(QStringLiteral("天气情况"), QStringLiteral("晴"));
    const QDateTime now = QDateTime::currentDateTime();
    s.set(QStringLiteral("年"), now.toString(QStringLiteral("yyyy")));
    s.set(QStringLiteral("月"), now.toString(QStringLiteral("MM")));
    s.set(QStringLiteral("日"), now.toString(QStringLiteral("dd")));
    s.set(QStringLiteral("时"), now.toString(QStringLiteral("HH")));
    s.set(QStringLiteral("分"), now.toString(QStringLiteral("mm")));
    s.set(QStringLiteral("秒"), now.toString(QStringLiteral("ss")));
    const QStringList weeks = QStringList() << QStringLiteral("星期一") << QStringLiteral("星期二")
        << QStringLiteral("星期三") << QStringLiteral("星期四") << QStringLiteral("星期五")
        << QStringLiteral("星期六") << QStringLiteral("星期日");
    s.set(QStringLiteral("星期"), weeks.value(now.date().dayOfWeek() - 1));
    return s;
}
