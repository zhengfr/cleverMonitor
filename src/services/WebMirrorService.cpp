#include "WebMirrorService.h"

#include <QBuffer>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QNetworkInterface>
#include <QTcpSocket>
#include <QTimer>
#include <QUrl>
#include <QUrlQuery>
#include <QVector>
#include <cstring>

namespace {
const int MaxHeaderSize = 16 * 1024;
const int RequestTimeoutMs = 10000;
const int IdleKeepAliveMs = 60000;
const int LongPollTimeoutMs = 25000;
const int FastFlushIntervalMs = 40;
const int SlowFlushIntervalMs = 120;
const int PatchTileSize = 16;
const int MaxPatchRects = 32;
const int MaxPatchBatches = 30;
const int MaxPatchBytes = 8 * 1024 * 1024;

void append16(QByteArray &out, int value)
{
    out.append(static_cast<char>(value & 0xff));
    out.append(static_cast<char>((value >> 8) & 0xff));
}

void append32(QByteArray &out, quint32 value)
{
    out.append(static_cast<char>(value & 0xff));
    out.append(static_cast<char>((value >> 8) & 0xff));
    out.append(static_cast<char>((value >> 16) & 0xff));
    out.append(static_cast<char>((value >> 24) & 0xff));
}

quint32 read16(const QByteArray &data, int offset)
{
    return quint32(static_cast<uchar>(data.at(offset)))
            | (quint32(static_cast<uchar>(data.at(offset + 1))) << 8);
}

quint32 read32(const QByteArray &data, int offset)
{
    return quint32(static_cast<uchar>(data.at(offset)))
            | (quint32(static_cast<uchar>(data.at(offset + 1))) << 8)
            | (quint32(static_cast<uchar>(data.at(offset + 2))) << 16)
            | (quint32(static_cast<uchar>(data.at(offset + 3))) << 24);
}

QList<QRect> extractRects(const QByteArray &batch)
{
    QList<QRect> rects;
    if (batch.size() < 6) return rects;
    const int count = int(read16(batch, 4));
    int offset = 6;
    for (int i = 0; i < count; ++i) {
        if (offset + 12 > batch.size()) break;
        const int x = int(read16(batch, offset));
        const int y = int(read16(batch, offset + 2));
        const int width = int(read16(batch, offset + 4));
        const int height = int(read16(batch, offset + 6));
        const quint32 length = read32(batch, offset + 8);
        offset += 12;
        if (offset + int(length) > batch.size()) break;
        offset += int(length);
        rects.append(QRect(x, y, width, height));
    }
    return rects;
}

void mergeRects(QList<QRect> *rects, int gapLimit = 2048)
{
    bool merged = true;
    while (merged) {
        merged = false;
        for (int i = 0; i < rects->size() && !merged; ++i) {
            for (int j = i + 1; j < rects->size(); ++j) {
                const QRect a = rects->at(i);
                const QRect b = rects->at(j);
                const QRect united = a.united(b);
                const qint64 unionArea = qint64(united.width()) * united.height();
                const qint64 sumArea = qint64(a.width()) * a.height()
                        + qint64(b.width()) * b.height();
                if (unionArea - sumArea <= gapLimit) {
                    (*rects)[i] = united;
                    rects->removeAt(j);
                    merged = true;
                    break;
                }
            }
        }
    }
}
}

WebMirrorService::WebMirrorService(QObject *parent)
    : QObject(parent), m_fullPngFrameId(0), m_frameId(0), m_dirty(false),
      m_animInterval(0)
{
    m_flushTimer.setSingleShot(true);
    m_flushTimer.setTimerType(Qt::PreciseTimer);
    m_flushTimer.setInterval(FastFlushIntervalMs);
    m_flushClock.start();
    connect(&m_flushTimer, &QTimer::timeout, this, &WebMirrorService::flushFrame);
    connect(&m_server, &QTcpServer::newConnection,
            this, &WebMirrorService::acceptConnections);
}

WebMirrorService::~WebMirrorService()
{
    stop();
}

bool WebMirrorService::start(quint16 port, QString *error)
{
    if (isRunning()) return true;
    if (!m_server.listen(QHostAddress::AnyIPv4, port)) {
        if (error) *error = m_server.errorString();
        return false;
    }
    if (error) error->clear();
    return true;
}

void WebMirrorService::stop()
{
    m_flushTimer.stop();
    m_server.close();
    const QSet<QTcpSocket *> clients = m_clients;
    for (QSet<QTcpSocket *>::const_iterator it = clients.constBegin();
         it != clients.constEnd(); ++it) {
        QTcpSocket *socket = *it;
        socket->disconnect(this);
        socket->abort();
        socket->deleteLater();
    }
    m_clients.clear();
    m_requests.clear();
    m_pendingSince.clear();
    m_clientClose.clear();
    m_batches.clear();
    m_frameId = 0;
    m_fullPng.clear();
    m_fullPngFrameId = 0;
    m_dirty = false;
}

bool WebMirrorService::isRunning() const
{
    return m_server.isListening();
}

bool WebMirrorService::hasClients() const
{
    return !m_clients.isEmpty();
}

quint16 WebMirrorService::port() const
{
    return isRunning() ? m_server.serverPort() : 0;
}

QString WebMirrorService::accessUrl() const
{
    if (!isRunning()) return QString();
    QUrl url;
    url.setScheme(QStringLiteral("http"));
    url.setHost(preferredAddress().toString());
    url.setPort(port());
    url.setPath(QStringLiteral("/"));
    return url.toString();
}

void WebMirrorService::setImage(const QImage &image)
{
    m_image = image;
    if (!m_image.isNull() && m_image.format() != QImage::Format_ARGB32
        && m_image.format() != QImage::Format_RGB32) {
        m_image = m_image.convertToFormat(QImage::Format_ARGB32);
    }
    m_fullPng.clear();
    m_fullPngFrameId = 0;
    m_dirty = true;
    if (!m_flushTimer.isActive()) {
        const int interval = m_flushTimer.interval();
        const qint64 elapsed = m_flushClock.isValid() ? m_flushClock.elapsed() : interval;
        m_flushTimer.start(int(qMax<qint64>(0, interval - elapsed)));
    }
}

void WebMirrorService::setAnimation(const QRect &rect, int interval,
                                    const QStringList &frameFiles)
{
    m_animRect = rect;
    m_animInterval = interval;
    m_animFrames = frameFiles;
    if (m_animFrames.size() < 2 || m_animInterval <= 0 || m_animRect.isEmpty()) {
        m_animRect = QRect();
        m_animInterval = 0;
        m_animFrames.clear();
    }
    m_fullPng.clear();
    m_fullPngFrameId = 0;
}

bool WebMirrorService::hasAnimation() const
{
    return m_animFrames.size() >= 2 && m_animInterval > 0 && !m_animRect.isEmpty();
}

void WebMirrorService::acceptConnections()
{
    while (m_server.hasPendingConnections()) {
        QTcpSocket *socket = m_server.nextPendingConnection();
        if (!socket) continue;
        if (m_clients.isEmpty()) emit imageRequested();
        m_clients.insert(socket);
        m_requests.insert(socket, QByteArray());

        QTimer *timer = new QTimer(socket);
        timer->setSingleShot(true);
        timer->setInterval(RequestTimeoutMs);
        connect(timer, &QTimer::timeout, this, [this, socket]() {
            if (m_pendingSince.contains(socket)) {
                const quint32 since = m_pendingSince.value(socket);
                m_pendingSince.remove(socket);
                respondPatches(socket, since);
                return;
            }
            socket->abort();
        });
        timer->start();

        connect(socket, &QTcpSocket::readyRead, this, [this, socket]() {
            readRequest(socket);
        });
        connect(socket, &QTcpSocket::disconnected, this, [this, socket]() {
            removeClient(socket);
            socket->deleteLater();
        });
        readRequest(socket);
    }
}

void WebMirrorService::readRequest(QTcpSocket *socket)
{
    if (!m_clients.contains(socket)) return;
    QByteArray &request = m_requests[socket];
    request.append(socket->readAll());
    if (request.size() > MaxHeaderSize) {
        sendResponse(socket, 431, QByteArray("text/plain; charset=utf-8"),
                     QByteArray("Request header too large\n"));
        return;
    }

    const int headerEnd = request.indexOf("\r\n\r\n");
    if (headerEnd < 0) return;
    const QByteArray header = request.left(headerEnd);
    request.clear();
    const QList<QByteArray> lines = header.split('\r');
    if (lines.isEmpty()) {
        sendResponse(socket, 400, QByteArray("text/plain; charset=utf-8"),
                     QByteArray("Bad request\n"));
        return;
    }

    QByteArray requestLine = lines.first();
    if (requestLine.endsWith('\n')) requestLine.chop(1);
    const QList<QByteArray> parts = requestLine.split(' ');
    if (parts.size() != 3 || !parts.at(2).startsWith("HTTP/")) {
        sendResponse(socket, 400, QByteArray("text/plain; charset=utf-8"),
                     QByteArray("Bad request\n"));
        return;
    }

    const QByteArray method = parts.at(0);
    const QUrl url = QUrl::fromEncoded(parts.at(1));
    const QString path = url.path();
    if (method != "GET") {
        sendResponse(socket, 405, QByteArray("text/plain; charset=utf-8"),
                     QByteArray("Method not allowed\n"), QByteArray("Allow: GET\r\n"));
        return;
    }

    bool clientClose = false;
    for (int i = 1; i < lines.size(); ++i) {
        const QByteArray lower = lines.at(i).trimmed().toLower();
        if (lower.startsWith("connection:")) {
            clientClose = lower.contains("close");
            break;
        }
    }
    m_clientClose.insert(socket, clientClose);

    if (path == QLatin1String("/")) {
        static const char page[] =
            "<!doctype html>"
            "<html lang=\"zh-CN\"><head><meta charset=\"utf-8\">"
            "<meta name=\"viewport\" content=\"width=device-width,initial-scale=1,viewport-fit=cover\">"
            "<title>Clever Monitor</title>"
            "<style>html,body{margin:0;min-height:100%;background:#111;color:#eee;"
            "font-family:sans-serif}body{display:flex;align-items:center;justify-content:center}"
            "main{width:100%;text-align:center;transition:transform .25s ease}"
            "main.flipped{transform:rotate(180deg)}"
            "#stage{position:relative;width:100%;margin:auto}"
            "#screen{display:block;width:100%;height:auto;margin:auto;position:relative;z-index:1}"
            "#anim{position:absolute;left:0;top:0;width:0;height:0;z-index:0}"
            "#flip-hint{position:fixed;left:50%;bottom:16px;transform:translateX(-50%);"
            "padding:8px 14px;border:1px solid #555;border-radius:16px;background:#222;"
            "color:#eee;font-size:14px}#flip-hint[hidden]{display:none}</style></head>"
            "<body><main id=\"view\"><div id=\"stage\">"
            "<canvas id=\"anim\"></canvas>"
            "<canvas id=\"screen\" width=\"480\" height=\"320\"></canvas>"
            "</div></main>"
            "<button id=\"flip-hint\" type=\"button\" hidden>启用自动翻转</button>"
            "<script>(function(){var canvas=document.getElementById('screen');"
            "var view=document.getElementById('view');var hint=document.getElementById('flip-hint');"
            "var flipped=false;var autoSeen=false;"
            "function setFlipped(value){if(value===flipped)return;flipped=value;"
            "if(value){view.classList.add('flipped');}else{view.classList.remove('flipped');}}"
            "function viewportAngle(){var o=window.screen&&window.screen.orientation;"
            "if(o&&typeof o.angle==='number'){return Math.abs(o.angle%360);}"
            "return typeof window.orientation==='number'?Math.abs(window.orientation%360):0;}"
            "function enableManual(){hint.textContent='旋转 180°';hint.hidden=false;"
            "hint.onclick=function(){setFlipped(!flipped);};}"
            "function armAutoFallback(){window.setTimeout(function(){"
            "if(!autoSeen){enableManual();}},2000);}"
            "function onOrientation(e){if(typeof e.beta!=='number')return;"
            "autoSeen=true;hint.hidden=true;var beta=e.beta;var limit=flipped?-35:-50;"
            "setFlipped(beta<limit&&beta>-135&&viewportAngle()!==180);}"
            "var D=window.DeviceOrientationEvent;"
            "if(D){window.addEventListener('deviceorientation',onOrientation,true);"
            "if(typeof D.requestPermission==='function'){"
            "hint.textContent='启用自动翻转';hint.hidden=false;"
            "hint.onclick=function(){D.requestPermission().then(function(state){"
            "if(state==='granted'){hint.hidden=true;armAutoFallback();}"
            "else{enableManual();}}).catch(function(){enableManual();});};"
            "}else{armAutoFallback();}}else{enableManual();}"
            "if(!window.fetch||!window.createImageBitmap||!window.Promise){"
            "var fallback=document.createElement('img');fallback.alt='Clever Monitor';"
            "fallback.style.cssText='display:block;width:100%;height:auto;max-height:100vh;"
            "object-fit:contain;margin:auto';"
            "document.getElementById('stage').parentNode.replaceChild(fallback,"
            "document.getElementById('stage'));"
            "window.setInterval(function(){fallback.src='/screen.png?t='+new Date().getTime();},1000);"
            "return;}"
            "var stage=document.getElementById('stage');"
            "var animCanvas=document.getElementById('anim');"
            "var actx=animCanvas.getContext('2d');var animationReady=false;"
            "var ctx=canvas.getContext('2d');var frameId=0;var failures=0;"
            "function initAnimation(){if(animationReady)return;"
            "fetch('/anim',{cache:'no-store'}).then(function(response){"
            "if(!response.ok)return null;return response.json();})"
            ".then(function(info){if(!info||!info.frames||info.frames.length<2)return;"
            "animationReady=true;animCanvas.width=info.w;animCanvas.height=info.h;"
            "animCanvas.style.left=(info.x*100/canvas.width)+'%';"
            "animCanvas.style.top=(info.y*100/canvas.height)+'%';"
            "animCanvas.style.width=(info.w*100/canvas.width)+'%';"
            "animCanvas.style.height=(info.h*100/canvas.height)+'%';"
            "var frames=[],i=0;"
            "for(;i<info.frames.length;i++){var img=new Image();img.src=info.frames[i];frames.push(img);}"
            "var index=0;var delay=Math.max(20,info.interval||100);"
            "function tick(){var img=frames[index%frames.length];"
            "if(img.complete&&img.naturalWidth){"
            "actx.clearRect(0,0,animCanvas.width,animCanvas.height);"
            "actx.drawImage(img,0,0,animCanvas.width,animCanvas.height);index++;}"
            "window.setTimeout(tick,delay);}"
            "tick();}).catch(function(){});}"
            "function paintFull(){return fetch('/screen.png?t='+new Date().getTime(),{cache:'no-store'})"
            ".then(function(response){if(!response.ok)throw new Error('http '+response.status);"
            "var id=parseInt(response.headers.get('X-Frame-Id')||'0',10);"
            "return response.blob().then(function(blob){return createImageBitmap(blob);})"
            ".then(function(bitmap){canvas.width=bitmap.width;canvas.height=bitmap.height;"
            "ctx.clearRect(0,0,bitmap.width,bitmap.height);"
            "ctx.drawImage(bitmap,0,0);if(bitmap.close)bitmap.close();"
            "initAnimation();"
            "frameId=isNaN(id)?0:id;failures=0;});});}"
            "function appendRect(chain,bytes,x,y,w,h){return chain.then(function(){"
            "if(x+w>canvas.width||y+h>canvas.height){return paintFull();}"
            "return createImageBitmap(new Blob([bytes],{type:'image/png'})).then(function(bitmap){"
            "ctx.drawImage(bitmap,x,y);if(bitmap.close)bitmap.close();});});}"
            "function applyPatches(buffer){var dv=new DataView(buffer);var off=0;"
            "var chain=Promise.resolve();"
            "while(off+6<=buffer.byteLength){var id=dv.getUint32(off,true);off+=4;"
            "var count=dv.getUint16(off,true);off+=2;"
            "for(var i=0;i<count;i++){"
            "if(off+12>buffer.byteLength)return Promise.reject(new Error('bad patch'));"
            "var x=dv.getUint16(off,true);var y=dv.getUint16(off+2,true);"
            "var w=dv.getUint16(off+4,true);var h=dv.getUint16(off+6,true);"
            "var len=dv.getUint32(off+8,true);off+=12;"
            "if(off+len>buffer.byteLength)return Promise.reject(new Error('bad patch'));"
            "var bytes=new Uint8Array(buffer,off,len);off+=len;"
            "chain=appendRect(chain,bytes,x,y,w,h);}"
            "frameId=id;}"
            "return chain;}"
            "function poll(){fetch('/patch?since='+frameId,{cache:'no-store'})"
            ".then(function(response){if(!response.ok)throw new Error('http '+response.status);"
            "return response.arrayBuffer();})"
            ".then(function(buffer){if(buffer.byteLength===0)return;return applyPatches(buffer);})"
            ".then(function(){failures=0;poll();})"
            ".catch(function(){failures++;"
            "if(failures>=3){paintFull().then(poll,function(){window.setTimeout(poll,2000);});}"
            "else{window.setTimeout(poll,500);}});}"
            "paintFull().then(poll,function(){window.setTimeout(poll,1000);});"
            "}());</script></body></html>";
        sendResponse(socket, 200, QByteArray("text/html; charset=utf-8"),
                     QByteArray(page, static_cast<int>(sizeof(page) - 1)));
        return;
    }
    if (path == QLatin1String("/screen.png")) {
        flushFrame();
        if (m_fullPng.isEmpty() || m_fullPngFrameId != m_frameId) {
            QImage image = m_image;
            if (image.isNull()) {
                image = QImage(1, 1, QImage::Format_ARGB32);
                image.fill(Qt::transparent);
            }
            m_fullPng = encodePng(image);
            if (m_fullPng.isEmpty()) {
                sendResponse(socket, 500, QByteArray("text/plain; charset=utf-8"),
                             QByteArray("Image encoding failed\n"));
                return;
            }
            m_fullPngFrameId = m_frameId;
        }
        QByteArray headers = "X-Frame-Id: ";
        headers += QByteArray::number(m_frameId);
        headers += "\r\n";
        sendResponse(socket, 200, QByteArray("image/png"), m_fullPng, headers);
        return;
    }
    if (path == QLatin1String("/patch")) {
        quint32 since = 0;
        const QUrlQuery query(url);
        if (query.hasQueryItem(QStringLiteral("since"))) {
            bool ok = false;
            since = query.queryItemValue(QStringLiteral("since")).toUInt(&ok);
            if (!ok) {
                sendResponse(socket, 400, QByteArray("text/plain; charset=utf-8"),
                             QByteArray("Bad request\n"));
                return;
            }
        }
        if (since != m_frameId) {
            respondPatches(socket, since);
            return;
        }
        if (m_pendingSince.contains(socket)) return;
        m_pendingSince.insert(socket, since);
        if (QTimer *timer = socket->findChild<QTimer *>()) {
            timer->setInterval(LongPollTimeoutMs);
            timer->start();
        }
        return;
    }
    if (path == QLatin1String("/anim")) {
        if (!hasAnimation()) {
            sendResponse(socket, 404, QByteArray("text/plain; charset=utf-8"),
                         QByteArray("Not found\n"));
            return;
        }
        QString json = QStringLiteral("{\"x\":%1,\"y\":%2,\"w\":%3,\"h\":%4,\"interval\":%5,\"frames\":[")
                .arg(m_animRect.x()).arg(m_animRect.y())
                .arg(m_animRect.width()).arg(m_animRect.height())
                .arg(m_animInterval);
        for (int i = 0; i < m_animFrames.size(); ++i) {
            if (i > 0) json += QLatin1Char(',');
            json += QStringLiteral("\"/anim/%1\"").arg(i);
        }
        json += QLatin1String("]}");
        sendResponse(socket, 200, QByteArray("application/json; charset=utf-8"),
                     json.toUtf8());
        return;
    }
    if (path.startsWith(QLatin1String("/anim/"))) {
        bool ok = false;
        const int index = path.mid(6).toInt(&ok);
        if (!ok || index < 0 || index >= m_animFrames.size()) {
            sendResponse(socket, 404, QByteArray("text/plain; charset=utf-8"),
                         QByteArray("Not found\n"));
            return;
        }
        const QString filePath = m_animFrames.at(index);
        QFile file(filePath);
        if (!file.open(QIODevice::ReadOnly)) {
            sendResponse(socket, 404, QByteArray("text/plain; charset=utf-8"),
                         QByteArray("Not found\n"));
            return;
        }
        const QByteArray data = file.readAll();
        const QString suffix = QFileInfo(filePath).suffix().toLower();
        QByteArray type("application/octet-stream");
        if (suffix == QLatin1String("jpg") || suffix == QLatin1String("jpeg"))
            type = "image/jpeg";
        else if (suffix == QLatin1String("png"))
            type = "image/png";
        else if (suffix == QLatin1String("bmp"))
            type = "image/bmp";
        else if (suffix == QLatin1String("gif"))
            type = "image/gif";
        sendResponse(socket, 200, type, data);
        return;
    }
    sendResponse(socket, 404, QByteArray("text/plain; charset=utf-8"),
                 QByteArray("Not found\n"));
}

void WebMirrorService::flushFrame()
{
    m_flushTimer.stop();
    if (!m_dirty || m_image.isNull()) return;
    m_dirty = false;

    QList<QRect> rects;
    bool fast = true;
    if (m_syncedImage.isNull() || m_syncedImage.size() != m_image.size()
        || m_syncedImage.format() != m_image.format()) {
        rects.append(QRect(QPoint(0, 0), m_image.size()));
        fast = false;
    } else {
        rects = dirtyRects(m_syncedImage, m_image, PatchTileSize);
        if (rects.isEmpty()) return;
        mergeRects(&rects);
        qint64 dirtyArea = 0;
        for (int i = 0; i < rects.size(); ++i)
            dirtyArea += qint64(rects.at(i).width()) * rects.at(i).height();
        const qint64 totalArea = qint64(m_image.width()) * m_image.height();
        if (rects.size() > MaxPatchRects || dirtyArea * 10 > totalArea * 6) {
            rects.clear();
            rects.append(QRect(QPoint(0, 0), m_image.size()));
            fast = false;
        } else if (dirtyArea * 4 > totalArea) {
            fast = false;
        }
    }

    QList<QByteArray> encoded;
    for (int i = 0; i < rects.size(); ++i) {
        const QByteArray png = encodePng(m_image.copy(rects.at(i)));
        if (png.isEmpty()) {
            m_dirty = true;
            return;
        }
        encoded.append(png);
    }

    ++m_frameId;
    QByteArray payload;
    append32(payload, m_frameId);
    append16(payload, rects.size());
    for (int i = 0; i < rects.size(); ++i) {
        const QRect rect = rects.at(i);
        append16(payload, rect.x());
        append16(payload, rect.y());
        append16(payload, rect.width());
        append16(payload, rect.height());
        append32(payload, quint32(encoded.at(i).size()));
        payload.append(encoded.at(i));
    }

    PatchBatch batch;
    batch.frameId = m_frameId;
    batch.data = payload;
    m_batches.append(batch);
    qint64 total = 0;
    for (int i = 0; i < m_batches.size(); ++i) total += m_batches.at(i).data.size();
    while (m_batches.size() > 1
           && (m_batches.size() > MaxPatchBatches || total > MaxPatchBytes)) {
        total -= m_batches.first().data.size();
        m_batches.removeFirst();
    }

    m_syncedImage = m_image;
    if (rects.size() == 1 && rects.first() == QRect(QPoint(0, 0), m_image.size())) {
        m_fullPng = encoded.first();
        m_fullPngFrameId = m_frameId;
    }
    m_flushTimer.setInterval(fast ? FastFlushIntervalMs : SlowFlushIntervalMs);
    m_flushClock.restart();
    notifyPending();
}

void WebMirrorService::notifyPending()
{
    if (m_pendingSince.isEmpty()) return;
    const QList<QTcpSocket *> sockets = m_pendingSince.keys();
    for (int i = 0; i < sockets.size(); ++i) {
        QTcpSocket *socket = sockets.at(i);
        if (!m_pendingSince.contains(socket)) continue;
        const quint32 since = m_pendingSince.value(socket);
        m_pendingSince.remove(socket);
        respondPatches(socket, since);
    }
}

void WebMirrorService::respondPatches(QTcpSocket *socket, quint32 since)
{
    if (!m_clients.contains(socket)) return;

    QByteArray body;
    if (since == m_frameId) {
        // 没有新帧：长轮询超时后返回空包，让客户端立即重新发起请求。
    } else if (since > m_frameId) {
        body = fullFrameBatch();
    } else if (since + 1 == m_frameId && !m_batches.isEmpty()
               && m_batches.last().frameId == m_frameId) {
        body = m_batches.last().data;
    } else {
        // 客户端落后多帧：把期间所有变化区域合并，用当前画面一次性补齐，
        // 避免逐帧追赶造成的延迟累积。
        QList<QRect> rects;
        bool missing = false;
        quint32 expected = since + 1;
        for (int i = 0; i < m_batches.size(); ++i) {
            const PatchBatch &batch = m_batches.at(i);
            if (batch.frameId <= since) continue;
            if (batch.frameId != expected) {
                missing = true;
                break;
            }
            expected = batch.frameId + 1;
            rects.append(extractRects(batch.data));
        }
        if (missing || expected - 1 != m_frameId || m_image.isNull()) {
            body = fullFrameBatch();
        } else {
            mergeRects(&rects);
            qint64 area = 0;
            for (int i = 0; i < rects.size(); ++i)
                area += qint64(rects.at(i).width()) * rects.at(i).height();
            const qint64 totalArea = qint64(m_image.width()) * m_image.height();
            if (rects.isEmpty() || rects.size() > MaxPatchRects
                || area * 10 > totalArea * 6) {
                body = fullFrameBatch();
            } else {
                QByteArray payload;
                append32(payload, m_frameId);
                append16(payload, rects.size());
                bool ok = true;
                for (int i = 0; i < rects.size(); ++i) {
                    const QRect rect = rects.at(i);
                    const QByteArray png = encodePng(m_image.copy(rect));
                    if (png.isEmpty()) {
                        ok = false;
                        break;
                    }
                    append16(payload, rect.x());
                    append16(payload, rect.y());
                    append16(payload, rect.width());
                    append16(payload, rect.height());
                    append32(payload, quint32(png.size()));
                    payload.append(png);
                }
                body = ok ? payload : fullFrameBatch();
            }
        }
    }
    sendResponse(socket, 200, QByteArray("application/octet-stream"), body,
                 QByteArray(), true);
}

QByteArray WebMirrorService::fullFrameBatch()
{
    QImage image = m_image;
    if (image.isNull()) {
        image = QImage(1, 1, QImage::Format_ARGB32);
        image.fill(Qt::transparent);
    }
    const QByteArray png = encodePng(image);
    if (png.isEmpty()) return QByteArray();

    QByteArray batch;
    append32(batch, m_frameId);
    append16(batch, 1);
    append16(batch, 0);
    append16(batch, 0);
    append16(batch, image.width());
    append16(batch, image.height());
    append32(batch, quint32(png.size()));
    batch.append(png);
    return batch;
}

QList<QRect> WebMirrorService::dirtyRects(const QImage &previous, const QImage &current,
                                          int tileSize)
{
    QList<QRect> rects;
    const int width = current.width();
    const int height = current.height();
    const int cols = (width + tileSize - 1) / tileSize;
    const int rows = (height + tileSize - 1) / tileSize;
    QVector<uchar> dirty(cols * rows, 0);

    for (int ty = 0; ty < rows; ++ty) {
        const int y0 = ty * tileSize;
        const int y1 = qMin(y0 + tileSize, height);
        for (int tx = 0; tx < cols; ++tx) {
            const int x0 = tx * tileSize;
            const int x1 = qMin(x0 + tileSize, width);
            const int bytes = (x1 - x0) * 4;
            bool changed = false;
            for (int y = y0; y < y1; ++y) {
                if (std::memcmp(previous.constScanLine(y) + x0 * 4,
                                current.constScanLine(y) + x0 * 4,
                                static_cast<size_t>(bytes)) != 0) {
                    changed = true;
                    break;
                }
            }
            if (changed) dirty[ty * cols + tx] = 1;
        }
    }

    for (int ty = 0; ty < rows; ++ty) {
        for (int tx = 0; tx < cols; ) {
            if (!dirty.at(ty * cols + tx)) {
                ++tx;
                continue;
            }
            int tx2 = tx;
            while (tx2 + 1 < cols && dirty.at(ty * cols + tx2 + 1)) ++tx2;
            int ty2 = ty;
            while (ty2 + 1 < rows) {
                bool full = true;
                for (int c = tx; c <= tx2; ++c) {
                    if (!dirty.at((ty2 + 1) * cols + c)) {
                        full = false;
                        break;
                    }
                }
                if (!full) break;
                ++ty2;
            }
            for (int r = ty; r <= ty2; ++r) {
                for (int c = tx; c <= tx2; ++c)
                    dirty[r * cols + c] = 0;
            }
            const int x0 = tx * tileSize;
            const int y0 = ty * tileSize;
            const int x1 = qMin((tx2 + 1) * tileSize, width);
            const int y1 = qMin((ty2 + 1) * tileSize, height);
            rects.append(QRect(x0, y0, x1 - x0, y1 - y0));
            tx = tx2 + 1;
        }
    }
    return rects;
}

QByteArray WebMirrorService::encodePng(const QImage &image)
{
    QByteArray data;
    QBuffer buffer(&data);
    buffer.open(QIODevice::WriteOnly);
    if (!image.save(&buffer, "PNG")) return QByteArray();
    return data;
}

void WebMirrorService::removeClient(QTcpSocket *socket)
{
    m_clients.remove(socket);
    m_requests.remove(socket);
    m_pendingSince.remove(socket);
    m_clientClose.remove(socket);
}

void WebMirrorService::sendResponse(QTcpSocket *socket, int statusCode,
                                    const QByteArray &contentType,
                                    const QByteArray &body,
                                    const QByteArray &extraHeaders,
                                    bool keepAlive)
{
    if (!m_clients.contains(socket)) return;
    m_pendingSince.remove(socket);
    QTimer *timer = socket->findChild<QTimer *>();
    if (timer) timer->stop();

    const bool keep = keepAlive && !m_clientClose.value(socket, false);

    QByteArray reason;
    switch (statusCode) {
    case 200: reason = "OK"; break;
    case 400: reason = "Bad Request"; break;
    case 404: reason = "Not Found"; break;
    case 405: reason = "Method Not Allowed"; break;
    case 431: reason = "Request Header Fields Too Large"; break;
    default: reason = "Internal Server Error"; break;
    }
    QByteArray response = "HTTP/1.1 " + QByteArray::number(statusCode) + " " + reason + "\r\n";
    response += "Content-Type: " + contentType + "\r\n";
    response += "Content-Length: " + QByteArray::number(body.size()) + "\r\n";
    response += "Cache-Control: no-store, no-cache, must-revalidate, max-age=0\r\n";
    response += "Pragma: no-cache\r\nExpires: 0\r\n";
    response += "X-Content-Type-Options: nosniff\r\n";
    response += extraHeaders;
    response += keep ? "Connection: keep-alive\r\n" : "Connection: close\r\n";
    response += "\r\n";
    response += body;
    socket->write(response);

    if (keep) {
        m_requests[socket].clear();
        if (timer) {
            timer->setInterval(IdleKeepAliveMs);
            timer->start();
        }
    } else {
        m_requests.remove(socket);
        disconnect(socket, &QTcpSocket::readyRead, this, 0);
        socket->disconnectFromHost();
    }
}

QHostAddress WebMirrorService::preferredAddress()
{
    const QList<QHostAddress> addresses = QNetworkInterface::allAddresses();
    for (QList<QHostAddress>::const_iterator it = addresses.constBegin();
         it != addresses.constEnd(); ++it) {
        if (it->protocol() == QAbstractSocket::IPv4Protocol && !it->isLoopback())
            return *it;
    }
    return QHostAddress(QHostAddress::LocalHost);
}
