#ifndef PROTOCOL_H
#define PROTOCOL_H

#include <QByteArray>
#include <QImage>
#include <QList>
#include <QRect>

namespace Protocol
{
enum MessageType {
    Data = 1,
    Brightness = 2,
    AnimOptions = 3,
    AnimFrame = 4,
    Background = 5,
    BackgroundRegion = 6,
    QueryInfo = 7,
    SetRotation = 8,
    EnterBootloader = 9,
    SetFont = 10
};

QByteArray frame(MessageType type, const QByteArray &payload = QByteArray());
QByteArray encodeData(const QImage &image, int x = 0, int y = 0);
QByteArray encodeAnimOptions(int frameCount, int interval, int width, int height, int x, int y);
QByteArray encodeAnimFrame(const QImage &image, int frameNumber);
QList<QByteArray> encodeBackground(const QImage &image);
QByteArray encodeBrightness(int percent);
QByteArray encodeRotation(int degrees);
QByteArray encodeFont(int fontIndex);
QByteArray encodeQueryInfo();
QByteArray encodeEnterBootloader();
int backgroundRowsPerPart(int width, int height);
}

class ResponseParser
{
public:
    enum Response { None, Ok, Retry, Malformed };
    ResponseParser();
    QList<Response> feed(const QByteArray &bytes);
    void reset();

private:
    QByteArray m_buffer;
};

#endif
