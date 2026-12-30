#include "Component.h"

#include <QJsonArray>
#include <QtMath>

namespace {
QString colorToJson(const QColor &color)
{
    return color.name(QColor::HexArgb);
}

QColor colorFromJson(const QJsonValue &value, const QColor &fallback)
{
    const QColor color(value.toString());
    return color.isValid() ? color : fallback;
}

QString oneDecimal(double value)
{
    return QString::number(value, 'f', 1);
}

QString numberWithUnit(const HardwareSnapshot &snapshot, const QString &key,
                       bool unit, const QString &suffix, int decimals = 0)
{
    bool ok = false;
    const double number = snapshot.number(key, &ok);
    if (!ok)
        return QStringLiteral("--");
    const QString text = decimals ? oneDecimal(number) : QString::number(qRound64(number));
    return unit ? text + suffix : text;
}

QString netSpeed(const HardwareSnapshot &snapshot, const QString &key)
{
    bool ok = false;
    double speed = snapshot.number(key, &ok);
    if (!ok)
        return QStringLiteral("--");
    if (speed < 100.0)
        return oneDecimal(speed) + QStringLiteral(" K/s");
    if (speed < 1000.0)
        return QString::number(static_cast<int>(speed)) + QStringLiteral(" K/s");
    return oneDecimal(speed / 1024.0) + QStringLiteral(" M/s");
}
}

Component::Component()
    : type(Text), x(0), y(0), z(0), width(100), height(40),
      fontName(QStringLiteral("Microsoft YaHei")), fontSize(20),
      alignment(QStringLiteral("left")), unit(true), stroke(false),
      color(Qt::white), strokeColor(Qt::black), borderColor(Qt::gray),
      interval(100), stretch(false), shapeType(QStringLiteral("strokeRect")),
      direction(QStringLiteral("horizontal")), style(QStringLiteral("style1")),
      arc(0), lineWidth(1), borderWidth(1)
{
}

QString Component::typeName(Type type)
{
    switch (type) {
    case Text: return QStringLiteral("text");
    case Image: return QStringLiteral("image");
    case Shape: return QStringLiteral("shape");
    case Bar: return QStringLiteral("bar");
    case Data: return QStringLiteral("data");
    case Anim: return QStringLiteral("anim");
    }
    return QString();
}

Component::Type Component::typeFromName(const QString &name, bool *ok)
{
    bool valid = true;
    Type result = Text;
    const QString lower = name.toLower();
    if (lower == QStringLiteral("text")) result = Text;
    else if (lower == QStringLiteral("image")) result = Image;
    else if (lower == QStringLiteral("shape")) result = Shape;
    else if (lower == QStringLiteral("bar")) result = Bar;
    else if (lower == QStringLiteral("data")) result = Data;
    else if (lower == QStringLiteral("anim")) result = Anim;
    else valid = false;
    if (ok)
        *ok = valid;
    return result;
}

QString Component::typeName() const
{
    return typeName(type);
}

QString Component::canonicalDataKey(const QString &name, Type type)
{
    if (type != Data && type != Bar)
        return name;

    QString key = name;
    if (key.startsWith(QStringLiteral("bar.")))
        key = key.mid(4);

    // weather 键映射（注意：模板里直接写 weather.temp / weather.humidity）
    // 和风天气/彩云天气数据进入 snapshot 时已归一化到 "城市温度" / "城市湿度"
    // 这里把模板的 weather.temp 也映射到城市温度，避免 24 处 weather.temp 永远显示 "--"
    if (key == QStringLiteral("weather.temp") || key == QStringLiteral("城市温度") ||
        key == QStringLiteral("地区温度"))
        return type == Bar ? QStringLiteral("地区温度") : QStringLiteral("城市温度");
    if (key == QStringLiteral("weather.humidity") || key == QStringLiteral("城市湿度") ||
        key == QStringLiteral("地区湿度"))
        return type == Bar ? QStringLiteral("地区湿度") : QStringLiteral("城市湿度");

    static const struct { const char *legacy; const char *canonical; } mappings[] = {
        {"cpu.name", "cpu名称"}, {"cpu.temp", "cpu温度"},
        {"cpu.clock", "cpu频率"}, {"cpu.usage", "cpu使用率"}, {"cpu.power", "cpu功耗"},
        {"gpu.name", "显卡名称"}, {"gpu.temp", "显卡温度"},
        {"gpu.clock", "显卡频率"}, {"gpu.usage", "显卡使用率"},
        {"gpu.power", "显卡功耗"}, {"gpu.fan", "显卡风扇转速"},
        {"game.fps", "游戏帧率"}, {"memory.name", "内存名称"},
        {"memory.usage", "内存使用率"}, {"memory.clock", "内存频率"},
        {"net.up", "网络上行速度"}, {"net.down", "网络下行速度"},
        {"date.year", "年"}, {"date.month", "月"}, {"date.day", "日"},
        {"date.hour", "时"}, {"date.minute", "分"}, {"date.second", "秒"},
        {"date.week", "星期"}, {"weather.city", "城市名称"},
        {"weather.aqi", "空气指数"}, {"weather.text", "天气情况"}
    };
    for (size_t i = 0; i < sizeof(mappings) / sizeof(mappings[0]); ++i) {
        if (key == QLatin1String(mappings[i].legacy))
            return QString::fromUtf8(mappings[i].canonical);
    }
    return key;
}

QJsonObject Component::toJson() const
{
    QJsonObject o;
    o.insert(QStringLiteral("id"), id);
    o.insert(QStringLiteral("type"), typeName());
    o.insert(QStringLiteral("x"), x);
    o.insert(QStringLiteral("y"), y);
    o.insert(QStringLiteral("z"), z);
    o.insert(QStringLiteral("width"), width);
    o.insert(QStringLiteral("height"), height);
    if (!name.isEmpty()) o.insert(QStringLiteral("name"), name);
    if (!content.isEmpty()) o.insert(QStringLiteral("content"), content);
    if (type == Text || type == Data) {
        o.insert(QStringLiteral("font"), fontName);
        o.insert(QStringLiteral("fontSize"), fontSize);
        o.insert(QStringLiteral("alignment"), alignment);
        o.insert(QStringLiteral("color"), colorToJson(color));
    }
    if (type == Text) {
        o.insert(QStringLiteral("stroke"), stroke);
        o.insert(QStringLiteral("strokeColor"), colorToJson(strokeColor));
    }
    if (type == Data) o.insert(QStringLiteral("unit"), unit);
    if (type == Image) {
        o.insert(QStringLiteral("resource"), resource);
        o.insert(QStringLiteral("stretch"), stretch);
    }
    if (type == Anim) {
        o.insert(QStringLiteral("frames"), QJsonArray::fromStringList(frames));
        o.insert(QStringLiteral("interval"), interval);
    }
    if (type == Shape) {
        o.insert(QStringLiteral("shape"), shapeType);
        o.insert(QStringLiteral("arc"), arc);
        o.insert(QStringLiteral("lineWidth"), lineWidth);
        o.insert(QStringLiteral("color"), colorToJson(color));
    }
    if (type == Bar) {
        o.insert(QStringLiteral("direction"), direction);
        o.insert(QStringLiteral("style"), style);
        o.insert(QStringLiteral("arc"), arc);
        o.insert(QStringLiteral("borderWidth"), borderWidth);
        o.insert(QStringLiteral("color"), colorToJson(color));
        o.insert(QStringLiteral("borderColor"), colorToJson(borderColor));
    }
    return o;
}

bool Component::fromJson(const QJsonObject &o, QString *error)
{
    bool typeOk = false;
    const Type parsedType = typeFromName(o.value(QStringLiteral("type")).toString(), &typeOk);
    if (!typeOk) {
        if (error) *error = QStringLiteral("未知组件类型");
        return false;
    }
    type = parsedType;
    id = o.value(QStringLiteral("id")).toString();
    x = o.value(QStringLiteral("x")).toInt();
    y = o.value(QStringLiteral("y")).toInt();
    z = o.value(QStringLiteral("z")).toInt();
    width = o.value(QStringLiteral("width")).toInt(100);
    height = o.value(QStringLiteral("height")).toInt(40);
    name = canonicalDataKey(o.value(QStringLiteral("name")).toString(), type);
    content = o.value(QStringLiteral("content")).toString();
    fontName = o.value(QStringLiteral("font")).toString(QStringLiteral("Microsoft YaHei"));
    fontSize = o.value(QStringLiteral("fontSize")).toInt(20);
    alignment = o.value(QStringLiteral("alignment")).toString(QStringLiteral("left"));
    unit = o.value(QStringLiteral("unit")).toBool(true);
    stroke = o.value(QStringLiteral("stroke")).toBool(false);
    color = colorFromJson(o.value(QStringLiteral("color")), QColor(Qt::white));
    strokeColor = colorFromJson(o.value(QStringLiteral("strokeColor")), QColor(Qt::black));
    borderColor = colorFromJson(o.value(QStringLiteral("borderColor")), QColor(Qt::gray));
    resource = o.value(QStringLiteral("resource")).toString();
    frames = o.value(QStringLiteral("frames")).toVariant().toStringList();
    interval = o.value(QStringLiteral("interval")).toInt(100);
    stretch = o.value(QStringLiteral("stretch")).toBool(false);
    shapeType = o.value(QStringLiteral("shape")).toString(QStringLiteral("strokeRect"));
    direction = o.value(QStringLiteral("direction")).toString(QStringLiteral("horizontal"));
    style = o.value(QStringLiteral("style")).toString(QStringLiteral("style1"));
    arc = o.value(QStringLiteral("arc")).toInt();
    lineWidth = o.value(QStringLiteral("lineWidth")).toInt(1);
    borderWidth = o.value(QStringLiteral("borderWidth")).toInt(1);
    if (fontSize < 1 || interval < 0 || width < 0 || height < 0) {
        if (error) *error = QStringLiteral("组件尺寸、字号或动画间隔无效");
        return false;
    }
    return true;
}

QString Component::displayText(const HardwareSnapshot &s) const
{
    if (type == Text)
        return content;
    const QString key = canonicalDataKey(name, type);
    if (key == QStringLiteral("cpu温度") || key == QStringLiteral("显卡温度") ||
        key == QStringLiteral("城市温度") || key == QStringLiteral("地区温度"))
        return numberWithUnit(s, key == QStringLiteral("地区温度") ? QStringLiteral("城市温度") : key,
                              unit, QStringLiteral(" ℃"));
    if (key == QStringLiteral("cpu使用率") || key == QStringLiteral("显卡使用率") ||
        key == QStringLiteral("显卡风扇转速") || key == QStringLiteral("内存使用率") ||
        key == QStringLiteral("城市湿度") || key == QStringLiteral("地区湿度"))
        return numberWithUnit(s, key == QStringLiteral("地区湿度") ? QStringLiteral("城市湿度") : key,
                              unit, QStringLiteral(" %"));
    if (key == QStringLiteral("cpu频率") || key == QStringLiteral("显卡频率") || key == QStringLiteral("内存频率"))
        return numberWithUnit(s, key, unit, QStringLiteral(" MHz"));
    if (key == QStringLiteral("cpu功耗") || key == QStringLiteral("显卡功耗"))
        return numberWithUnit(s, key, unit, QStringLiteral(" W"), 1);
    if (key == QStringLiteral("游戏帧率"))
        return numberWithUnit(s, key, unit, QStringLiteral(" FPS"), 1);
    if (key == QStringLiteral("网络上行速度") || key == QStringLiteral("网络下行速度"))
        return netSpeed(s, key);
    if (key == QStringLiteral("空气指数")) {
        bool ok = false;
        const int aqi = static_cast<int>(s.number(key, &ok));
        if (!ok) return QStringLiteral("--");
        if (aqi <= 50) return QStringLiteral("优");
        if (aqi <= 100) return QStringLiteral("良");
        if (aqi <= 150) return QStringLiteral("中");
        return QStringLiteral("差");
    }
    return s.contains(key) ? s.text(key) : QStringLiteral("--");
}

QString Component::maxText(const HardwareSnapshot &s) const
{
    if (type == Text) return content;
    const QString key = canonicalDataKey(name, type);
    if (key == QStringLiteral("cpu温度") || key == QStringLiteral("显卡温度"))
        return unit ? QStringLiteral("100 ℃") : QStringLiteral("100");
    if (key == QStringLiteral("cpu使用率") || key == QStringLiteral("显卡使用率") ||
        key == QStringLiteral("显卡风扇转速") || key == QStringLiteral("内存使用率") ||
        key == QStringLiteral("城市湿度") || key == QStringLiteral("地区湿度"))
        return unit ? QStringLiteral("100 %") : QStringLiteral("100");
    if (key == QStringLiteral("cpu频率")) return unit ? QStringLiteral("5000 MHz") : QStringLiteral("5000");
    if (key == QStringLiteral("显卡频率")) return unit ? QStringLiteral("2800 MHz") : QStringLiteral("2800");
    if (key == QStringLiteral("cpu功耗")) return unit ? QStringLiteral("180.0 W") : QStringLiteral("180.0");
    if (key == QStringLiteral("显卡功耗")) return unit ? QStringLiteral("250.0 W") : QStringLiteral("250.0");
    if (key == QStringLiteral("游戏帧率")) return unit ? QStringLiteral("240.0 FPS") : QStringLiteral("240.0");
    if (key == QStringLiteral("网络上行速度") || key == QStringLiteral("网络下行速度")) return QStringLiteral("100.0 K/s");
    if (key == QStringLiteral("城市温度") || key == QStringLiteral("地区温度"))
        return unit ? QStringLiteral(" 20 ℃") : QStringLiteral(" 20");
    if (key == QStringLiteral("城市名称")) return QStringLiteral("XXXX");
    if (key == QStringLiteral("年")) return QStringLiteral("0000");
    if (key == QStringLiteral("月") || key == QStringLiteral("日") || key == QStringLiteral("时") ||
        key == QStringLiteral("分") || key == QStringLiteral("秒")) return QStringLiteral("00");
    return displayText(s);
}

double Component::barPercent(const HardwareSnapshot &s, bool *ok) const
{
    const QString key = canonicalDataKey(name, type);
    QString snapshotKey = key;
    if (key == QStringLiteral("地区温度")) snapshotKey = QStringLiteral("城市温度");
    if (key == QStringLiteral("地区湿度")) snapshotKey = QStringLiteral("城市湿度");
    bool valid = false;
    double value = s.number(snapshotKey, &valid);
    if (key == QStringLiteral("地区温度"))
        value = (value + 10.0) * 2.0;
    value = qBound(0.0, value, 100.0);
    if (ok) *ok = valid;
    return value;
}

QRect Component::bounds() const
{
    if (type == Bar && direction == QStringLiteral("vertical"))
        return QRect(x - (style == QStringLiteral("style1") ? borderWidth : 0),
                     y - (style == QStringLiteral("style1") ? borderWidth : 0), height, width);
    if (type == Shape && shapeType == QStringLiteral("line"))
        return QRect(QPoint(x, y), QPoint(width, height)).normalized().adjusted(-lineWidth - 2, -lineWidth - 2, lineWidth + 2, lineWidth + 2);
    return QRect(x, y, width, height);
}
