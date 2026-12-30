#include "HealthCheckDialog.h"

#include <QGridLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>
#include <QProgressBar>
#include <QFrame>

#include "../core/HardwareSnapshot.h"

HealthCheckDialog::HealthCheckDialog(const HardwareSnapshot &snapshot, QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(QStringLiteral("硬件体检"));
    resize(860, 560);

    QHBoxLayout *root = new QHBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    // ===== 左侧主区域（白色背景）=====
    QWidget *leftWidget = new QWidget;
    leftWidget->setStyleSheet("QWidget { background-color: white; }");
    QVBoxLayout *leftLayout = new QVBoxLayout(leftWidget);
    leftLayout->setContentsMargins(28, 24, 28, 24);
    leftLayout->setSpacing(16);

    // 顶部：大图标 + 状态文案
    QHBoxLayout *headerLayout = new QHBoxLayout;
    headerLayout->setSpacing(20);

    m_iconLabel = new QLabel(QStringLiteral("✓"));
    m_iconLabel->setFixedSize(72, 72);
    m_iconLabel->setAlignment(Qt::AlignCenter);
    QFont iconFont = m_iconLabel->font();
    iconFont.setPointSize(36);
    iconFont.setBold(true);
    m_iconLabel->setFont(iconFont);
    m_iconLabel->setStyleSheet(
        "QLabel { color: #ffffff; background-color: #34C759; border-radius: 36px; }"
    );
    headerLayout->addWidget(m_iconLabel);

    QVBoxLayout *textLayout = new QVBoxLayout;
    textLayout->setSpacing(6);

    m_statusLabel = new QLabel(QStringLiteral("正在评估…"));
    QFont statusFont = m_statusLabel->font();
    statusFont.setPointSize(18);
    statusFont.setBold(true);
    m_statusLabel->setFont(statusFont);
    m_statusLabel->setStyleSheet("QLabel { color: #333; }");
    textLayout->addWidget(m_statusLabel);

    m_summaryLabel = new QLabel(QStringLiteral("CPU 温度：--    显卡温度：--    主板温度：--    风扇转速：--"));
    m_summaryLabel->setStyleSheet("QLabel { color: #666666; font-size: 13px; }");
    textLayout->addWidget(m_summaryLabel);

    headerLayout->addLayout(textLayout, 1);
    leftLayout->addLayout(headerLayout);

    // 评分进度条
    QHBoxLayout *scoreLayout = new QHBoxLayout;
    scoreLayout->setSpacing(12);

    m_scoreBar = new QProgressBar;
    m_scoreBar->setRange(0, 100);
    m_scoreBar->setValue(0);
    m_scoreBar->setTextVisible(false);
    m_scoreBar->setFixedHeight(20);
    m_scoreBar->setStyleSheet(
        "QProgressBar { background-color: #f0f0f0; border-radius: 10px; border: none; }"
        "QProgressBar::chunk { background-color: #34C759; border-radius: 10px; }"
    );
    scoreLayout->addWidget(m_scoreBar, 1);

    m_scoreLabel = new QLabel(QStringLiteral("-- / 100"));
    QFont scoreFont = m_scoreLabel->font();
    scoreFont.setPointSize(16);
    scoreFont.setBold(true);
    m_scoreLabel->setFont(scoreFont);
    m_scoreLabel->setStyleSheet("QLabel { color: #34C759; }");
    scoreLayout->addWidget(m_scoreLabel);

    leftLayout->addLayout(scoreLayout);

    // 详细指标表
    m_table = new QTableWidget(0, 4);
    m_table->setHorizontalHeaderLabels(QStringList()
        << QStringLiteral("硬件项") << QStringLiteral("当前值")
        << QStringLiteral("安全阈值") << QStringLiteral("状态"));
    m_table->horizontalHeader()->setStretchLastSection(true);
    m_table->verticalHeader()->setVisible(false);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setStyleSheet(
        "QTableWidget { border: 1px solid #e0e0e0; border-radius: 8px; gridline-color: #f0f0f0; }"
        "QHeaderView::section { background-color: #fafafa; padding: 8px; border: none; border-bottom: 1px solid #e0e0e0; }"
    );
    leftLayout->addWidget(m_table, 1);

    root->addWidget(leftWidget, 2);

    // ===== 右侧边栏（浅灰背景，仿鲁大师右侧设置区）=====
    QWidget *rightWidget = new QWidget;
    rightWidget->setStyleSheet("QWidget { background-color: #f5f5f7; }");
    rightWidget->setFixedWidth(220);
    QVBoxLayout *rightLayout = new QVBoxLayout(rightWidget);
    rightLayout->setContentsMargins(20, 24, 20, 24);
    rightLayout->setSpacing(16);

    QLabel *rightTitle = new QLabel(QStringLiteral("体检建议"));
    QFont rtFont = rightTitle->font();
    rtFont.setPointSize(14);
    rtFont.setBold(true);
    rightTitle->setFont(rtFont);
    rightTitle->setStyleSheet("QLabel { color: #333; }");
    rightLayout->addWidget(rightTitle);

    QLabel *rightTip = new QLabel(QStringLiteral("所有指标均在安全范围内，硬件状态良好。"));
    rightTip->setWordWrap(true);
    rightTip->setStyleSheet("QLabel { color: #666; font-size: 13px; }");
    rightLayout->addWidget(rightTip);

    rightLayout->addStretch();

    // 关闭按钮
    QPushButton *closeBtn = new QPushButton(QStringLiteral("关闭"));
    closeBtn->setStyleSheet(
        "QPushButton { background-color: #007AFF; color: white; padding: 10px 0px; border-radius: 6px; border: none; }"
        "QPushButton:hover { background-color: #0056CC; }"
    );
    connect(closeBtn, &QPushButton::clicked, this, &QDialog::accept);
    rightLayout->addWidget(closeBtn);

    root->addWidget(rightWidget);

    rebuildTable(snapshot);
}

double HealthCheckDialog::limitFor(const QString &key)
{
    if (key == QStringLiteral("cpu温度")) return 85.0;
    if (key == QStringLiteral("显卡温度")) return 85.0;
    if (key == QStringLiteral("主板温度")) return 70.0;
    if (key == QStringLiteral("硬盘温度")) return 55.0;
    if (key == QStringLiteral("cpu使用率")) return 95.0;
    if (key == QStringLiteral("显卡使用率")) return 95.0;
    if (key == QStringLiteral("内存使用率")) return 90.0;
    return -1.0;
}

void HealthCheckDialog::rebuildTable(const HardwareSnapshot &snapshot)
{
    const QStringList items = QStringList()
        << QStringLiteral("cpu温度") << QStringLiteral("cpu使用率")
        << QStringLiteral("显卡温度") << QStringLiteral("显卡使用率")
        << QStringLiteral("主板温度") << QStringLiteral("硬盘温度")
        << QStringLiteral("内存使用率");

    int rows = 0;
    int warnings = 0;
    int notices = 0;
    double totalScore = 100.0;

    auto val = [&snapshot](const QString &key, const QString &unit) -> QString {
        bool ok = false;
        double v = snapshot.number(key, &ok);
        if (!ok) return QStringLiteral("--");
        return QStringLiteral("<span style='color:#007AFF; font-weight:bold'>%1</span>%2").arg(v, 0, 'f', 1).arg(unit);
    };

    QString summary = QStringLiteral(
        "CPU 温度：%1    显卡温度：%2    主板温度：%3    硬盘温度：%4    风扇转速：%5"
    ).arg(val(QStringLiteral("cpu温度"), QStringLiteral("℃")))
     .arg(val(QStringLiteral("显卡温度"), QStringLiteral("℃")))
     .arg(val(QStringLiteral("主板温度"), QStringLiteral("℃")))
     .arg(val(QStringLiteral("硬盘温度"), QStringLiteral("℃")))
     .arg(val(QStringLiteral("风扇转速"), QStringLiteral(" RPM")));
    m_summaryLabel->setText(summary);
    m_summaryLabel->setTextFormat(Qt::RichText);

    m_table->setRowCount(0);
    for (const QString &key : items) {
        bool ok = false;
        const double value = snapshot.number(key, &ok);
        if (!ok) continue;
        const double limit = limitFor(key);
        m_table->insertRow(rows);
        QTableWidgetItem *nameItem = new QTableWidgetItem(key);
        QTableWidgetItem *valueItem = new QTableWidgetItem(QString::number(value, 'f', 1));
        QTableWidgetItem *limitItem = new QTableWidgetItem(limit > 0 ? QString::number(limit, 'f', 0) : QStringLiteral("-"));
        QString stateText = QStringLiteral("正常");
        bool warn = false;
        bool notice = false;
        if (limit > 0 && value >= limit) {
            warn = true;
            stateText = QStringLiteral("偏高");
            totalScore -= 15.0;
        } else if (limit > 0 && value >= limit * 0.85) {
            notice = true;
            stateText = QStringLiteral("注意");
            totalScore -= 5.0;
        }
        if (warn) ++warnings;
        if (notice) ++notices;
        QTableWidgetItem *stateItem = new QTableWidgetItem(stateText);
        if (warn) {
            nameItem->setBackground(QBrush(QColor(255, 235, 238)));
            valueItem->setBackground(QBrush(QColor(255, 235, 238)));
            stateItem->setBackground(QBrush(QColor(255, 59, 48)));
            stateItem->setForeground(QBrush(QColor(255, 255, 255)));
        } else if (notice) {
            nameItem->setBackground(QBrush(QColor(255, 248, 225)));
            valueItem->setBackground(QBrush(QColor(255, 248, 225)));
            stateItem->setBackground(QBrush(QColor(255, 149, 0)));
            stateItem->setForeground(QBrush(QColor(255, 255, 255)));
        }
        m_table->setItem(rows, 0, nameItem);
        m_table->setItem(rows, 1, valueItem);
        m_table->setItem(rows, 2, limitItem);
        m_table->setItem(rows, 3, stateItem);
        ++rows;
    }

    if (rows == 0) {
        m_scoreLabel->setText(QStringLiteral("N/A"));
        m_scoreBar->setValue(0);
        m_statusLabel->setText(QStringLiteral("未采集到传感器数据"));
        m_iconLabel->setText(QStringLiteral("!"));
        m_iconLabel->setStyleSheet("QLabel { color: #ffffff; background-color: #FF9500; border-radius: 36px; }");
        return;
    }

    totalScore = qBound(0.0, totalScore, 100.0);
    m_scoreBar->setValue(qRound(totalScore));
    m_scoreLabel->setText(QStringLiteral("%1 / 100").arg(qRound(totalScore)));

    QString barColor;
    QString iconStyle;
    if (totalScore >= 90) {
        barColor = "#34C759";
        iconStyle = "QLabel { color: #ffffff; background-color: #34C759; border-radius: 36px; }";
        m_iconLabel->setText(QStringLiteral("✓"));
    } else if (totalScore >= 70) {
        barColor = "#FF9500";
        iconStyle = "QLabel { color: #ffffff; background-color: #FF9500; border-radius: 36px; }";
        m_iconLabel->setText(QStringLiteral("!"));
    } else {
        barColor = "#FF3B30";
        iconStyle = "QLabel { color: #ffffff; background-color: #FF3B30; border-radius: 36px; }";
        m_iconLabel->setText(QStringLiteral("✗"));
    }
    m_iconLabel->setStyleSheet(iconStyle);
    m_scoreLabel->setStyleSheet(QStringLiteral("QLabel { color: %1; }").arg(barColor));
    m_scoreBar->setStyleSheet(
        QStringLiteral("QProgressBar { background-color: #f0f0f0; border-radius: 10px; border: none; }"
                       "QProgressBar::chunk { background-color: %1; border-radius: 10px; }").arg(barColor)
    );

    if (warnings == 0 && notices == 0) {
        m_statusLabel->setText(QStringLiteral("当前硬件温度正常，散热情况良好"));
    } else if (warnings > 0) {
        m_statusLabel->setText(QStringLiteral("发现 %1 项偏高，%2 项需要注意").arg(warnings).arg(notices));
    } else {
        m_statusLabel->setText(QStringLiteral("有 %1 项需要注意，建议关注散热").arg(notices));
    }
}
