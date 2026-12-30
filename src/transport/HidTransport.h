#ifndef HIDTRANSPORT_H
#define HIDTRANSPORT_H

#include "ITransport.h"
#include <QTimer>

struct hid_device_;

class HidTransport : public ITransport
{
    Q_OBJECT
public:
    explicit HidTransport(unsigned short vid = 0x2e8a, unsigned short pid = 0x000a, QObject *parent = 0);
    ~HidTransport();
    bool open(QString *error);
    void close();
    bool isOpen() const;
    bool write(const QByteArray &data, QString *error);
    QString description() const;
    static QStringList devices();

private slots:
    void poll();

private:
    unsigned short m_vid;
    unsigned short m_pid;
    hid_device_ *m_device;
    QTimer m_pollTimer;
};
#endif
