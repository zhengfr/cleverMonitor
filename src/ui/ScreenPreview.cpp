#include "ScreenPreview.h"

#include <QKeyEvent>
#include <QLinearGradient>
#include <QPainter>

ScreenPreview::ScreenPreview(QWidget *parent)
    : QWidget(parent)
{
    setMinimumSize(480, 320);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    // 全屏显示时需要接收键盘事件，以便按 ESC 退出全屏
    setFocusPolicy(Qt::StrongFocus);
}

void ScreenPreview::setImage(const QImage &image)
{
    m_image = image;
    update();
}

const QImage &ScreenPreview::image() const
{
    return m_image;
}

QSize ScreenPreview::sizeHint() const
{
    return QSize(640, 480);
}

void ScreenPreview::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    QLinearGradient background(0, 0, width(), height());
    background.setColorAt(0, QColor(QStringLiteral("#0A0F16")));
    background.setColorAt(1, QColor(QStringLiteral("#111827")));
    painter.fillRect(rect(), background);

    painter.setPen(QColor(QStringLiteral("#263447")));
    painter.drawRoundedRect(rect().adjusted(4, 4, -5, -5), 8, 8);
    if (m_image.isNull()) {
        painter.setPen(QColor(QStringLiteral("#8B98A9")));
        painter.drawText(rect(), Qt::AlignCenter, QStringLiteral("WAITING FOR FRAME"));
        return;
    }

    const QRect canvas = rect().adjusted(12, 12, -12, -12);
    // 按设备像素比缩放，保证在不同分辨率/不同缩放比例的屏幕上全屏显示依然清晰且铺满
    const qreal dpr = devicePixelRatioF();
    const QSize pixelSize(qMax(1, qRound(canvas.width() * dpr)),
                          qMax(1, qRound(canvas.height() * dpr)));
    QImage scaled = m_image.scaled(pixelSize, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    scaled.setDevicePixelRatio(dpr);
    const QSize logical(qRound(scaled.width() / dpr), qRound(scaled.height() / dpr));
    const QRect target(canvas.x() + (canvas.width() - logical.width()) / 2,
                       canvas.y() + (canvas.height() - logical.height()) / 2,
                       logical.width(), logical.height());
    painter.drawImage(target, scaled);
    painter.setPen(QColor(QStringLiteral("#40516A")));
    painter.drawRect(target.adjusted(0, 0, -1, -1));

    painter.setPen(QPen(QColor(QStringLiteral("#22D3EE")), 2));
    const int corner = qMin(18, qMin(target.width(), target.height()) / 5);
    const int left = target.left();
    const int right = target.right() - 1;
    const int top = target.top();
    const int bottom = target.bottom() - 1;
    painter.drawLine(left, top + corner, left, top);
    painter.drawLine(left, top, left + corner, top);
    painter.drawLine(right - corner, top, right, top);
    painter.drawLine(right, top, right, top + corner);
    painter.drawLine(left, bottom - corner, left, bottom);
    painter.drawLine(left, bottom, left + corner, bottom);
    painter.drawLine(right - corner, bottom, right, bottom);
    painter.drawLine(right, bottom - corner, right, bottom);
}

void ScreenPreview::keyPressEvent(QKeyEvent *event)
{
    if (event->key() == Qt::Key_Escape && isFullScreen()) {
        emit exitFullScreenRequested();
        return;
    }
    QWidget::keyPressEvent(event);
}
