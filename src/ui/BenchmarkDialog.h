#ifndef BENCHMARKDIALOG_H
#define BENCHMARKDIALOG_H

#include <QDialog>

class QLabel;
class QPushButton;
class QProgressBar;

class BenchmarkDialog : public QDialog
{
    Q_OBJECT
public:
    explicit BenchmarkDialog(QWidget *parent = 0);

private slots:
    void runBenchmark();

private:
    QLabel *m_totalScore;       // 大字号总分
    QLabel *m_totalLabel;        // "综合得分"
    QLabel *m_cpuScore;          // CPU 分项
    QLabel *m_memScore;          // 内存分项
    QLabel *m_compareLabel;      // 对比参考
    QProgressBar *m_progress;
    QPushButton *m_runButton;
};

#endif
