#ifndef SENSORPARSERS_H
#define SENSORPARSERS_H

#include <QByteArray>
#include <QDateTime>

#include "../core/HardwareSnapshot.h"

namespace SensorParsers
{
bool applySensorBridgeJson(const QByteArray &json, HardwareSnapshot &snapshot, QString *error = 0);
bool applyNvidiaSmiCsv(const QByteArray &csv, HardwareSnapshot &snapshot, QString *error = 0);
bool applyMemoryChipCsv(const QByteArray &csv, HardwareSnapshot &snapshot, QString *error = 0);
void updateDate(HardwareSnapshot &snapshot, const QDateTime &dateTime);
bool counterRate(quint64 current, quint64 previous, qint64 elapsedMs,
                 quint64 counterModulus, double &kilobytesPerSecond);
}
#endif
