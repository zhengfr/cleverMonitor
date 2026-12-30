#ifndef SCREENRENDERER_H
#define SCREENRENDERER_H

#include <QImage>
#include <QRect>
#include <QSize>

#include "TemplateDocument.h"

class ScreenRenderer
{
public:
    static QImage render(const TemplateDocument &document,
                         const HardwareSnapshot &snapshot,
                         bool mock = false,
                         int animationFrame = 0);
    static QImage renderWeb(const TemplateDocument &document,
                            const HardwareSnapshot &snapshot);
    static QImage renderRegion(const TemplateDocument &document,
                               const HardwareSnapshot &snapshot,
                               const QRect &region,
                               bool mock = false,
                               int animationFrame = 0);
    static QRect componentBounds(const Component &component,
                                 const TemplateDocument &document,
                                 const HardwareSnapshot &snapshot,
                                 bool mock = false);
    static QFont fontFor(const Component &component, const TemplateDocument &document);
    static QImage loadImage(const TemplateDocument &document, const QString &relative);
    static void renderComponent(QPainter &painter,
                                const Component &component,
                                const TemplateDocument &document,
                                const HardwareSnapshot &snapshot,
                                bool mock = false,
                                int animationFrame = 0);

private:
    static void drawComponent(QPainter &painter,
                              const Component &component,
                              const TemplateDocument &document,
                              const HardwareSnapshot &snapshot,
                              bool mock,
                              int animationFrame);
};

#endif
