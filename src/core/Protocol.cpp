#include "Protocol.h"

namespace {
void append16(QByteArray &bytes, int value)
{
    bytes.append(static_cast<char>((value >> 8) & 0xff));
    bytes.append(static_cast<char>(value & 0xff));
}

void appendRgb565(QByteArray &bytes, const QImage &image, int x, int y)
{
    const QRgb pixel = image.pixel(x, y);
    const unsigned value = ((qRed(pixel) & 0xf8) << 8)
        | ((qGreen(pixel) & 0xfc) << 3) | ((qBlue(pixel) & 0xf8) >> 3);
    bytes.append(static_cast<char>((value >> 8) & 0xff));
    bytes.append(static_cast<char>(value & 0xff));
}

QImage rgbImage(const QImage &source)
{
    return source.format() == QImage::Format_ARGB32 ? source : source.convertToFormat(QImage::Format_ARGB32);
}
}

namespace Protocol {

QByteArray frame(MessageType type, const QByteArray &payload)
{
    QByteArray bytes;
    bytes.reserve(payload.size() + 7);
    bytes.append(static_cast<char>(0xff));
    bytes.append(static_cast<char>(0x0c));
    bytes.append(static_cast<char>(0x22));
    bytes.append(static_cast<char>(type));
    bytes.append(payload);
    bytes.append(static_cast<char>(0x2b));
    bytes.append(static_cast<char>(0x15));
    bytes.append(static_cast<char>(0xff));
    return bytes;
}

QByteArray encodeData(const QImage &source, int x, int y)
{
    if (source.isNull() || source.width() > 65535 || source.height() > 65535)
        return QByteArray();
    const QImage image = rgbImage(source);
    QByteArray payload;
    payload.reserve(image.width() * image.height() * 2 + 8);
    append16(payload, image.width());
    append16(payload, image.height());
    append16(payload, x);
    append16(payload, y);
    for (int row = 0; row < image.height(); ++row)
        for (int col = 0; col < image.width(); ++col)
            appendRgb565(payload, image, col, row);
    return frame(Data, payload);
}

QByteArray encodeAnimOptions(int frameCount, int interval, int width, int height, int x, int y)
{
    QByteArray payload(11, static_cast<char>(0));
    payload[0] = static_cast<char>(frameCount & 0xff);
    payload[1] = static_cast<char>((interval >> 8) & 0xff);
    payload[2] = static_cast<char>(interval & 0xff);
    payload[3] = static_cast<char>((width >> 8) & 0xff);
    payload[4] = static_cast<char>(width & 0xff);
    payload[5] = static_cast<char>((height >> 8) & 0xff);
    payload[6] = static_cast<char>(height & 0xff);
    payload[7] = static_cast<char>((x >> 8) & 0xff);
    payload[8] = static_cast<char>(x & 0xff);
    payload[9] = static_cast<char>((y >> 8) & 0xff);
    payload[10] = static_cast<char>(y & 0xff);
    return frame(AnimOptions, payload);
}

QByteArray encodeAnimFrame(const QImage &source, int frameNumber)
{
    if (source.isNull())
        return QByteArray();
    const QImage image = rgbImage(source);
    QByteArray payload;
    payload.reserve(image.width() * image.height() * 2 + 1);
    payload.append(static_cast<char>(frameNumber & 0xff));
    for (int row = 0; row < image.height(); ++row)
        for (int col = 0; col < image.width(); ++col)
            appendRgb565(payload, image, col, row);
    return frame(AnimFrame, payload);
}

int backgroundRowsPerPart(int width, int height)
{
    if (width == 480 && height == 320)
        return 40;
    int rows = (64 * 1024) / qMax(1, width * 2);
    return qBound(1, rows, 40);
}

QList<QByteArray> encodeBackground(const QImage &source)
{
    QList<QByteArray> result;
    if (source.isNull())
        return result;
    const QImage image = rgbImage(source);
    const bool legacy = image.width() == 480 && image.height() == 320;
    const int rowsPerPart = backgroundRowsPerPart(image.width(), image.height());
    for (int startRow = 0, part = 1; startRow < image.height(); startRow += rowsPerPart, ++part) {
        const int rows = qMin(rowsPerPart, image.height() - startRow);
        QByteArray payload;
        if (legacy) {
            payload.append(static_cast<char>(part));
        } else {
            append16(payload, image.width());
            append16(payload, rows);
            append16(payload, 0);
            append16(payload, startRow);
        }
        payload.reserve(payload.size() + image.width() * rows * 2);
        for (int row = 0; row < rows; ++row)
            for (int col = 0; col < image.width(); ++col)
                appendRgb565(payload, image, col, startRow + row);
        result.append(frame(legacy ? Background : BackgroundRegion, payload));
    }
    return result;
}

QByteArray encodeBrightness(int percent)
{
    return frame(Brightness, QByteArray(1, static_cast<char>(qBound(0, percent, 100))));
}

QByteArray encodeRotation(int degrees)
{
    return frame(SetRotation, QByteArray(1, static_cast<char>(degrees & 0xff)));
}

QByteArray encodeFont(int fontIndex)
{
    return frame(SetFont, QByteArray(1, static_cast<char>(fontIndex & 0xff)));
}

QByteArray encodeQueryInfo()
{
    return frame(QueryInfo);
}

QByteArray encodeEnterBootloader()
{
    return frame(EnterBootloader);
}

}

ResponseParser::ResponseParser()
{
}

void ResponseParser::reset()
{
    m_buffer.clear();
}

QList<ResponseParser::Response> ResponseParser::feed(const QByteArray &bytes)
{
    QList<Response> responses;
    m_buffer.append(bytes);
    while (true) {
        const int ok = m_buffer.indexOf("200");
        const int retry = m_buffer.indexOf("400");
        if (ok < 0 && retry < 0) {
            if (m_buffer.size() > 2)
                m_buffer.remove(0, m_buffer.size() - 2);
            break;
        }
        const int position = ok < 0 ? retry : (retry < 0 ? ok : qMin(ok, retry));
        responses.append(position == ok ? Ok : Retry);
        m_buffer.remove(0, position + 3);
    }
    if (m_buffer.size() > 4096)
        m_buffer.clear();
    return responses;
}
