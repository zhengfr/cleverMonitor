#ifndef EDITORSCENE_H
#define EDITORSCENE_H

#include <QGraphicsObject>
#include <QGraphicsScene>
#include <QGraphicsView>

#include "../core/ScreenRenderer.h"

class ComponentItem : public QGraphicsObject
{
    Q_OBJECT
public:
    ComponentItem(const Component &component, TemplateDocument *document,
                  const HardwareSnapshot &snapshot, QGraphicsItem *parent = 0);
    QRectF boundingRect() const;
    void paint(QPainter *painter, const QStyleOptionGraphicsItem *option, QWidget *widget = 0);
    Component component() const;
    QString componentId() const;

signals:
    void selected(const QString &id);
    void moved(const QString &id, int x, int y);

protected:
    void mousePressEvent(QGraphicsSceneMouseEvent *event);
    void mouseReleaseEvent(QGraphicsSceneMouseEvent *event);

private:
    Component m_component;
    Component m_original;
    TemplateDocument *m_document;
    HardwareSnapshot m_snapshot;
};

class EditorScene : public QGraphicsScene
{
    Q_OBJECT
public:
    explicit EditorScene(TemplateDocument *document, QObject *parent = 0);
    void rebuild(const QString &selectedId = QString());
    ComponentItem *item(const QString &id) const;

signals:
    void componentSelected(const QString &id);
    void componentMoved(const QString &id, int x, int y);

private:
    TemplateDocument *m_document;
    HardwareSnapshot m_snapshot;
};

class EditorView : public QGraphicsView
{
    Q_OBJECT
public:
    explicit EditorView(QWidget *parent = 0);
    void fitScreen();
protected:
    void resizeEvent(QResizeEvent *event);
    void wheelEvent(QWheelEvent *event);
};
#endif
