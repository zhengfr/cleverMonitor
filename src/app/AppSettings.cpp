#include "AppSettings.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QSaveFile>

AppSettings::AppSettings()
    : m_filePath(defaultFilePath())
{
}

QString AppSettings::defaultFilePath()
{
    return QDir(QCoreApplication::applicationDirPath()).absoluteFilePath(QStringLiteral("config/settings.json"));
}

bool AppSettings::load(const QString &filePath, QString *error)
{
    m_filePath = filePath;
    QFile file(filePath);
    if (!file.exists())
        return true;
    if (!file.open(QIODevice::ReadOnly)) {
        if (error) *error = QStringLiteral("无法读取设置");
        return false;
    }
    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(file.readAll(), &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
        if (error) *error = QStringLiteral("设置文件无效：%1").arg(parseError.errorString());
        return false;
    }
    m_values = document.object();
    return true;
}

bool AppSettings::save(QString *error) const
{
    QDir().mkpath(QFileInfo(m_filePath).absolutePath());
    QSaveFile file(m_filePath);
    if (!file.open(QIODevice::WriteOnly)) {
        if (error) *error = QStringLiteral("无法保存设置");
        return false;
    }
    file.write(QJsonDocument(m_values).toJson(QJsonDocument::Indented));
    if (!file.commit()) {
        if (error) *error = QStringLiteral("设置写入失败");
        return false;
    }
    return true;
}

QString AppSettings::filePath() const
{
    return m_filePath;
}

QString AppSettings::dataRoot() const
{
    return m_values.value(QStringLiteral("dataRoot")).toString(
        QDir(QCoreApplication::applicationDirPath()).absoluteFilePath(QStringLiteral("data")));
}

QString AppSettings::templatesRoot() const
{
    return QDir(dataRoot()).absoluteFilePath(QStringLiteral("templates"));
}

QSize AppSettings::screenSize() const
{
    return QSize(m_values.value(QStringLiteral("screenWidth")).toInt(480),
                 m_values.value(QStringLiteral("screenHeight")).toInt(320));
}

void AppSettings::setScreenSize(const QSize &size)
{
    m_values.insert(QStringLiteral("screenWidth"), size.width());
    m_values.insert(QStringLiteral("screenHeight"), size.height());
}

QVariant AppSettings::value(const QString &key, const QVariant &fallback) const
{
    const QJsonValue found = m_values.value(key);
    return found.isUndefined() ? fallback : found.toVariant();
}

void AppSettings::setValue(const QString &key, const QVariant &newValue)
{
    m_values.insert(key, QJsonValue::fromVariant(newValue));
}
