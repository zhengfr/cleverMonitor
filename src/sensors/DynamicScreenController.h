#ifndef DYNAMICSCREENCONTROLLER_H
#define DYNAMICSCREENCONTROLLER_H

#include <QHash>
#include <QObject>

#include "../core/HardwareSnapshot.h"
#include "../core/TemplateDocument.h"

class SendQueue;

class DynamicScreenController : public QObject
{
    Q_OBJECT
public:
    explicit DynamicScreenController(SendQueue *queue, QObject *parent = 0);

    void reset();
    void synchronize(const TemplateDocument &document, const HardwareSnapshot &snapshot);
    void update(const TemplateDocument &document, const HardwareSnapshot &snapshot);
    bool isReady() const;
    bool isSynchronizing() const;

private:
    QByteArray dynamicPacket(const Component &component, int index,
                             const TemplateDocument &document,
                             const HardwareSnapshot &snapshot) const;
    QString componentKey(const Component &component, int index) const;
    void sendingFinished(bool success);

    SendQueue *m_queue;
    QHash<QString, QByteArray> m_lastPackets;
    bool m_waitingForSync;
    bool m_ready;
};
#endif
