#include "BenchmarkDialog.h"

#include <QApplication>
#include <QDateTime>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QProgressBar>
#include <QPushButton>
#include <QThread>
#include <QVBoxLayout>
#include <QtMath>

namespace {
double runCpuBenchmark()
{
    const int iterations = 10000000;
    QElapsedTimer timer;
    timer.start();
    volatile double sink = 0.0;
    double a = 1.0001, b = 0.9999, c = 1.0000001;
    for (int i = 0; i < iterations; ++i) {
        a = a * b + c;
        b = b * a - c;
        if (i % 1000 == 0) { sink = a + b; }
    }
    const qint64 ms = timer.elapsed();
    if (ms <= 0) return 0.0;
    return static_cast<double>(iterations) * 3.0 / 1000000.0 * 1000.0 / static_cast<double>(ms);
}

double runMemoryBenchmark()
{
    const int sizeMiB = 200;
    const int bytes = sizeMiB * 1024 * 1024;
    QByteArray buffer(bytes, 0x55);
    QElapsedTimer timer;
    timer.start();
    const int passes = 5;
    for (int p = 0; p < passes; ++p) {
        volatile quint8 sum = 0;
        for (int i = 0; i < bytes; i += 64) {
            buffer[i] = static_cast<char>(p & 0xFF);
            sum += buffer[i];
        }
    }
    const qint64 ms = timer.elapsed();
    if (ms <= 0) return 0.0;
    const double gb = static_cast<double>(bytes) * passes / (1024.0 * 1024.0 * 1024.0);
    return gb * 1000.0 / static_cast<double>(ms);
}
}

BenchmarkDialog::BenchmarkDialog(QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(QStringLiteral("硬件评测"));
    resize(680, 440);

    QHBoxLayout *root = new QHBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    // ===== 左侧：大字号总分（白色背景）=====
    QWidget *leftWidget = new QWidget;
    leftWidget->setStyleSheet("QWidget { background-color: white; }");
    QVBoxLayout *leftLayout = new QVBoxLayout(leftWidget);
    leftLayout->setContentsMargins(32, 32, 32, 32);
    leftLayout->setSpacing(16);

    m_totalLabel = new QLabel(QStringLiteral("综合得分"));
    m_totalLabel->setAlignment(Qt::AlignCenter);
    m_totalLabel->setStyleSheet("QLabel { color: #666; font-size: 14px; }");
    leftLayout->addWidget(m_totalLabel);

    m_totalScore = new QLabel(QStringLiteral("--"));
    m_totalScore->setAlignment(Qt::AlignCenter);
    QFont totalFont = m_totalScore->font();
    totalFont.setPointSize(56);
    totalFont.setBold(true);
    m_totalScore->setFont(totalFont);
    m_totalScore->setStyleSheet("QLabel { color: #007AFF; }");
    leftLayout->addWidget(m_totalScore);

    leftLayout->addStretch();

    m_compareLabel = new QLabel(QStringLiteral("对比参考：i5-12400 ≈ 2500\ni7-13700K ≈ 4200\nR5-5600 ≈ 2200"));
    m_compareLabel->setAlignment(Qt::AlignCenter);
    m_compareLabel->setStyleSheet("QLabel { color: #999; font-size: 12px; }");
    leftLayout->addWidget(m_compareLabel);

    leftLayout->addStretch();

    root->addWidget(leftWidget, 3);

    // ===== 右侧：分项卡片 + 按钮（浅灰背景）=====
    QWidget *rightWidget = new QWidget;
    rightWidget->setStyleSheet("QWidget { background-color: #f5f5f7; }");
    rightWidget->setFixedWidth(240);
    QVBoxLayout *rightLayout = new QVBoxLayout(rightWidget);
    rightLayout->setContentsMargins(24, 24, 24, 24);
    rightLayout->setSpacing(16);

    // CPU 卡片
    QFrame *cpuCard = new QFrame;
    cpuCard->setStyleSheet(
        "QFrame { background-color: white; border-radius: 10px; padding: 16px; }"
    );
    QVBoxLayout *cpuCardLayout = new QVBoxLayout(cpuCard);
    cpuCardLayout->setSpacing(8);
    QLabel *cpuTitle = new QLabel(QStringLiteral("处理器"));
    cpuTitle->setStyleSheet("QLabel { color: #666; font-size: 13px; }");
    cpuCardLayout->addWidget(cpuTitle);
    m_cpuScore = new QLabel(QStringLiteral("--"));
    QFont cpuFont = m_cpuScore->font();
    cpuFont.setPointSize(22);
    cpuFont.setBold(true);
    m_cpuScore->setFont(cpuFont);
    m_cpuScore->setStyleSheet("QLabel { color: #333; }");
    cpuCardLayout->addWidget(m_cpuScore);
    rightLayout->addWidget(cpuCard);

    // 内存卡片
    QFrame *memCard = new QFrame;
    memCard->setStyleSheet(
        "QFrame { background-color: white; border-radius: 10px; padding: 16px; }"
    );
    QVBoxLayout *memCardLayout = new QVBoxLayout(memCard);
    memCardLayout->setSpacing(8);
    QLabel *memTitle = new QLabel(QStringLiteral("内存"));
    memTitle->setStyleSheet("QLabel { color: #666; font-size: 13px; }");
    memCardLayout->addWidget(memTitle);
    m_memScore = new QLabel(QStringLiteral("--"));
    QFont memFont = m_memScore->font();
    memFont.setPointSize(22);
    memFont.setBold(true);
    m_memScore->setFont(memFont);
    m_memScore->setStyleSheet("QLabel { color: #333; }");
    memCardLayout->addWidget(m_memScore);
    rightLayout->addWidget(memCard);

    rightLayout->addStretch();

    // 进度条
    m_progress = new QProgressBar;
    m_progress->setRange(0, 100);
    m_progress->setValue(0);
    m_progress->setTextVisible(false);
    m_progress->setFixedHeight(8);
    m_progress->setStyleSheet(
        "QProgressBar { background-color: #e0e0e0; border-radius: 4px; border: none; }"
        "QProgressBar::chunk { background-color: #007AFF; border-radius: 4px; }"
    );
    rightLayout->addWidget(m_progress);

    // 按钮
    m_runButton = new QPushButton(QStringLiteral("开始评测"));
    m_runButton->setStyleSheet(
        "QPushButton { background-color: #34C759; color: white; padding: 12px 0px; border-radius: 6px; border: none; font-size: 14px; }"
        "QPushButton:hover { background-color: #28A745; }"
        "QPushButton:disabled { background-color: #A8D8B9; }"
    );
    connect(m_runButton, &QPushButton::clicked, this, &BenchmarkDialog::runBenchmark);
    rightLayout->addWidget(m_runButton);

    QPushButton *closeBtn = new QPushButton(QStringLiteral("关闭"));
    closeBtn->setStyleSheet(
        "QPushButton { background-color: white; color: #333; padding: 10px 0px; border-radius: 6px; border: none; border: 1px solid #e0e0e0; }"
        "QPushButton:hover { background-color: #f0f0f0; }"
    );
    connect(closeBtn, &QPushButton::clicked, this, &QDialog::accept);
    rightLayout->addWidget(closeBtn);

    root->addWidget(rightWidget);
}

void BenchmarkDialog::runBenchmark()
{
    m_runButton->setEnabled(false);
    m_progress->setValue(10);
    m_cpuScore->setText(QStringLiteral("..."));
    m_memScore->setText(QStringLiteral("..."));
    m_totalScore->setText(QStringLiteral("--"));
    QApplication::processEvents();

    const double cpuOpm = runCpuBenchmark();
    m_progress->setValue(50);
    QApplication::processEvents();

    const double memGb = runMemoryBenchmark();
    m_progress->setValue(100);

    const double cpuScore = cpuOpm * 10.0;
    const double memScore = memGb * 100.0;
    const double total = cpuScore * 0.6 + memScore * 0.4;

    m_cpuScore->setText(QStringLiteral("%1").arg(qRound(cpuScore)));
    m_memScore->setText(QStringLiteral("%1").arg(qRound(memScore)));
    m_totalScore->setText(QStringLiteral("%1").arg(qRound(total)));
    m_runButton->setEnabled(true);
}
