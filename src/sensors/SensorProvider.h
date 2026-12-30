#ifndef SENSORPROVIDER_H
#define SENSORPROVIDER_H

#include <QObject>

#include "../core/HardwareSnapshot.h"

class SensorProvider : public QObject
{
    Q_OBJECT
public:
    explicit SensorProvider(QObject *parent = 0) : QObject(parent) {}
    virtual ~SensorProvider() {}

    static SensorProvider *create(QObject *parent = 0);

    virtual void start() = 0;
    virtual void stop() = 0;
    virtual HardwareSnapshot snapshot() const = 0;
    virtual QString description() const = 0;
    virtual void resetExtrema() = 0;

signals:
    void updated(const HardwareSnapshot &snapshot);
    void statusChanged(const QString &status);
    // 运行依赖缺失（如缺少 .NET Framework），携带可打开的下载地址
    void dependencyMissing(const QString &detail, const QString &downloadUrl);
};
#endif
