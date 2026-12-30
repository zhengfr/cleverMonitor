#ifndef SERIALTRANSPORT_H
#define SERIALTRANSPORT_H

#include "ITransport.h"
#include <QSerialPort>
#include <QSerialPortInfo>

class SerialTransport : public ITransport
{
    Q_OBJECT
public:
    explicit SerialTransport(const QString &portName, QObject *parent = 0);
    bool open(QString *error);
    void close();
    bool isOpen() const;
    bool write(const QByteArray &data, QString *error);
    QString description() const;
    static QList<QSerialPortInfo> availablePorts();

private slots:
    void readBytes();

private:
    QSerialPort m_port;
};
#endif
