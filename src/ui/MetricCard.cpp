#include "MetricCard.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QPainterPath>
#include <QVBoxLayout>
#include <QVariant>

MetricCard::MetricCard(const QString &code, const QString &title,
                       const QColor &accent, QWidget *parent)
    : QFrame(parent), m_accent(accent), m_value(0), m_unit(0), m_detail(0)
{
    setObjectName(QStringLiteral("metricCard"));
    setMinimumSize(175, 142);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);

    QVBoxLayout *layout = new QVBoxLayout(this);
    layout->setContentsMargins(16, 15, 16, 14);
    layout->setSpacing(5);

    QHBoxLayout *heading = new QHBoxLayout();
    QLabel *codeLabel = new QLabel(code, this);
    codeLabel->setObjectName(QStringLiteral("metricCode"));
    codeLabel->setStyleSheet(QStringLiteral("color: %1; font-family: 'Segoe UI'; font-size: 10px; font-weight: 700;").arg(accent.name()));
    QLabel *titleLabel = new QLabel(title, this);
    titleLabel->setProperty("secondary", true);
    titleLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    heading->addWidget(codeLabel);
    heading->addStretch();
    heading->addWidget(titleLabel);
    layout->addLayout(heading);

    QHBoxLayout *valueRow = new QHBoxLayout();
    valueRow->setSpacing(7);
    m_value = new QLabel(QStringLiteral("--"), this);
    m_value->setObjectName(QStringLiteral("metricValue"));
    m_value->setStyleSheet(QStringLiteral("color: #F4F8FC; font-family: 'Segoe UI'; font-size: 31px; font-weight: 700;"));
    m_unit = new QLabel(this);
    m_unit->setStyleSheet(QStringLiteral("color: %1; font-family: 'Segoe UI'; font-size: 11px; font-weight: 700;").arg(accent.name()));
    m_unit->setAlignment(Qt::AlignLeft | Qt::AlignBottom);
    valueRow->addWidget(m_value);
    valueRow->addWidget(m_unit);
    valueRow->addStretch();
    layout->addLayout(valueRow);

    m_detail = new QLabel(this);
    m_detail->setProperty("secondary", true);
    m_detail->setWordWrap(true);
    m_detail->setMinimumHeight(34);
    layout->addWidget(m_detail);
    clearMetric();
}

void MetricCard::setMetric(const QString &value, const QString &unit, const QString &detail)
{
    m_value->setText(value.isEmpty() ? QStringLiteral("--") : value);
    m_unit->setText(value.isEmpty() || value == QStringLiteral("--") ? QString() : unit);
    m_detail->setText(detail);
}

void MetricCard::clearMetric()
{
    setMetric(QStringLiteral("--"), QString(), QStringLiteral("等待传感器数据"));
}

void MetricCard::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event);
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    const QRectF card = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
    QPainterPath path;
    path.addRoundedRect(card, 10, 10);
    painter.fillPath(path, QColor(QStringLiteral("#171C26")));
    painter.setPen(QColor(QStringLiteral("#2A3342")));
    painter.drawPath(path);

    QPen accentPen(m_accent);
    accentPen.setWidth(2);
    painter.setPen(accentPen);
    painter.drawLine(QPointF(16, 1), QPointF(66, 1));
    painter.drawLine(QPointF(width() - 15, 13), QPointF(width() - 15, 29));
    painter.drawLine(QPointF(width() - 15, 13), QPointF(width() - 31, 13));
}
