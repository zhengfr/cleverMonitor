#include "EditorScene.h"

#include <QGraphicsSceneMouseEvent>
#include <QPainter>
#include <QScrollBar>
#include <QWheelEvent>

ComponentItem::ComponentItem(const Component &component, TemplateDocument *document,
                             const HardwareSnapshot &snapshot, QGraphicsItem *parent)
    : QGraphicsObject(parent), m_component(component), m_original(component),
      m_document(document), m_snapshot(snapshot)
{
    setFlags(QGraphicsItem::ItemIsMovable | QGraphicsItem::ItemIsSelectable |
             QGraphicsItem::ItemSendsGeometryChanges);
    setZValue(component.z);
    setCursor(Qt::OpenHandCursor);
}

QRectF ComponentItem::boundingRect() const
{
    return QRectF(ScreenRenderer::componentBounds(m_component, *m_document, m_snapshot, true))
        .adjusted(-4, -4, 4, 4);
}

void ComponentItem::paint(QPainter *painter, const QStyleOptionGraphicsItem *, QWidget *)
{
    painter->setRenderHint(QPainter::Antialiasing, true);
    ScreenRenderer::renderComponent(*painter, m_component, *m_document, m_snapshot, true);
    if (isSelected()) {
        QPen pen(QColor(40, 190, 255));
        pen.setStyle(Qt::DashLine);
        pen.setCosmetic(true);
        painter->setPen(pen);
        painter->setBrush(Qt::NoBrush);
        painter->drawRect(QRectF(ScreenRenderer::componentBounds(m_component, *m_document, m_snapshot, true)));
    }
}

Component ComponentItem::component() const
{
    return m_component;
}

QString ComponentItem::componentId() const
{
    return m_component.id;
}

void ComponentItem::mousePressEvent(QGraphicsSceneMouseEvent *event)
{
    setCursor(Qt::ClosedHandCursor);
    emit selected(m_component.id);
    QGraphicsObject::mousePressEvent(event);
}

void ComponentItem::mouseReleaseEvent(QGraphicsSceneMouseEvent *event)
{
    QGraphicsObject::mouseReleaseEvent(event);
    setCursor(Qt::OpenHandCursor);
    const QPointF offset = pos();
    prepareGeometryChange();
    m_component.x = m_original.x + qRound(offset.x());
    m_component.y = m_original.y + qRound(offset.y());
    m_original = m_component;
    setPos(0, 0);
    update();
    emit moved(m_component.id, m_component.x, m_component.y);
}

EditorScene::EditorScene(TemplateDocument *document, QObject *parent)
    : QGraphicsScene(parent), m_document(document), m_snapshot(HardwareSnapshot::mock())
{
}

void EditorScene::rebuild(const QString &selectedId)
{
    clear();
    setSceneRect(0, 0, m_document->width, m_document->height);
    QImage background = m_document->background();
    if (background.isNull()) {
        background = QImage(m_document->width, m_document->height, QImage::Format_ARGB32);
        background.fill(Qt::black);
    }
    QGraphicsPixmapItem *backgroundItem = addPixmap(QPixmap::fromImage(background));
    backgroundItem->setZValue(-1000);
    for (int i = 0; i < m_document->components.size(); ++i) {
        ComponentItem *item = new ComponentItem(m_document->components.at(i), m_document, m_snapshot);
        addItem(item);
        item->setSelected(item->componentId() == selectedId);
        connect(item, &ComponentItem::selected, this, &EditorScene::componentSelected);
        connect(item, &ComponentItem::moved, this, &EditorScene::componentMoved);
    }
}

ComponentItem *EditorScene::item(const QString &id) const
{
    const QList<QGraphicsItem *> items = this->items();
    for (int i = 0; i < items.size(); ++i) {
        ComponentItem *component = dynamic_cast<ComponentItem *>(items.at(i));
        if (component && component->componentId() == id)
            return component;
    }
    return 0;
}

EditorView::EditorView(QWidget *parent)
    : QGraphicsView(parent)
{
    setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
    setDragMode(QGraphicsView::NoDrag);
    setTransformationAnchor(QGraphicsView::AnchorUnderMouse);
    setBackgroundBrush(QColor(25, 29, 36));
}

void EditorView::fitScreen()
{
    if (scene())
        fitInView(scene()->sceneRect(), Qt::KeepAspectRatio);
}

void EditorView::resizeEvent(QResizeEvent *event)
{
    QGraphicsView::resizeEvent(event);
    fitScreen();
}

void EditorView::wheelEvent(QWheelEvent *event)
{
    const double factor = event->delta() > 0 ? 1.15 : 1.0 / 1.15;
    scale(factor, factor);
    event->accept();
}
