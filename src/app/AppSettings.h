#ifndef APPSETTINGS_H
#define APPSETTINGS_H

#include <QJsonObject>
#include <QSize>
#include <QString>

class AppSettings
{
public:
    AppSettings();

    bool load(const QString &filePath, QString *error = 0);
    bool save(QString *error = 0) const;
    QString filePath() const;
    QString dataRoot() const;
    QString templatesRoot() const;
    QSize screenSize() const;
    void setScreenSize(const QSize &size);
    QVariant value(const QString &key, const QVariant &fallback = QVariant()) const;
    void setValue(const QString &key, const QVariant &value);
    static QString defaultFilePath();

private:
    QString m_filePath;
    QJsonObject m_values;
};

#endif
