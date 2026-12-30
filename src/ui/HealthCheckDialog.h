#ifndef HEALTHCHECKDIALOG_H
#define HEALTHCHECKDIALOG_H

#include <QDialog>

class HardwareSnapshot;
class QLabel;
class QTableWidget;
class QProgressBar;

class HealthCheckDialog : public QDialog
{
    Q_OBJECT
public:
    explicit HealthCheckDialog(const HardwareSnapshot &snapshot, QWidget *parent = 0);

private:
    void rebuildTable(const HardwareSnapshot &snapshot);
    static double limitFor(const QString &key);

    QLabel *m_iconLabel;        // 大对勾/警告图标
    QLabel *m_statusLabel;      // "当前硬件温度正常，散热情况良好"
    QLabel *m_summaryLabel;     // 各传感器数值摘要行（蓝色高亮）
    QProgressBar *m_scoreBar;    // 评分进度条
    QLabel *m_scoreLabel;        // 大字号分数
    QTableWidget *m_table;       // 详细指标表
};

#endif
