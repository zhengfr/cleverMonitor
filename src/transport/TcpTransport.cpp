#include "TcpTransport.h"

#include <QHostAddress>
#include <QNetworkInterface>

TcpTransport::TcpTransport(quint16 port, QObject *parent)
    : ITransport(parent), m_client(0), m_port(port)
{
    connect(&m_server, &QTcpServer::newConnection, this, &TcpTransport::onNewConnection);
}

TcpTransport::~TcpTransport()
{
    close();
}

bool TcpTransport::open(QString *error)
{
    if (m_server.isListening())
        return true;
    if (!m_server.listen(QHostAddress::Any, m_port)) {
        if (error)
            *error = QStringLiteral("WiFi 监听失败（端口 %1 被占用？）：%2")
                         .arg(m_port).arg(m_server.errorString());
        return false;
    }
    return true;
}

void TcpTransport::close()
{
    if (m_client) {
        m_client->disconnectFromHost();
        m_client->deleteLater();
        m_client = 0;
    }
    if (m_server.isListening())
        m_server.close();
}

bool TcpTransport::isOpen() const
{
    return m_client != 0 && m_client->state() == QTcpSocket::ConnectedState;
}

bool TcpTransport::write(const QByteArray &data, QString *error)
{
    if (!isOpen()) {
        if (error)
            *error = QStringLiteral("WiFi 设备未连接");
        return false;
    }
    const qint64 n = m_client->write(data);
    if (n < 0) {
        if (error)
            *error = m_client->errorString();
        return false;
    }
    m_client->flush();
    return true;
}

QString TcpTransport::description() const
{
    QString text = QStringLiteral("WiFi TCP 监听 %1").arg(listeningAddress());
    if (isOpen())
        text += QStringLiteral("（已连接 %1）").arg(m_client->peerAddress().toString());
    else if (m_server.isListening())
        text += QStringLiteral("（等待设备连接）");
    return text;
}

quint16 TcpTransport::port() const
{
    return m_port;
}

bool TcpTransport::isListening() const
{
    return m_server.isListening();
}

QString TcpTransport::listeningAddress() const
{
    return QStringLiteral("%1:%2").arg(firstLocalIpv4()).arg(m_port);
}

void TcpTransport::onNewConnection()
{
    while (m_server.hasPendingConnections()) {
        QTcpSocket *socket = m_server.nextPendingConnection();
        if (!socket) continue;
        // 单客户端：新连接替换旧连接，保证设备重连后始终可用。
        if (m_client) {
            m_client->disconnectFromHost();
            m_client->deleteLater();
        }
        m_client = socket;
        connect(m_client, &QTcpSocket::readyRead, this, &TcpTransport::onReadyRead);
        connect(m_client, &QTcpSocket::disconnected, this, &TcpTransport::onDisconnected);
        emit clientConnected(m_client->peerAddress().toString());
    }
}

void TcpTransport::onReadyRead()
{
    QTcpSocket *socket = qobject_cast<QTcpSocket *>(sender());
    if (!socket || socket != m_client) return;
    emit bytesReceived(socket->readAll());
}

void TcpTransport::onDisconnected()
{
    QTcpSocket *socket = qobject_cast<QTcpSocket *>(sender());
    if (!socket || socket != m_client) return;
    m_client->deleteLater();
    m_client = 0;
    emit clientDisconnected();
    emit closed();
}

QString TcpTransport::firstLocalIpv4()
{
    const QList<QNetworkInterface> interfaces = QNetworkInterface::allInterfaces();
    for (int i = 0; i < interfaces.size(); ++i) {
        const QNetworkInterface &iface = interfaces.at(i);
        const QNetworkInterface::InterfaceFlags flags = iface.flags();
        if (!(flags & QNetworkInterface::IsUp) || !(flags & QNetworkInterface::IsRunning))
            continue;
        if (flags & QNetworkInterface::IsLoopBack)
            continue;
        const QList<QNetworkAddressEntry> entries = iface.addressEntries();
        for (int j = 0; j < entries.size(); ++j) {
            const QHostAddress ip = entries.at(j).ip();
            if (ip.protocol() == QAbstractSocket::IPv4Protocol && !ip.isLoopback())
                return ip.toString();
        }
    }
    return QStringLiteral("127.0.0.1");
}
