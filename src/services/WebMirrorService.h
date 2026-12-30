#ifndef WEBMIRRORSERVICE_H
#define WEBMIRRORSERVICE_H

#include <QByteArray>
#include <QElapsedTimer>
#include <QHash>
#include <QHostAddress>
#include <QImage>
#include <QList>
#include <QObject>
#include <QRect>
#include <QSet>
#include <QStringList>
#include <QTcpServer>
#include <QTimer>

class QTcpSocket;

class WebMirrorService : public QObject
{
    Q_OBJECT
public:
    explicit WebMirrorService(QObject *parent = 0);
    ~WebMirrorService();

    bool start(quint16 port, QString *error = 0);
    void stop();
    bool isRunning() const;
    bool hasClients() const;
    quint16 port() const;
    QString accessUrl() const;
    void setImage(const QImage &image);
    void setAnimation(const QRect &rect, int interval, const QStringList &frameFiles);
    bool hasAnimation() const;

signals:
    void imageRequested();

private slots:
    void acceptConnections();
    void flushFrame();

private:
    struct PatchBatch {
        quint32 frameId;
        QByteArray data;
    };

    void readRequest(QTcpSocket *socket);
    void removeClient(QTcpSocket *socket);
    void sendResponse(QTcpSocket *socket, int statusCode,
                      const QByteArray &contentType, const QByteArray &body,
                      const QByteArray &extraHeaders = QByteArray(),
                      bool keepAlive = false);
    void notifyPending();
    void respondPatches(QTcpSocket *socket, quint32 since);
    QByteArray fullFrameBatch();
    static QList<QRect> dirtyRects(const QImage &previous, const QImage &current,
                                   int tileSize);
    static QByteArray encodePng(const QImage &image);
    static QHostAddress preferredAddress();

    QTcpServer m_server;
    QImage m_image;
    QImage m_syncedImage;
    QByteArray m_fullPng;
    quint32 m_fullPngFrameId;
    quint32 m_frameId;
    bool m_dirty;
    QRect m_animRect;
    int m_animInterval;
    QStringList m_animFrames;
    QList<PatchBatch> m_batches;
    QTimer m_flushTimer;
    QElapsedTimer m_flushClock;
    QSet<QTcpSocket *> m_clients;
    QHash<QTcpSocket *, QByteArray> m_requests;
    QHash<QTcpSocket *, quint32> m_pendingSince;
    QHash<QTcpSocket *, bool> m_clientClose;
};

#endif
