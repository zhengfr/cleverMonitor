#include "AutoStart.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <QSettings>

namespace {
#ifndef Q_OS_WIN
QString autoStartFile()
{
#ifdef Q_OS_MAC
    return QDir::home().absoluteFilePath(QStringLiteral("Library/LaunchAgents/com.clevermonitor.app.plist"));
#else
    return QDir::home().absoluteFilePath(QStringLiteral(".config/autostart/clever-monitor.desktop"));
#endif
}

bool writeAutoStartFile(QString *error)
{
    const QString path = autoStartFile();
    QDir().mkpath(QFileInfo(path).absolutePath());
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        if (error) *error = QStringLiteral("无法创建自启动配置：%1").arg(file.errorString());
        return false;
    }
#ifdef Q_OS_MAC
    const QString program = QCoreApplication::applicationFilePath().toHtmlEscaped();
    const QByteArray contents = QStringLiteral(
        "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
        "<!DOCTYPE plist PUBLIC \"-//Apple//DTD PLIST 1.0//EN\" "
        "\"http://www.apple.com/DTDs/PropertyList-1.0.dtd\">\n"
        "<plist version=\"1.0\"><dict>\n"
        "<key>Label</key><string>com.clevermonitor.app</string>\n"
        "<key>ProgramArguments</key><array><string>%1</string></array>\n"
        "<key>RunAtLoad</key><true/>\n"
        "</dict></plist>\n").arg(program).toUtf8();
#else
    QString program = QDir::toNativeSeparators(QCoreApplication::applicationFilePath());
    program.replace(QLatin1Char('\\'), QStringLiteral("\\\\"));
    program.replace(QLatin1Char('"'), QStringLiteral("\\\""));
    program.replace(QLatin1Char('$'), QStringLiteral("\\$"));
    program.replace(QLatin1Char('`'), QStringLiteral("\\`"));
    const QByteArray contents = QStringLiteral(
        "[Desktop Entry]\n"
        "Type=Application\n"
        "Name=CleverMonitor\n"
        "Exec=\"%1\"\n"
        "X-GNOME-Autostart-enabled=true\n").arg(program).toUtf8();
#endif
    file.write(contents);
    if (!file.commit()) {
        if (error) *error = QStringLiteral("无法保存自启动配置");
        return false;
    }
    return true;
}
#endif
}

bool AutoStart::isEnabled()
{
#ifdef Q_OS_WIN
    QSettings settings(QStringLiteral("HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Run"),
                       QSettings::NativeFormat);
    return settings.contains(QStringLiteral("CleverMonitor"));
#else
    return QFileInfo::exists(autoStartFile());
#endif
}

bool AutoStart::setEnabled(bool enabled, QString *error)
{
#ifdef Q_OS_WIN
    QSettings settings(QStringLiteral("HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Run"),
                       QSettings::NativeFormat);
    if (enabled) {
        const QString command = QStringLiteral("\"%1\"")
            .arg(QDir::toNativeSeparators(QCoreApplication::applicationFilePath()));
        settings.setValue(QStringLiteral("CleverMonitor"), command);
    } else {
        settings.remove(QStringLiteral("CleverMonitor"));
    }
    settings.sync();
    if (settings.status() != QSettings::NoError) {
        if (error) *error = QStringLiteral("无法更新 Windows 自启动注册表项");
        return false;
    }
    return true;
#else
    if (enabled) return writeAutoStartFile(error);
    const QString path = autoStartFile();
    if (!QFileInfo::exists(path) || QFile::remove(path)) return true;
    if (error) *error = QStringLiteral("无法移除自启动配置");
    return false;
#endif
}
