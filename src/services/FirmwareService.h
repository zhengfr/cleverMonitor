#ifndef FIRMWARESERVICE_H
#define FIRMWARESERVICE_H

#include <QElapsedTimer>
#include <QObject>
#include <QString>
#include <QTimer>

class ITransport;

class FirmwareService : public QObject
{
    Q_OBJECT
public:
    explicit FirmwareService(QObject *parent = 0);

    void start(ITransport *transport, const QString &firmwareFile);
    void cancel();
    bool isRunning() const;

    static QString findBootDrive();
    static bool copyFirmware(const QString &firmwareFile, const QString &bootDrive,
                             QString *error = 0);

signals:
    void statusChanged(const QString &status);
    void finished(bool success, const QString &message);

private slots:
    void pollBootDrive();

private:
    QTimer m_timer;
    QElapsedTimer m_elapsed;
    QString m_firmwareFile;
    bool m_running;
};

#endif
