#include "DynamicScreenController.h"

#include "../core/Protocol.h"
#include "../core/ScreenRenderer.h"
#include "../transport/SendQueue.h"

DynamicScreenController::DynamicScreenController(SendQueue *queue, QObject *parent)
    : QObject(parent), m_queue(queue), m_waitingForSync(false), m_ready(false)
{
    connect(m_queue, &SendQueue::finished, this, [this](bool success, const QString &) { sendingFinished(success); });
}

void DynamicScreenController::reset()
{
    m_queue->cancel();
    m_lastPackets.clear();
    m_waitingForSync = false;
    m_ready = false;
}

bool DynamicScreenController::isReady() const
{
    return m_ready;
}

bool DynamicScreenController::isSynchronizing() const
{
    return m_waitingForSync;
}

QString DynamicScreenController::componentKey(const Component &component, int index) const
{
    return component.id.isEmpty() ? QStringLiteral("index-%1").arg(index) : component.id;
}

QByteArray DynamicScreenController::dynamicPacket(const Component &component, int index,
                                                  const TemplateDocument &document,
                                                  const HardwareSnapshot &snapshot) const
{
    QRect region = ScreenRenderer::componentBounds(component, document, snapshot, false);
    if (component.type == Component::Data) {
        region = region.united(ScreenRenderer::componentBounds(component, document, snapshot, true));
        const HardwareSnapshot preview = HardwareSnapshot::mock();
        region = region.united(ScreenRenderer::componentBounds(component, document, preview, true));
    }
    region = region.intersected(QRect(0, 0, document.width, document.height));
    if (region.isEmpty()) return QByteArray();
    const QImage image = ScreenRenderer::renderRegion(document, snapshot, region, false, 0);
    Q_UNUSED(index)
    return Protocol::encodeData(image, region.x(), region.y());
}

void DynamicScreenController::synchronize(const TemplateDocument &document, const HardwareSnapshot &snapshot)
{
    m_queue->cancel();
    m_lastPackets.clear();
    m_ready = false;
    m_waitingForSync = true;

    QList<QByteArray> packets;
    const Component *animation = 0;
    for (int i = 0; i < document.components.size(); ++i) {
        if (document.components.at(i).type == Component::Anim) {
            animation = &document.components.at(i);
            break;
        }
    }
    QRect animationRegion;
    int frameCount = 0;
    if (animation && !animation->frames.isEmpty()) {
        animationRegion = animation->bounds().intersected(QRect(0, 0, document.width, document.height));
        if (!animationRegion.isEmpty()) frameCount = qMin(255, animation->frames.size());
    }
    if (animation && frameCount > 0) {
        packets.append(Protocol::encodeAnimOptions(frameCount, qBound(0, animation->interval, 65535),
                                                   animationRegion.width(), animationRegion.height(),
                                                   animationRegion.x(), animationRegion.y()));
        for (int i = 0; i < frameCount; ++i) {
            const QImage frame = ScreenRenderer::renderRegion(document, snapshot, animationRegion, false, i);
            packets.append(Protocol::encodeAnimFrame(frame, i + 1));
        }
    } else {
        packets.append(Protocol::encodeAnimOptions(0, 0, 0, 0, 0, 0));
    }

    const QImage full = ScreenRenderer::render(document, snapshot, false, 0);
    packets.append(Protocol::encodeBackground(full));
    for (int i = packets.size() - 1; i >= 0; --i)
        m_queue->enqueue(packets.at(i), true, QString(), true);

    for (int i = 0; i < document.components.size(); ++i) {
        const Component &component = document.components.at(i);
        if (component.type != Component::Data && component.type != Component::Bar) continue;
        m_lastPackets.insert(componentKey(component, i), dynamicPacket(component, i, document, snapshot));
    }
}

void DynamicScreenController::update(const TemplateDocument &document, const HardwareSnapshot &snapshot)
{
    if (!m_ready || m_waitingForSync) return;
    for (int i = 0; i < document.components.size(); ++i) {
        const Component &component = document.components.at(i);
        if (component.type != Component::Data && component.type != Component::Bar) continue;
        const QString key = componentKey(component, i);
        const QByteArray packet = dynamicPacket(component, i, document, snapshot);
        if (packet.isEmpty() || m_lastPackets.value(key) == packet) continue;
        m_lastPackets.insert(key, packet);
        m_queue->enqueue(packet, false, QStringLiteral("component:%1").arg(key), false);
    }
}

void DynamicScreenController::sendingFinished(bool success)
{
    if (!m_waitingForSync) return;
    m_waitingForSync = false;
    m_ready = success;
    if (!success) m_lastPackets.clear();
}
