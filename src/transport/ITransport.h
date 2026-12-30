#ifndef ITRANSPORT_H
#define ITRANSPORT_H

#include <QByteArray>
#include <QObject>

class ITransport : public QObject
{
    Q_OBJECT
public:
    explicit ITransport(QObject *parent = 0) : QObject(parent) {}
    virtual ~ITransport() {}

    virtual bool open(QString *error) = 0;
    virtual void close() = 0;
    virtual bool isOpen() const = 0;
    virtual bool write(const QByteArray &data, QString *error) = 0;
    virtual QString description() const = 0;

signals:
    void bytesReceived(const QByteArray &bytes);
    void closed();
    void transportError(const QString &message);
};
#endif
