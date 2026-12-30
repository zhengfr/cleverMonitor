#ifndef METRICCARD_H
#define METRICCARD_H

#include <QColor>
#include <QFrame>
#include <QString>

class QLabel;

class MetricCard : public QFrame
{
    Q_OBJECT
public:
    explicit MetricCard(const QString &code, const QString &title,
                        const QColor &accent, QWidget *parent = 0);

    void setMetric(const QString &value, const QString &unit, const QString &detail);
    void clearMetric();

protected:
    void paintEvent(QPaintEvent *event);

private:
    QColor m_accent;
    QLabel *m_value;
    QLabel *m_unit;
    QLabel *m_detail;
};

#endif
