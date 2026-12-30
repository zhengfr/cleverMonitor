#include "SendQueue.h"

#include "ITransport.h"

SendQueue::SendQueue(QObject *parent)
    : QObject(parent), m_transport(0), m_active(false), m_batchStarted(false), m_total(0)
{
    m_timer.setSingleShot(true);
    m_timer.setInterval(200);
    connect(&m_timer, &QTimer::timeout, this, &SendQueue::timeout);
}

void SendQueue::setTransport(ITransport *transport)
{
    if (m_transport == transport) return;
    cancel();
    if (m_transport)
        disconnect(m_transport, 0, this, 0);
    m_transport = transport;
    if (m_transport)
        connect(m_transport, &ITransport::bytesReceived, this, &SendQueue::receive);
}

ITransport *SendQueue::transport() const
{
    return m_transport;
}

void SendQueue::enqueue(const QByteArray &bytes, bool priority,
                        const QString &coalesceKey, bool waitAck)
{
    if (bytes.isEmpty()) return;
    if (!priority && !waitAck && !coalesceKey.isEmpty()) {
        for (int i = m_jobs.size() - 1; i >= 0; --i) {
            const Job &queued = m_jobs.at(i);
            if (!queued.priority && !queued.waitAck && queued.key == coalesceKey)
                m_jobs.removeAt(i);
        }
    }
    if (m_jobs.size() >= 128 && !priority)
        m_jobs.dequeue();
    Job job;
    job.bytes = bytes;
    job.key = coalesceKey;
    job.retries = 0;
    job.priority = priority;
    job.waitAck = waitAck;
    if (priority)
        m_jobs.prepend(job);
    else
        m_jobs.enqueue(job);
    m_total = qMax(m_total, m_jobs.size() + (m_active ? 1 : 0));
    if (!m_active)
        QTimer::singleShot(0, this, SLOT(startNext()));
}

void SendQueue::enqueueBackground(const QImage &image)
{
    const QList<QByteArray> parts = Protocol::encodeBackground(image);
    for (int i = parts.size() - 1; i >= 0; --i)
        enqueue(parts.at(i), true, QString(), true);
}

void SendQueue::cancel()
{
    m_timer.stop();
    m_jobs.clear();
    m_active = false;
    m_batchStarted = false;
    m_total = 0;
    m_parser.reset();
}

bool SendQueue::isBusy() const
{
    return m_active || !m_jobs.isEmpty();
}

int SendQueue::pendingCount() const
{
    return m_jobs.size() + (m_active ? 1 : 0);
}

void SendQueue::startNext()
{
    if (m_active) return;
    if (m_jobs.isEmpty()) {
        if (m_batchStarted) {
            m_batchStarted = false;
            m_total = 0;
            emit finished(true, QStringLiteral("发送完成"));
        }
        return;
    }
    if (!m_transport || !m_transport->isOpen()) {
        fail(QStringLiteral("设备未连接"));
        return;
    }
    m_current = m_jobs.dequeue();
    m_active = true;
    if (!m_batchStarted) {
        m_batchStarted = true;
        m_total = pendingCount();
        emit started(m_total);
    }
    if (!writeCurrent()) return;
    if (!m_current.waitAck) {
        m_active = false;
        emit progress(pendingCount());
        QTimer::singleShot(0, this, SLOT(startNext()));
        return;
    }
    m_parser.reset();
    m_timer.start();
}

bool SendQueue::writeCurrent()
{
    QString error;
    if (!m_transport->write(m_current.bytes, &error)) {
        fail(error.isEmpty() ? QStringLiteral("设备写入失败") : error);
        return false;
    }
    return true;
}

void SendQueue::receive(const QByteArray &bytes)
{
    emit rawBytesReceived(bytes);
    if (!m_active || !m_current.waitAck) return;
    const QList<ResponseParser::Response> responses = m_parser.feed(bytes);
    for (int i = 0; i < responses.size(); ++i) {
        if (responses.at(i) == ResponseParser::Retry) {
            ++m_current.retries;
            if (!writeCurrent()) return;
            m_timer.start();
            continue;
        }
        if (responses.at(i) == ResponseParser::Ok) {
            m_timer.stop();
            m_active = false;
            emit progress(pendingCount());
            QTimer::singleShot(0, this, SLOT(startNext()));
            break;
        }
    }
}

void SendQueue::timeout()
{
    if (!m_active) return;
    m_active = false;
    emit progress(pendingCount());
    QTimer::singleShot(0, this, SLOT(startNext()));
}

void SendQueue::fail(const QString &message)
{
    cancel();
    emit finished(false, message);
}
