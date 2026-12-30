#include "SerialTransport.h"

SerialTransport::SerialTransport(const QString &portName, QObject *parent)
    : ITransport(parent), m_port(this)
{
    m_port.setPortName(portName);
    m_port.setBaudRate(QSerialPort::Baud115200);
    m_port.setDataBits(QSerialPort::Data8);
    m_port.setParity(QSerialPort::NoParity);
    m_port.setStopBits(QSerialPort::OneStop);
    m_port.setFlowControl(QSerialPort::NoFlowControl);
    connect(&m_port, &QSerialPort::readyRead, this, &SerialTransport::readBytes);
#if QT_VERSION >= QT_VERSION_CHECK(5, 8, 0)
    connect(&m_port, &QSerialPort::errorOccurred, this, [this](QSerialPort::SerialPortError error) {
        if (error != QSerialPort::NoError)
            emit transportError(m_port.errorString());
    });
#else
    connect(&m_port, static_cast<void (QSerialPort::*)(QSerialPort::SerialPortError)>(&QSerialPort::error),
            this, [this](QSerialPort::SerialPortError error) {
        if (error != QSerialPort::NoError)
            emit transportError(m_port.errorString());
    });
#endif
}

bool SerialTransport::open(QString *error)
{
    if (m_port.isOpen()) return true;
    if (!m_port.open(QIODevice::ReadWrite)) {
        if (error) *error = m_port.errorString();
        return false;
    }
    return true;
}

void SerialTransport::close()
{
    m_port.close();
    emit closed();
}

bool SerialTransport::isOpen() const
{
    return m_port.isOpen();
}

bool SerialTransport::write(const QByteArray &data, QString *error)
{
    if (!m_port.isOpen()) {
        if (error) *error = QStringLiteral("串口未连接");
        return false;
    }
    const qint64 written = m_port.write(data);
    if (written != data.size() || !m_port.waitForBytesWritten(1000)) {
        if (error) *error = m_port.errorString();
        return false;
    }
    return true;
}

QString SerialTransport::description() const
{
    return QStringLiteral("串口 %1 @115200 8N1").arg(m_port.portName());
}

QList<QSerialPortInfo> SerialTransport::availablePorts()
{
    return QSerialPortInfo::availablePorts();
}

void SerialTransport::readBytes()
{
    emit bytesReceived(m_port.readAll());
}
