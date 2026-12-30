#include "DriverCheckDialog.h"

#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QComboBox>
#include <QPushButton>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QVBoxLayout>
#include <QFrame>

#ifdef Q_OS_WIN
#include <windows.h>
#include <setupapi.h>
#include <cfgmgr32.h>
#pragma comment(lib, "setupapi.lib")
#endif

DriverCheckDialog::DriverCheckDialog(QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(QStringLiteral("驱动检测"));
    resize(860, 520);

    QHBoxLayout *root = new QHBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    // ===== 左侧边栏（浅灰背景：统计+筛选）=====
    QWidget *leftWidget = new QWidget;
    leftWidget->setStyleSheet("QWidget { background-color: #f5f5f7; }");
    leftWidget->setFixedWidth(220);
    QVBoxLayout *leftLayout = new QVBoxLayout(leftWidget);
    leftLayout->setContentsMargins(20, 24, 20, 24);
    leftLayout->setSpacing(16);

    QLabel *titleLabel = new QLabel(QStringLiteral("驱动检测"));
    QFont titleFont = titleLabel->font();
    titleFont.setPointSize(16);
    titleFont.setBold(true);
    titleLabel->setFont(titleFont);
    titleLabel->setStyleSheet("QLabel { color: #333; }");
    leftLayout->addWidget(titleLabel);

    // 统计卡片
    QFrame *statCard = new QFrame;
    statCard->setStyleSheet(
        "QFrame { background-color: white; border-radius: 10px; padding: 16px; }"
    );
    QVBoxLayout *statLayout = new QVBoxLayout(statCard);
    statLayout->setSpacing(12);

    m_totalLabel = new QLabel(QStringLiteral("设备总数：--"));
    m_totalLabel->setStyleSheet("QLabel { color: #333; font-size: 14px; font-weight: bold; }");
    statLayout->addWidget(m_totalLabel);

    m_statusLabel = new QLabel(QStringLiteral("正常：--\n异常：--"));
    m_statusLabel->setStyleSheet("QLabel { color: #666; font-size: 13px; }");
    statLayout->addWidget(m_statusLabel);

    leftLayout->addWidget(statCard);

    // 筛选
    QLabel *filterLabel = new QLabel(QStringLiteral("筛选"));
    filterLabel->setStyleSheet("QLabel { color: #666; font-size: 13px; }");
    leftLayout->addWidget(filterLabel);

    m_filterCombo = new QComboBox;
    m_filterCombo->addItem(QStringLiteral("全部设备"));
    m_filterCombo->addItem(QStringLiteral("仅异常设备"));
    m_filterCombo->setStyleSheet(
        "QComboBox { padding: 8px 12px; border: 1px solid #e0e0e0; border-radius: 6px; background: white; }"
    );
    connect(m_filterCombo, static_cast<void (QComboBox::*)(int)>(&QComboBox::currentIndexChanged),
            this, &DriverCheckDialog::filterChanged);
    leftLayout->addWidget(m_filterCombo);

    leftLayout->addStretch();

    // 按钮
    m_refreshButton = new QPushButton(QStringLiteral("重新检测"));
    m_refreshButton->setStyleSheet(
        "QPushButton { background-color: #007AFF; color: white; padding: 10px 0px; border-radius: 6px; border: none; }"
        "QPushButton:hover { background-color: #0056CC; }"
    );
    connect(m_refreshButton, &QPushButton::clicked, this, &DriverCheckDialog::refreshDevices);
    leftLayout->addWidget(m_refreshButton);

    QPushButton *closeBtn = new QPushButton(QStringLiteral("关闭"));
    closeBtn->setStyleSheet(
        "QPushButton { background-color: white; color: #333; padding: 10px 0px; border-radius: 6px; border: none; border: 1px solid #e0e0e0; }"
        "QPushButton:hover { background-color: #f0f0f0; }"
    );
    connect(closeBtn, &QPushButton::clicked, this, &QDialog::accept);
    leftLayout->addWidget(closeBtn);

    root->addWidget(leftWidget);

    // ===== 右侧：设备表格（白色背景）=====
    QWidget *rightWidget = new QWidget;
    rightWidget->setStyleSheet("QWidget { background-color: white; }");
    QVBoxLayout *rightLayout = new QVBoxLayout(rightWidget);
    rightLayout->setContentsMargins(24, 24, 24, 24);

    m_table = new QTableWidget(0, 4);
    m_table->setHorizontalHeaderLabels(QStringList()
        << QStringLiteral("设备名称") << QStringLiteral("状态")
        << QStringLiteral("问题代码") << QStringLiteral("驱动版本"));
    m_table->horizontalHeader()->setStretchLastSection(true);
    m_table->verticalHeader()->setVisible(false);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setStyleSheet(
        "QTableWidget { border: 1px solid #e0e0e0; border-radius: 8px; gridline-color: #f0f0f0; }"
        "QHeaderView::section { background-color: #fafafa; padding: 8px; border: none; border-bottom: 1px solid #e0e0e0; }"
    );
    rightLayout->addWidget(m_table);

    root->addWidget(rightWidget, 1);

    refreshDevices();
}

void DriverCheckDialog::refreshDevices()
{
    m_table->setRowCount(0);
    int total = 0;
    int normal = 0;
    int abnormal = 0;

#ifdef Q_OS_WIN
    HDEVINFO devInfo = SetupDiGetClassDevs(nullptr, nullptr, nullptr, DIGCF_ALLCLASSES | DIGCF_PRESENT);
    if (devInfo == INVALID_HANDLE_VALUE) return;

    SP_DEVINFO_DATA devData;
    ZeroMemory(&devData, sizeof(devData));
    devData.cbSize = sizeof(devData);

    for (DWORD idx = 0; SetupDiEnumDeviceInfo(devInfo, idx, &devData); ++idx) {
        TCHAR nameBuf[256] = {0};
        DWORD nameLen = 0;
        SetupDiGetDeviceRegistryProperty(devInfo, &devData, SPDRP_FRIENDLYNAME,
            nullptr, reinterpret_cast<PBYTE>(nameBuf), sizeof(nameBuf), &nameLen);
        QString name = QString::fromWCharArray(nameBuf);
        if (name.isEmpty()) {
            SetupDiGetDeviceRegistryProperty(devInfo, &devData, SPDRP_DEVICEDESC,
                nullptr, reinterpret_cast<PBYTE>(nameBuf), sizeof(nameBuf), &nameLen);
            name = QString::fromWCharArray(nameBuf);
        }

        ULONG ulStatus = 0;
        ULONG ulProblem = 0;
        CONFIGRET cr = CM_Get_DevNode_Status(&ulStatus, &ulProblem, devData.DevInst, 0);
        const DWORD problemCode = (cr == CR_SUCCESS) ? ulProblem : 0;

        TCHAR drvBuf[256] = {0};
        DWORD drvLen = 0;
        SetupDiGetDeviceRegistryProperty(devInfo, &devData, SPDRP_DRIVER,
            nullptr, reinterpret_cast<PBYTE>(drvBuf), sizeof(drvBuf), &drvLen);
        QString drv = QString::fromWCharArray(drvBuf);

        ++total;
        const bool hasProblem = (problemCode != 0);
        if (hasProblem) ++abnormal; else ++normal;

        int row = m_table->rowCount();
        m_table->insertRow(row);
        QTableWidgetItem *nameItem = new QTableWidgetItem(name.isEmpty() ? QStringLiteral("(未知设备)") : name);
        QTableWidgetItem *stateItem = new QTableWidgetItem(hasProblem ? QStringLiteral("有问题") : QStringLiteral("正常"));
        QTableWidgetItem *probItem = new QTableWidgetItem(hasProblem ? QStringLiteral("Code %1").arg(problemCode) : QString());
        QTableWidgetItem *drvItem = new QTableWidgetItem(drv);

        if (hasProblem) {
            nameItem->setBackground(QBrush(QColor(255, 235, 238)));
            stateItem->setBackground(QBrush(QColor(255, 59, 48)));
            stateItem->setForeground(QBrush(QColor(255, 255, 255)));
        }
        m_table->setItem(row, 0, nameItem);
        m_table->setItem(row, 1, stateItem);
        m_table->setItem(row, 2, probItem);
        m_table->setItem(row, 3, drvItem);
    }
    SetupDiDestroyDeviceInfoList(devInfo);
#endif

    m_totalLabel->setText(QStringLiteral("设备总数：%1").arg(total));
    m_statusLabel->setText(QStringLiteral("正常：%1\n异常：%2").arg(normal).arg(abnormal));
}

void DriverCheckDialog::filterChanged(int index)
{
    const bool showOnlyAbnormal = (index == 1);
    for (int row = 0; row < m_table->rowCount(); ++row) {
        QTableWidgetItem *stateItem = m_table->item(row, 1);
        const bool isAbnormal = stateItem && stateItem->text() == QStringLiteral("有问题");
        m_table->setRowHidden(row, showOnlyAbnormal && !isAbnormal);
    }
}
