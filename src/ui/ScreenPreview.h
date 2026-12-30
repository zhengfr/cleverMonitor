#ifndef SCREENPREVIEW_H
#define SCREENPREVIEW_H

#include <QImage>
#include <QRect>
#include <QWidget>

class QKeyEvent;

class ScreenPreview : public QWidget
{
    Q_OBJECT
public:
    explicit ScreenPreview(QWidget *parent = 0);
    void setImage(const QImage &image);
    const QImage &image() const;
    QSize sizeHint() const;

signals:
    // 全屏显示时按下 ESC，请求退出全屏
    void exitFullScreenRequested();

protected:
    void paintEvent(QPaintEvent *event);
    void keyPressEvent(QKeyEvent *event);

private:
    QImage m_image;
};
#endif
