#include "ScreenRenderer.h"

#include <QFileInfo>
#include <QFontDatabase>
#include <QFontMetrics>
#include <QPainter>
#include <QPainterPath>

namespace {
int alignedX(const Component &component, const QFontMetrics &metrics, const QString &text)
{
    if (component.alignment == QStringLiteral("center"))
        return component.x - metrics.width(text) / 2;
    if (component.alignment == QStringLiteral("right"))
        return component.x - metrics.width(text);
    return component.x;
}

QRect barRect(const Component &c)
{
    if (c.direction == QStringLiteral("vertical"))
        return QRect(c.x, c.y, c.height, c.width);
    return QRect(c.x, c.y, c.width, c.height);
}
}

QFont ScreenRenderer::fontFor(const Component &component, const TemplateDocument &document)
{
    QString family = component.fontName;
    static QHash<QString, QString> fontFamilies;
    const QString cacheKey = document.directory() + QLatin1Char('/') + component.fontName;
    if (fontFamilies.contains(cacheKey)) {
        family = fontFamilies.value(cacheKey);
    } else {
        QStringList directories;
        directories << document.resolvedPath(QStringLiteral("fonts"))
                    << QDir(document.directory()).absoluteFilePath(QStringLiteral("../../font"));
        const QStringList extensions = QStringList() << QStringLiteral("*.ttf") << QStringLiteral("*.otf")
                                                    << QStringLiteral("*.ttc") << QStringLiteral("*.otc");
        bool loaded = false;
        for (int d = 0; d < directories.size() && !loaded; ++d) {
            if (directories.at(d).isEmpty()) continue;
            const QFileInfoList files = QDir(directories.at(d)).entryInfoList(extensions, QDir::Files);
            for (int i = 0; i < files.size(); ++i) {
                if (files.at(i).completeBaseName().compare(component.fontName, Qt::CaseInsensitive) != 0)
                    continue;
                const int id = QFontDatabase::addApplicationFont(files.at(i).absoluteFilePath());
                if (id >= 0) {
                    const QStringList families = QFontDatabase::applicationFontFamilies(id);
                    if (!families.isEmpty()) {
                        family = families.first();
                        fontFamilies.insert(cacheKey, family);
                        loaded = true;
                        break;
                    }
                }
            }
        }
    }
    QFont font(family);
    font.setPixelSize(qMax(1, component.fontSize));
    return font;
}

QImage ScreenRenderer::loadImage(const TemplateDocument &document, const QString &relative)
{
    const QString path = document.resolvedPath(relative);
    if (path.isEmpty()) return QImage();
    static QHash<QString, QImage> loadedImages;
    const QHash<QString, QImage>::const_iterator it = loadedImages.constFind(path);
    if (it != loadedImages.constEnd()) return it.value();
    if (loadedImages.size() > 128) loadedImages.clear();
    const QImage image(path);
    if (!image.isNull()) loadedImages.insert(path, image);
    return image;
}

QRect ScreenRenderer::componentBounds(const Component &component,
                                      const TemplateDocument &document,
                                      const HardwareSnapshot &snapshot,
                                      bool mock)
{
    if (component.type == Component::Text || component.type == Component::Data) {
        const QString text = mock ? component.maxText(snapshot) : component.displayText(snapshot);
        const QFontMetrics metrics(fontFor(component, document));
        const int left = alignedX(component, metrics, text);
        const QRect textBounds = metrics.boundingRect(text);
        return QRect(left, component.y - metrics.ascent(),
                     qMax(1, metrics.width(text) + component.lineWidth * 2 + 2),
                     qMax(1, textBounds.height() + 2)).adjusted(-2, -2, 2, 2);
    }
    QRect bounds = component.bounds();
    if (component.type == Component::Shape && component.shapeType != QStringLiteral("line"))
        bounds.adjust(-component.lineWidth - 2, -component.lineWidth - 2,
                      component.lineWidth + 2, component.lineWidth + 2);
    return bounds;
}

QImage ScreenRenderer::render(const TemplateDocument &document,
                              const HardwareSnapshot &snapshot,
                              bool mock,
                              int animationFrame)
{
    QImage output(document.width, document.height, QImage::Format_ARGB32);
    output.fill(Qt::black);
    QPainter painter(&output);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setRenderHint(QPainter::SmoothPixmapTransform, true);
    const QImage background = document.background();
    if (!background.isNull())
        painter.drawImage(QRect(0, 0, document.width, document.height), background);
    for (int i = 0; i < document.components.size(); ++i)
        drawComponent(painter, document.components.at(i), document, snapshot, mock, animationFrame);
    painter.end();
    return output;
}

QImage ScreenRenderer::renderWeb(const TemplateDocument &document,
                                 const HardwareSnapshot &snapshot)
{
    int animIndex = -1;
    int animCount = 0;
    for (int i = 0; i < document.components.size(); ++i) {
        const Component &component = document.components.at(i);
        if (component.type == Component::Anim && component.frames.size() >= 2) {
            animIndex = i;
            ++animCount;
        }
    }
    if (animCount != 1) return render(document, snapshot, false, 0);

    const Component &animation = document.components.at(animIndex);
    QImage output(document.width, document.height, QImage::Format_ARGB32);
    output.fill(Qt::black);
    QPainter painter(&output);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setRenderHint(QPainter::SmoothPixmapTransform, true);
    const QImage background = document.background();
    if (!background.isNull())
        painter.drawImage(QRect(0, 0, document.width, document.height), background);
    for (int i = 0; i < animIndex; ++i)
        drawComponent(painter, document.components.at(i), document, snapshot, false, 0);

    // 在动画区域挖一个透明洞，由网页端在底层本地播放动画帧。
    painter.setCompositionMode(QPainter::CompositionMode_Clear);
    painter.fillRect(QRect(animation.x, animation.y, animation.width, animation.height),
                     Qt::transparent);
    painter.setCompositionMode(QPainter::CompositionMode_SourceOver);

    for (int i = animIndex + 1; i < document.components.size(); ++i)
        drawComponent(painter, document.components.at(i), document, snapshot, false, 0);
    painter.end();
    return output;
}

QImage ScreenRenderer::renderRegion(const TemplateDocument &document,
                                    const HardwareSnapshot &snapshot,
                                    const QRect &region,
                                    bool mock,
                                    int animationFrame)
{
    const QRect bounds = region.intersected(QRect(0, 0, document.width, document.height));
    if (bounds.isEmpty()) return QImage();
    QImage output(bounds.size(), QImage::Format_ARGB32);
    output.fill(Qt::black);
    QPainter painter(&output);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setRenderHint(QPainter::SmoothPixmapTransform, true);
    painter.translate(-bounds.topLeft());
    const QImage background = document.background();
    if (!background.isNull())
        painter.drawImage(QRect(0, 0, document.width, document.height), background);
    for (int i = 0; i < document.components.size(); ++i)
        drawComponent(painter, document.components.at(i), document, snapshot, mock, animationFrame);
    painter.end();
    return output;
}

void ScreenRenderer::renderComponent(QPainter &painter,
                                     const Component &component,
                                     const TemplateDocument &document,
                                     const HardwareSnapshot &snapshot,
                                     bool mock,
                                     int animationFrame)
{
    drawComponent(painter, component, document, snapshot, mock, animationFrame);
}

void ScreenRenderer::drawComponent(QPainter &painter,
                                   const Component &component,
                                   const TemplateDocument &document,
                                   const HardwareSnapshot &snapshot,
                                   bool mock,
                                   int animationFrame)
{
    painter.save();
    if (component.type == Component::Text || component.type == Component::Data) {
        const QString text = component.displayText(snapshot);
        const QFont font = fontFor(component, document);
        const QFontMetrics metrics(font);
        const int left = alignedX(component, metrics, text);
        QPainterPath path;
        path.addText(left, component.y, font, text);
        painter.fillPath(path, component.color);
        if (component.type == Component::Text && component.stroke) {
            QPen pen(component.strokeColor);
            pen.setWidth(qMax(1, component.lineWidth));
            painter.strokePath(path, pen);
        }
    } else if (component.type == Component::Image) {
        const QImage image = loadImage(document, component.resource);
        if (!image.isNull()) {
            if (component.stretch)
                painter.drawImage(QRect(component.x, component.y, component.width, component.height), image);
            else
                painter.drawImage(QRect(component.x, component.y, component.width, component.height),
                                  image, QRect(0, 0, qMin(component.width, image.width()), qMin(component.height, image.height())));
        }
    } else if (component.type == Component::Anim) {
        if (!component.frames.isEmpty()) {
            const int index = animationFrame % component.frames.size();
            const QImage image = loadImage(document, component.frames.at(index));
            if (!image.isNull())
                painter.drawImage(QRect(component.x, component.y, component.width, component.height), image);
        }
    } else if (component.type == Component::Shape) {
        QPen pen(component.color);
        pen.setWidth(qMax(1, component.lineWidth));
        painter.setPen(pen);
        painter.setBrush(Qt::NoBrush);
        const QRect rect(component.x, component.y, component.width, component.height);
        if (component.shapeType == QStringLiteral("line"))
            painter.drawLine(component.x, component.y, component.width, component.height);
        else if (component.shapeType == QStringLiteral("strokeRect"))
            painter.drawRoundedRect(rect, component.arc, component.arc);
        else if (component.shapeType == QStringLiteral("fillRect")) {
            painter.setPen(Qt::NoPen);
            painter.setBrush(component.color);
            painter.drawRoundedRect(rect, component.arc, component.arc);
        } else if (component.shapeType == QStringLiteral("strokeOval"))
            painter.drawEllipse(rect);
        else if (component.shapeType == QStringLiteral("fillOval")) {
            painter.setPen(Qt::NoPen);
            painter.setBrush(component.color);
            painter.drawEllipse(rect);
        }
    } else if (component.type == Component::Bar) {
        bool ok = false;
        double percent = component.barPercent(snapshot, &ok);
        if (!ok) percent = 0;
        if (mock && !snapshot.contains(component.name)) percent = 50;
        const QRect total = barRect(component);
        const int bw = component.style == QStringLiteral("style1") ? component.borderWidth : 0;
        const int maxLength = component.direction == QStringLiteral("vertical")
            ? total.height() : total.width();
        const int length = qRound(qMax(0, maxLength - 2 * bw) * percent / 100.0);
        QPen pen(component.borderColor);
        pen.setWidth(qMax(1, component.borderWidth * (component.style == QStringLiteral("style1") ? 2 : 1)));
        painter.setPen(component.style == QStringLiteral("style1") ? pen : QPen(Qt::NoPen));
        painter.setBrush(component.style == QStringLiteral("style1") ? Qt::NoBrush : QBrush(component.borderColor));
        painter.drawRoundedRect(total.adjusted(bw, bw, -bw, -bw), component.arc, component.arc);
        painter.setPen(Qt::NoPen);
        painter.setBrush(component.color);
        QRect filled = total.adjusted(bw, bw, -bw, -bw);
        if (component.direction == QStringLiteral("vertical"))
            filled.setBottom(filled.top() + length - 1);
        else
            filled.setRight(filled.left() + length - 1);
        if (filled.width() > 0 && filled.height() > 0)
            painter.drawRoundedRect(filled, component.arc, component.arc);
    }
    painter.restore();
}
