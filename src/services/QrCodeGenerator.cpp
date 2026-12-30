#include "QrCodeGenerator.h"

#include <QtGlobal>

#include <stdexcept>

#include "../../third_party/qrcodegen/qrcodegen.hpp"

QImage QrCodeGenerator::generate(const QString &text, int moduleSize, int quietZone)
{
    if (text.isEmpty() || moduleSize <= 0 || quietZone < 0) return QImage();

    try {
        const QByteArray utf8 = text.toUtf8();
        const qrcodegen::QrCode qr = qrcodegen::QrCode::encodeText(
            utf8.constData(), qrcodegen::QrCode::Ecc::MEDIUM);
        const int dimension = (qr.getSize() + quietZone * 2) * moduleSize;
        QImage image(dimension, dimension, QImage::Format_Mono);
        image.fill(1);
        for (int y = 0; y < qr.getSize(); ++y) {
            for (int x = 0; x < qr.getSize(); ++x) {
                if (!qr.getModule(x, y)) continue;
                for (int dy = 0; dy < moduleSize; ++dy) {
                    uchar *line = image.scanLine((y + quietZone) * moduleSize + dy);
                    for (int dx = 0; dx < moduleSize; ++dx) {
                        const int pixelX = (x + quietZone) * moduleSize + dx;
                        const int byteIndex = pixelX / 8;
                        const uchar mask = static_cast<uchar>(0x80 >> (pixelX % 8));
                        line[byteIndex] = static_cast<uchar>(line[byteIndex] & ~mask);
                    }
                }
            }
        }
        return image;
    } catch (const std::exception &) {
        return QImage();
    }
}
