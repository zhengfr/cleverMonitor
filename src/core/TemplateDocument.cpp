#include "TemplateDocument.h"

#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QUuid>

TemplateDocument::TemplateDocument()
    : name(QStringLiteral("未命名模板")), width(480), height(320)
{
}

bool TemplateDocument::validateSize(int w, int h, QString *error)
{
    // 支持范围：16×16 到 4096×4096（覆盖手机竖屏 1080x3200 等高分辨率）
    if (w < 16 || h < 16 || w > 4096 || h > 4096) {
        if (error) *error = QStringLiteral("分辨率范围为 16×16 至 4096×4096");
        return false;
    }
    return true;
}

QSize TemplateDocument::readSize(const QString &directory)
{
    QFile file(QDir(directory).absoluteFilePath(QStringLiteral("template.json")));
    if (!file.open(QIODevice::ReadOnly)) return QSize();
    const QJsonDocument json = QJsonDocument::fromJson(file.readAll());
    if (!json.isObject()) return QSize();
    const QJsonObject rootObject = json.object();
    const QSize size(rootObject.value(QStringLiteral("width")).toInt(),
                     rootObject.value(QStringLiteral("height")).toInt());
    return validateSize(size.width(), size.height()) ? size : QSize();
}

bool TemplateDocument::load(const QString &directory, QString *error)
{
    QFile file(QDir(directory).absoluteFilePath(QStringLiteral("template.json")));
    if (!file.open(QIODevice::ReadOnly)) {
        if (error) *error = QStringLiteral("无法打开 %1").arg(file.fileName());
        return false;
    }
    QJsonParseError parseError;
    const QJsonDocument json = QJsonDocument::fromJson(file.readAll(), &parseError);
    if (parseError.error != QJsonParseError::NoError || !json.isObject()) {
        if (error) *error = QStringLiteral("模板 JSON 无效：%1").arg(parseError.errorString());
        return false;
    }
    const QJsonObject rootObject = json.object();
    const int parsedWidth = rootObject.value(QStringLiteral("width")).toInt();
    const int parsedHeight = rootObject.value(QStringLiteral("height")).toInt();
    if (!validateSize(parsedWidth, parsedHeight, error))
        return false;
    QList<Component> parsedComponents;
    const QJsonArray array = rootObject.value(QStringLiteral("components")).toArray();
    for (int i = 0; i < array.size(); ++i) {
        if (!array.at(i).isObject()) {
            if (error) *error = QStringLiteral("第 %1 个组件不是对象").arg(i + 1);
            return false;
        }
        Component component;
        QString componentError;
        if (!component.fromJson(array.at(i).toObject(), &componentError)) {
            if (error) *error = QStringLiteral("第 %1 个组件：%2").arg(i + 1).arg(componentError);
            return false;
        }
        if (component.id.isEmpty())
            component.id = QUuid::createUuid().toString();
        parsedComponents.append(component);
    }
    m_root = QDir(directory);
    name = rootObject.value(QStringLiteral("name")).toString(m_root.dirName());
    width = parsedWidth;
    height = parsedHeight;
    components = parsedComponents;
    const QImage loadedBackground(resolvedPath(QStringLiteral("back.png")));
    m_background = loadedBackground.isNull() ? QImage(width, height, QImage::Format_ARGB32) : loadedBackground;
    if (loadedBackground.isNull())
        m_background.fill(Qt::black);
    return true;
}

bool TemplateDocument::save(const QString &directory, QString *error) const
{
    if (!validateSize(width, height, error))
        return false;
    QDir destination(directory);
    if (!destination.exists() && !QDir().mkpath(destination.absolutePath())) {
        if (error) *error = QStringLiteral("无法创建模板目录");
        return false;
    }
    QJsonObject rootObject;
    rootObject.insert(QStringLiteral("version"), 1);
    rootObject.insert(QStringLiteral("name"), name);
    rootObject.insert(QStringLiteral("width"), width);
    rootObject.insert(QStringLiteral("height"), height);
    QJsonArray array;
    for (int i = 0; i < components.size(); ++i) {
        Component component = components.at(i);
        component.z = i;
        array.append(component.toJson());
    }
    rootObject.insert(QStringLiteral("components"), array);
    QSaveFile file(destination.absoluteFilePath(QStringLiteral("template.json")));
    if (!file.open(QIODevice::WriteOnly)) {
        if (error) *error = QStringLiteral("无法写入 %1").arg(file.fileName());
        return false;
    }
    file.write(QJsonDocument(rootObject).toJson(QJsonDocument::Indented));
    if (!file.commit()) {
        if (error) *error = QStringLiteral("模板保存失败");
        return false;
    }
    if (!m_background.isNull() && !m_background.save(destination.absoluteFilePath(QStringLiteral("back.png")))) {
        if (error) *error = QStringLiteral("背景图保存失败");
        return false;
    }
    return true;
}

QString TemplateDocument::directory() const
{
    return m_root.absolutePath();
}

QDir TemplateDocument::root() const
{
    return m_root;
}

QString TemplateDocument::resolvedPath(const QString &relative) const
{
    if (relative.isEmpty() || m_root.absolutePath().isEmpty() || QDir::isAbsolutePath(relative))
        return QString();
    const QString rootPath = QDir::cleanPath(m_root.absolutePath());
    const QString path = QDir::cleanPath(m_root.absoluteFilePath(relative));
    if (!path.startsWith(rootPath + QLatin1Char('/'), Qt::CaseInsensitive))
        return QString();
    return path;
}

QImage TemplateDocument::background() const
{
    return m_background;
}

void TemplateDocument::setBackground(const QImage &image)
{
    m_background = image;
}

TemplateDocument TemplateDocument::createDefault(const QString &templateName)
{
    TemplateDocument document;
    document.name = templateName;
    document.m_background = QImage(document.width, document.height, QImage::Format_ARGB32);
    document.m_background.fill(QColor(12, 20, 30));
    Component title;
    title.id = QUuid::createUuid().toString();
    title.type = Component::Text;
    title.content = QStringLiteral("CLEVER MONITOR");
    title.x = 24;
    title.y = 48;
    title.fontSize = 26;
    title.color = QColor(80, 210, 255);
    document.components.append(title);
    Component cpu;
    cpu.id = QUuid::createUuid().toString();
    cpu.type = Component::Data;
    cpu.name = QStringLiteral("cpu使用率");
    cpu.x = 24;
    cpu.y = 100;
    cpu.z = 1;
    cpu.fontSize = 24;
    cpu.color = Qt::white;
    document.components.append(cpu);
    Component bar;
    bar.id = QUuid::createUuid().toString();
    bar.type = Component::Bar;
    bar.name = QStringLiteral("cpu使用率");
    bar.x = 24;
    bar.y = 120;
    bar.z = 2;
    bar.width = 260;
    bar.height = 18;
    bar.arc = 6;
    bar.borderWidth = 1;
    bar.color = QColor(80, 210, 255);
    bar.borderColor = QColor(50, 70, 85);
    document.components.append(bar);
    return document;
}
