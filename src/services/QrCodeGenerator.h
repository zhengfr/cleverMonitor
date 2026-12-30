#ifndef QRCODEGENERATOR_H
#define QRCODEGENERATOR_H

#include <QImage>
#include <QString>

class QrCodeGenerator
{
public:
    static QImage generate(const QString &text, int moduleSize = 4, int quietZone = 4);
};

#endif
