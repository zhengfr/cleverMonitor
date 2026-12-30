#ifndef COMPONENT_H
#define COMPONENT_H

#include <QColor>
#include <QJsonObject>
#include <QRect>
#include <QString>
#include <QStringList>

#include "HardwareSnapshot.h"

struct Component
{
    enum Type { Text, Image, Shape, Bar, Data, Anim };

    QString id;
    Type type;
    int x;
    int y;
    int z;
    int width;
    int height;
    QString name;
    QString content;
    QString fontName;
    int fontSize;
    QString alignment;
    bool unit;
    bool stroke;
    QColor color;
    QColor strokeColor;
    QColor borderColor;
    QString resource;
    QStringList frames;
    int interval;
    bool stretch;
    QString shapeType;
    QString direction;
    QString style;
    int arc;
    int lineWidth;
    int borderWidth;

    Component();
    QJsonObject toJson() const;
    bool fromJson(const QJsonObject &object, QString *error = 0);
    QString typeName() const;
    QString displayText(const HardwareSnapshot &snapshot) const;
    QString maxText(const HardwareSnapshot &snapshot) const;
    double barPercent(const HardwareSnapshot &snapshot, bool *ok = 0) const;
    QRect bounds() const;

    static QString typeName(Type type);
    static Type typeFromName(const QString &name, bool *ok = 0);
    static QString canonicalDataKey(const QString &name, Type type);
};

#endif
