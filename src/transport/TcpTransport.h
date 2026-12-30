#ifndef TCPTRANSPORT_H
#define TCPTRANSPORT_H

#include "ITransport.h"

#include <QTcpServer>
#include <QTcpSocket>

// WiFi 传输：PC 作为 TCP 服务端监听端口，ESP32 作为客户端连入后，
// PC 把与 USB/串口完全相同的二进制协议帧主动推送给设备。
// isOpen() 表示「已有客户端连接且可写入」，未连接时 SendQueue 不会发送。
class TcpTransport : public ITransport
{
    Q_OBJECT
public:
    explicit TcpTransport(quint16 port, QObject *parent = 0);
    ~TcpTransport();

    bool open(QString *error);
    void close();
    bool isOpen() const;
    bool write(const QByteArray &data, QString *error);
    QString description() const;

    quint16 port() const;
    bool isListening() const;           // 服务端是否在监听（即使尚无客户端）
    QString listeningAddress() const;   // 供 UI 显示的本机访问地址，如 192.168.1.10:9123

signals:
    void clientConnected(const QString &peerAddress);
    void clientDisconnected();

private slots:
    void onNewConnection();
    void onReadyRead();
    void onDisconnected();

private:
    static QString firstLocalIpv4();

    QTcpServer m_server;
    QTcpSocket *m_client;   // 当前唯一客户端（新连接会替换旧连接）
    quint16 m_port;
};

#endif
