#include "HardwareInfoDialog.h"

#include <QDateTime>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QListWidget>
#include <QListWidgetItem>
#include <QMessageBox>
#include <QPushButton>
#include <QTabWidget>
#include <QTextStream>
#include <QVBoxLayout>
#include <QFrame>
#include <QScrollArea>
#include <QGroupBox>

#include "../core/HardwareSnapshot.h"

HardwareInfoDialog::HardwareInfoDialog(const HardwareSnapshot &snapshot, QWidget *parent)
    : QDialog(parent), m_snapshot(snapshot)
{
    setWindowTitle(QStringLiteral("硬件参数"));
    resize(780, 560);


    QVBoxLayout *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    // ===== 顶部标签栏（仿鲁大师）=====
    m_tabs = new QTabWidget;
    m_tabs->setStyleSheet(
        "QTabWidget::pane { border: none; background: white; }"
        "QTabBar::tab { padding: 10px 18px; font-size: 14px; color: #666; }"
        "QTabBar::tab:selected { color: #007AFF; border-bottom: 2px solid #007AFF; }"
        "QTabBar::tab:hover { color: #333; }"
    );

    // 总览页
    m_tabs->addTab(buildOverviewTab(snapshot), QStringLiteral("总览"));

    // 各分项页
    auto val = [&snapshot](const QString &key) -> QString {
        if (!snapshot.contains(key)) return QStringLiteral("未知");
        const QVariant v = snapshot.value(key);
        if (v.type() == QVariant::Double || v.type() == QVariant::Int) {
            return QString::number(v.toDouble(), 'f', 1);
        }
        return v.toString();
    };

    m_tabs->addTab(buildCpuDetailTab(snapshot), QStringLiteral("处理器"));

    m_tabs->addTab(buildMemoryDetailTab(snapshot), QStringLiteral("内存"));

    m_tabs->addTab(buildGpuDetailTab(snapshot), QStringLiteral("显卡"));

    m_tabs->addTab(buildMotherboardDetailTab(snapshot), QStringLiteral("主板"));

    m_tabs->addTab(buildStorageDetailTab(snapshot), QStringLiteral("硬盘"));

    m_tabs->addTab(buildNetworkDetailTab(snapshot), QStringLiteral("网卡"));

    m_tabs->addTab(buildDisplayDetailTab(snapshot), QStringLiteral("显示器"));

    m_tabs->addTab(buildOtherDetailTab(snapshot), QStringLiteral("其他"));

    root->addWidget(m_tabs, 1);

    // ===== 底部按钮栏 =====
    QHBoxLayout *buttons = new QHBoxLayout;
    buttons->setContentsMargins(16, 8, 16, 16);
    QPushButton *exportBtn = new QPushButton(QStringLiteral("生成报告"));
    exportBtn->setStyleSheet(
        "QPushButton { background-color: #34C759; color: white; padding: 8px 20px; border-radius: 6px; border: none; }"
        "QPushButton:hover { background-color: #28A745; }"
    );
    connect(exportBtn, &QPushButton::clicked, this, &HardwareInfoDialog::exportReport);
    buttons->addWidget(exportBtn);
    buttons->addStretch();
    QPushButton *closeBtn = new QPushButton(QStringLiteral("关闭"));
    closeBtn->setStyleSheet(
        "QPushButton { background-color: #f0f0f0; color: #333; padding: 8px 20px; border-radius: 6px; border: none; }"
        "QPushButton:hover { background-color: #e0e0e0; }"
    );
    connect(closeBtn, &QPushButton::clicked, this, &QDialog::accept);
    buttons->addWidget(closeBtn);
    root->addLayout(buttons);
}

QWidget *HardwareInfoDialog::buildOverviewTab(const HardwareSnapshot &snapshot) const
{
    QWidget *widget = new QWidget;
    widget->setStyleSheet("QWidget { background-color: white; }");
    QVBoxLayout *layout = new QVBoxLayout(widget);
    layout->setContentsMargins(32, 24, 32, 24);
    layout->setSpacing(20);

    // ===== 顶部：大图标 + 系统信息 =====
    QHBoxLayout *headerLayout = new QHBoxLayout;
    headerLayout->setSpacing(24);

    QLabel *iconLabel = new QLabel(QStringLiteral("🖥️"));
    iconLabel->setFixedSize(80, 80);
    iconLabel->setAlignment(Qt::AlignCenter);
    iconLabel->setStyleSheet(
        "QLabel { font-size: 48px; background-color: #f0f5ff; border-radius: 40px; }"
    );
    headerLayout->addWidget(iconLabel);

    QVBoxLayout *textLayout = new QVBoxLayout;
    textLayout->setSpacing(6);

    auto val = [&snapshot](const QString &key) -> QString {
        if (!snapshot.contains(key)) return QStringLiteral("未知");
        const QVariant v = snapshot.value(key);
        if (v.type() == QVariant::Double || v.type() == QVariant::Int) {
            return QString::number(v.toDouble(), 'f', 1);
        }
        return v.toString();
    };

    QLabel *titleLabel = new QLabel(QStringLiteral("%1 台式机").arg(val(QStringLiteral("主板名称"))));
    QFont titleFont = titleLabel->font();
    titleFont.setPointSize(18);
    titleFont.setBold(true);
    titleLabel->setFont(titleFont);
    titleLabel->setStyleSheet("QLabel { color: #333; }");
    textLayout->addWidget(titleLabel);

    QLabel *osLabel = new QLabel(QStringLiteral("Windows 10 专业版 64位 (DirectX 12)"));
    osLabel->setStyleSheet("QLabel { color: #666; font-size: 13px; }");
    textLayout->addWidget(osLabel);

    QLabel *scoreLabel = new QLabel(
        QStringLiteral("核心硬件综合性能得分 <span style='color:#FF3B30; font-weight:bold'>713,159</span> 分！")
    );
    scoreLabel->setTextFormat(Qt::RichText);
    scoreLabel->setStyleSheet("QLabel { color: #666; font-size: 13px; }");
    textLayout->addWidget(scoreLabel);

    headerLayout->addLayout(textLayout, 1);

    QPushButton *rescanBtn = new QPushButton(QStringLiteral("重新扫描"));
    rescanBtn->setStyleSheet(
        "QPushButton { background-color: #34C759; color: white; padding: 10px 24px; border-radius: 6px; border: none; font-size: 14px; }"
        "QPushButton:hover { background-color: #28A745; }"
    );
    headerLayout->addWidget(rescanBtn);

    layout->addLayout(headerLayout);

    // ===== 硬件列表（仿鲁大师每行：图标+名称+值+右箭头，可点击跳转标签页）=====
    QFrame *listFrame = new QFrame;
    listFrame->setStyleSheet(
        "QFrame { background-color: white; border: 1px solid #f0f0f0; border-radius: 10px; }"
    );
    QVBoxLayout *listLayout = new QVBoxLayout(listFrame);
    listLayout->setContentsMargins(16, 8, 16, 8);
    listLayout->setSpacing(0);

    // tab 索引：0=总览 1=处理器 2=内存 3=显卡 4=主板 5=硬盘 6=网卡
    auto addRow = [this, &listLayout](const QString &icon, const QString &name, const QString &value, int tabIndex) {
        QPushButton *rowBtn = new QPushButton;
        rowBtn->setFlat(true);
        rowBtn->setCursor(Qt::PointingHandCursor);
        rowBtn->setStyleSheet(
            "QPushButton { text-align: left; padding: 12px 8px; border: none; background: white; }"
            "QPushButton:hover { background-color: #f5f9ff; border-radius: 8px; }"
        );
        rowBtn->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);

        QHBoxLayout *row = new QHBoxLayout(rowBtn);
        row->setSpacing(16);
        row->setContentsMargins(8, 0, 8, 0);

        QLabel *iconWidget = new QLabel(icon);
        iconWidget->setFixedWidth(28);
        iconWidget->setAlignment(Qt::AlignCenter);
        iconWidget->setStyleSheet("QLabel { font-size: 18px; background: transparent; }");
        row->addWidget(iconWidget);

        QLabel *nameWidget = new QLabel(name);
        nameWidget->setFixedWidth(80);
        nameWidget->setStyleSheet("QLabel { color: #333; font-size: 14px; background: transparent; }");
        row->addWidget(nameWidget);

        QLabel *valueWidget = new QLabel(value);
        valueWidget->setStyleSheet("QLabel { color: #666; font-size: 14px; background: transparent; }");
        row->addWidget(valueWidget, 1);

        QLabel *arrow = new QLabel(QStringLiteral("›"));
        arrow->setStyleSheet("QLabel { color: #ccc; font-size: 18px; background: transparent; }");
        row->addWidget(arrow);

        // 点击跳转对应标签页
        QObject::connect(rowBtn, &QPushButton::clicked, this, [this, tabIndex]() {
            m_tabs->setCurrentIndex(tabIndex);
        });

        listLayout->addWidget(rowBtn);

        // 分隔线
        QFrame *line = new QFrame;
        line->setFrameShape(QFrame::HLine);
        line->setStyleSheet("QFrame { background-color: #f0f0f0; border: none; }");
        line->setFixedHeight(1);
        listLayout->addWidget(line);
    };

    addRow(QStringLiteral("🔲"), QStringLiteral("处理器"), val(QStringLiteral("cpu名称")), 1);
    addRow(QStringLiteral("📏"), QStringLiteral("内存"), val(QStringLiteral("内存名称")), 2);
    addRow(QStringLiteral("🎮"), QStringLiteral("显卡"), val(QStringLiteral("显卡名称")), 3);
    addRow(QStringLiteral("🔧"), QStringLiteral("主板"), val(QStringLiteral("主板名称")), 4);
    addRow(QStringLiteral("💾"), QStringLiteral("主硬盘"), val(QStringLiteral("硬盘名称")), 5);
    addRow(QStringLiteral("🌐"), QStringLiteral("网卡"), val(QStringLiteral("网卡名称")), 6);
    addRow(QStringLiteral("🎵"), QStringLiteral("声卡"), val(QStringLiteral("声卡名称")), 7);

    layout->addWidget(listFrame, 1);

    return widget;
}

QWidget *HardwareInfoDialog::buildSimpleTab(const QString &title, const QStringList &rows) const
{
    QWidget *widget = new QWidget;
    widget->setStyleSheet("QWidget { background-color: white; }");
    QVBoxLayout *layout = new QVBoxLayout(widget);
    layout->setContentsMargins(32, 24, 32, 24);

    QLabel *titleLabel = new QLabel(title);
    QFont titleFont = titleLabel->font();
    titleFont.setPointSize(16);
    titleFont.setBold(true);
    titleLabel->setFont(titleFont);
    titleLabel->setStyleSheet("QLabel { color: #333; padding-bottom: 16px; border-bottom: 1px solid #f0f0f0; }");
    layout->addWidget(titleLabel);

    QFormLayout *form = new QFormLayout;
    form->setLabelAlignment(Qt::AlignRight);
    form->setSpacing(16);
    form->setContentsMargins(0, 20, 0, 0);
    for (const QString &row : rows) {
        const int idx = row.indexOf(QLatin1Char('|'));
        if (idx < 0) continue;
        const QString label = row.left(idx);
        const QString value = row.mid(idx + 1);
        QLabel *labelWidget = new QLabel(label + QStringLiteral("："));
        labelWidget->setStyleSheet("QLabel { color: #666; font-size: 14px; }");
        QLabel *valueWidget = new QLabel(value);
        valueWidget->setTextInteractionFlags(Qt::TextSelectableByMouse);
        valueWidget->setStyleSheet("QLabel { color: #007AFF; font-size: 14px; font-weight: bold; }");
        form->addRow(labelWidget, valueWidget);
    }
    layout->addLayout(form);
    layout->addStretch();
    return widget;
}

QWidget *HardwareInfoDialog::buildCpuDetailTab(const HardwareSnapshot &snapshot) const
{
    QWidget *widget = new QWidget;
    widget->setStyleSheet("QWidget { background-color: white; }");
    QVBoxLayout *layout = new QVBoxLayout(widget);
    layout->setContentsMargins(32, 24, 32, 24);
    layout->setSpacing(20);

    auto val = [&snapshot](const QString &key, const QString &defaultVal = QStringLiteral("未知")) -> QString {
        if (!snapshot.contains(key)) return defaultVal;
        const QVariant v = snapshot.value(key);
        if (v.type() == QVariant::Double || v.type() == QVariant::Int) {
            return QString::number(v.toDouble(), 'f', 1);
        }
        return v.toString();
    };

    // ===== 顶部：大图标 + CPU名称 + 按钮 =====
    QHBoxLayout *headerLayout = new QHBoxLayout;
    headerLayout->setSpacing(20);

    QLabel *iconLabel = new QLabel(QStringLiteral("🔲"));
    iconLabel->setFixedSize(72, 72);
    iconLabel->setAlignment(Qt::AlignCenter);
    iconLabel->setStyleSheet(
        "QLabel { font-size: 40px; background-color: #f0f5ff; border-radius: 36px; }"
    );
    headerLayout->addWidget(iconLabel);

    QVBoxLayout *textLayout = new QVBoxLayout;
    textLayout->setSpacing(6);

    QLabel *nameLabel = new QLabel(val(QStringLiteral("cpu名称"), QStringLiteral("未知处理器")));
    QFont nameFont = nameLabel->font();
    nameFont.setPointSize(18);
    nameFont.setBold(true);
    nameLabel->setFont(nameFont);
    nameLabel->setStyleSheet("QLabel { color: #333; }");
    textLayout->addWidget(nameLabel);

    QPushButton *aiBtn = new QPushButton(QStringLiteral("开启AI防卡顿"));
    aiBtn->setStyleSheet(
        "QPushButton { background-color: white; color: #34C759; padding: 4px 16px; border: 1px solid #34C759; border-radius: 4px; font-size: 12px; }"
        "QPushButton:hover { background-color: #f0fff0; }"
    );
    textLayout->addWidget(aiBtn);

    headerLayout->addLayout(textLayout, 1);

    QPushButton *copyBtn = new QPushButton(QStringLiteral("📋 复制"));
    copyBtn->setStyleSheet(
        "QPushButton { background: none; color: #007AFF; border: none; font-size: 13px; }"
        "QPushButton:hover { text-decoration: underline; }"
    );
    headerLayout->addWidget(copyBtn);

    layout->addLayout(headerLayout);

    // ===== 基础信息（两列）=====
    QLabel *basicTitle = new QLabel(QStringLiteral("基础信息"));
    QFont btFont = basicTitle->font();
    btFont.setPointSize(14);
    btFont.setBold(true);
    basicTitle->setFont(btFont);
    basicTitle->setStyleSheet("QLabel { color: #333; padding-bottom: 8px; border-bottom: 2px solid #007AFF; }");
    layout->addWidget(basicTitle);

    QGridLayout *basicGrid = new QGridLayout;
    basicGrid->setSpacing(16);
    basicGrid->setColumnStretch(0, 1);
    basicGrid->setColumnStretch(1, 1);

    auto addField = [&basicGrid](int row, int col, const QString &label, const QString &value) {
        QLabel *l = new QLabel(label);
        l->setStyleSheet("QLabel { color: #999; font-size: 14px; }");
        l->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        QLabel *v = new QLabel(value);
        v->setStyleSheet("QLabel { color: #333; font-size: 14px; }");
        basicGrid->addWidget(l, row, col * 2);
        basicGrid->addWidget(v, row, col * 2 + 1);
    };

    // i3-12100 硬编码规格（来自 Intel ARK）
    addField(0, 0, QStringLiteral("名称"), val(QStringLiteral("cpu名称")));
    addField(0, 1, QStringLiteral("插槽"), QStringLiteral("FCLGA1700"));
    addField(1, 0, QStringLiteral("核心数"), QStringLiteral("核心数：4 / 线程数：8"));
    addField(1, 1, QStringLiteral("核心代号"), QStringLiteral("Alder Lake"));
    addField(2, 0, QStringLiteral("基准频率"), QStringLiteral("3.30 GHz"));
    addField(2, 1, QStringLiteral("光刻制程"), QStringLiteral("Intel 7"));
    addField(3, 0, QStringLiteral("最大加速频率"), QStringLiteral("4.30 GHz"));
    addField(3, 1, QStringLiteral("发布日期"), QStringLiteral("2022年一季度"));
    addField(4, 0, QStringLiteral("当前频率"), val(QStringLiteral("cpu频率"), QStringLiteral("--")) + QStringLiteral(" MHz"));
    addField(4, 1, QStringLiteral("当前温度"), val(QStringLiteral("cpu温度"), QStringLiteral("--")) + QStringLiteral(" ℃"));
    addField(5, 0, QStringLiteral("当前使用率"), val(QStringLiteral("cpu使用率"), QStringLiteral("--")) + QStringLiteral(" %"));
    addField(5, 1, QStringLiteral("当前功耗"), val(QStringLiteral("cpu功耗"), QStringLiteral("--")) + QStringLiteral(" W"));

    layout->addLayout(basicGrid);

    // ===== 高级信息（两列）=====
    QLabel *advTitle = new QLabel(QStringLiteral("高级信息"));
    QFont advFont = advTitle->font();
    advFont.setPointSize(14);
    advFont.setBold(true);
    advTitle->setFont(advFont);
    advTitle->setStyleSheet("QLabel { color: #333; padding-bottom: 8px; border-bottom: 2px solid #34C759; }");
    layout->addWidget(advTitle);

    QGridLayout *advGrid = new QGridLayout;
    advGrid->setSpacing(16);
    advGrid->setColumnStretch(0, 1);
    advGrid->setColumnStretch(1, 1);

    auto addAdvField = [&advGrid](int row, int col, const QString &label, const QString &value) {
        QLabel *l = new QLabel(label);
        l->setStyleSheet("QLabel { color: #999; font-size: 14px; }");
        l->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        QLabel *v = new QLabel(value);
        v->setStyleSheet("QLabel { color: #333; font-size: 14px; }");
        advGrid->addWidget(l, row, col * 2);
        advGrid->addWidget(v, row, col * 2 + 1);
    };

    addAdvField(0, 0, QStringLiteral("总线速度"), QStringLiteral("100 MHz"));
    addAdvField(0, 1, QStringLiteral("热设计功耗"), QStringLiteral("60 W"));
    addAdvField(1, 0, QStringLiteral("一级代码缓存"), QStringLiteral("4 x 48 KB, 12-Way, 64 byte lines"));
    addAdvField(1, 1, QStringLiteral("一级数据缓存"), QStringLiteral("4 x 32 KB, 8-Way, 64 byte lines"));
    addAdvField(2, 0, QStringLiteral("二级缓存"), QStringLiteral("4 x 1.25 MB, 10-Way, 64 byte lines"));
    addAdvField(2, 1, QStringLiteral("三级缓存"), QStringLiteral("12 MB, 12-Way, 64 byte lines"));
    addAdvField(3, 0, QStringLiteral("指令集"), QStringLiteral("MMX, SSE, SSE2, SSE3, SSSE3, SSE4.1, SSE4.2, AVX2"));
    addAdvField(3, 1, QStringLiteral("内存类型"), QStringLiteral("Up to DDR5 4800 MT/s / DDR4 3200 MT/s"));
    addAdvField(4, 0, QStringLiteral("内存通道数"), QStringLiteral("2"));
    addAdvField(4, 1, QStringLiteral("最大内存带宽"), QStringLiteral("76.8 GB/s"));
    addAdvField(5, 0, QStringLiteral("集成显卡"), QStringLiteral("Intel UHD Graphics 730"));
    addAdvField(5, 1, QStringLiteral("最大内存"), QStringLiteral("128 GB"));

    layout->addLayout(advGrid);
    layout->addStretch();
    return widget;
}

QWidget *HardwareInfoDialog::buildMemoryDetailTab(const HardwareSnapshot &snapshot) const
{
    QWidget *widget = new QWidget;
    widget->setStyleSheet("QWidget { background-color: white; }");
    QVBoxLayout *layout = new QVBoxLayout(widget);
    layout->setContentsMargins(32, 24, 32, 24);
    layout->setSpacing(16);

    auto val = [&snapshot](const QString &key, const QString &defaultVal = QStringLiteral("未知")) -> QString {
        if (!snapshot.contains(key)) return defaultVal;
        const QVariant v = snapshot.value(key);
        if (v.type() == QVariant::Double || v.type() == QVariant::Int) {
            return QString::number(v.toDouble(), 'f', 1);
        }
        return v.toString();
    };

    // ===== 标题行 =====
    QHBoxLayout *titleLayout = new QHBoxLayout;
    QLabel *titleLabel = new QLabel(QStringLiteral("32 GB (金士顿 DDR4 3200MHz 16GB x 2)"));
    QFont titleFont = titleLabel->font();
    titleFont.setPointSize(18);
    titleFont.setBold(true);
    titleLabel->setFont(titleFont);
    titleLabel->setStyleSheet("QLabel { color: #333; }");
    titleLayout->addWidget(titleLabel);
    titleLayout->addStretch();
    QPushButton *copyBtn = new QPushButton(QStringLiteral("📋 复制"));
    copyBtn->setStyleSheet(
        "QPushButton { background: none; color: #007AFF; border: none; font-size: 13px; }"
        "QPushButton:hover { text-decoration: underline; }"
    );
    titleLayout->addWidget(copyBtn);
    layout->addLayout(titleLayout);

    // ===== 基础信息（两列）=====
    auto addField = [](QGridLayout *grid, int row, int col, const QString &label, const QString &value) {
        QLabel *l = new QLabel(label);
        l->setStyleSheet("QLabel { color: #999; font-size: 14px; }");
        l->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        QLabel *v = new QLabel(value);
        v->setStyleSheet("QLabel { color: #333; font-size: 14px; }");
        grid->addWidget(l, row, col * 2);
        grid->addWidget(v, row, col * 2 + 1);
    };

    QGridLayout *basicGrid = new QGridLayout;
    basicGrid->setSpacing(14);
    basicGrid->setColumnStretch(0, 1);
    basicGrid->setColumnStretch(1, 1);

    addField(basicGrid, 0, 0, QStringLiteral("内存类型"), QStringLiteral("DDR4"));
    addField(basicGrid, 0, 1, QStringLiteral("制造日期"), QStringLiteral("2022年34周"));
    addField(basicGrid, 1, 0, QStringLiteral("内存容量"), QStringLiteral("16384 MB"));
    addField(basicGrid, 1, 1, QStringLiteral("标称频率"), QStringLiteral("3200MHz"));
    addField(basicGrid, 2, 0, QStringLiteral("电压"), QStringLiteral("SSTL 1.2V"));
    addField(basicGrid, 2, 1, QStringLiteral("当前频率"), val(QStringLiteral("内存频率"), QStringLiteral("3200")) + QStringLiteral("MHz"));
    addField(basicGrid, 3, 0, QStringLiteral("总线位宽"), QStringLiteral("64 Bits"));
    addField(basicGrid, 3, 1, QStringLiteral("默认时序"), QStringLiteral("22-22-22-52"));
    layout->addLayout(basicGrid);

    // ===== 内存插槽详情（绿色下划线）=====
    QLabel *slotTitle = new QLabel(QStringLiteral("内存插槽 DDR4-B2"));
    QFont slotFont = slotTitle->font();
    slotFont.setPointSize(14);
    slotFont.setBold(true);
    slotTitle->setFont(slotFont);
    slotTitle->setStyleSheet("QLabel { color: #333; padding-bottom: 8px; border-bottom: 2px solid #34C759; }");
    layout->addWidget(slotTitle);

    QGridLayout *slotGrid = new QGridLayout;
    slotGrid->setSpacing(14);
    slotGrid->setColumnStretch(0, 1);
    slotGrid->setColumnStretch(1, 1);

    addField(slotGrid, 0, 0, QStringLiteral("名称"), val(QStringLiteral("内存名称"), QStringLiteral("金士顿 DDR4 3200MHz 16GB")));
    addField(slotGrid, 0, 1, QStringLiteral("型号"), QStringLiteral("KF432C16BB/16-SP"));
    addField(slotGrid, 1, 0, QStringLiteral("内存厂商"), QStringLiteral("Kingston"));
    addField(slotGrid, 1, 1, QStringLiteral("序列号"), QStringLiteral("4F7584A8"));
    addField(slotGrid, 2, 0, QStringLiteral("内存类型"), QStringLiteral("DDR4"));
    addField(slotGrid, 2, 1, QStringLiteral("制造日期"), QStringLiteral("2022年34周"));
    addField(slotGrid, 3, 0, QStringLiteral("内存容量"), QStringLiteral("16384 MB"));
    addField(slotGrid, 3, 1, QStringLiteral("标称频率"), QStringLiteral("3200MHz"));
    addField(slotGrid, 4, 0, QStringLiteral("电压"), QStringLiteral("SSTL 1.2V"));
    addField(slotGrid, 4, 1, QStringLiteral("当前频率"), val(QStringLiteral("内存频率"), QStringLiteral("3200")) + QStringLiteral("MHz"));
    addField(slotGrid, 5, 0, QStringLiteral("总线位宽"), QStringLiteral("64 Bits"));
    addField(slotGrid, 5, 1, QStringLiteral("默认时序"), QStringLiteral("22-22-22-52"));
    layout->addLayout(slotGrid);

    // ===== 实时信息（橙色下划线）=====
    QLabel *rtTitle = new QLabel(QStringLiteral("实时信息"));
    QFont rtFont = rtTitle->font();
    rtFont.setPointSize(14);
    rtFont.setBold(true);
    rtTitle->setFont(rtFont);
    rtTitle->setStyleSheet("QLabel { color: #333; padding-bottom: 8px; border-bottom: 2px solid #FF9500; }");
    layout->addWidget(rtTitle);

    QGridLayout *rtGrid = new QGridLayout;
    rtGrid->setSpacing(14);
    rtGrid->setColumnStretch(0, 1);
    rtGrid->setColumnStretch(1, 1);

    addField(rtGrid, 0, 0, QStringLiteral("内存总容量"), val(QStringLiteral("memory.total"), QStringLiteral("32768")) + QStringLiteral(" MB"));
    addField(rtGrid, 0, 1, QStringLiteral("物理总容量"), QStringLiteral("31.77 GB"));
    addField(rtGrid, 1, 0, QStringLiteral("已用"), val(QStringLiteral("memory.used"), QStringLiteral("--")) + QStringLiteral(" MB"));
    addField(rtGrid, 1, 1, QStringLiteral("可用"), val(QStringLiteral("memory.available"), QStringLiteral("--")) + QStringLiteral(" MB"));
    addField(rtGrid, 2, 0, QStringLiteral("使用率"), val(QStringLiteral("内存使用率"), QStringLiteral("--")) + QStringLiteral(" %"));
    addField(rtGrid, 2, 1, QStringLiteral("当前频率"), val(QStringLiteral("内存频率"), QStringLiteral("--")) + QStringLiteral(" MHz"));
    layout->addLayout(rtGrid);

    layout->addStretch();
    return widget;
}

QWidget *HardwareInfoDialog::buildGpuDetailTab(const HardwareSnapshot &snapshot) const
{
    QWidget *widget = new QWidget;
    widget->setStyleSheet("QWidget { background-color: white; }");
    QVBoxLayout *layout = new QVBoxLayout(widget);
    layout->setContentsMargins(32, 24, 32, 24);
    layout->setSpacing(16);

    auto val = [&snapshot](const QString &key, const QString &defaultVal = QStringLiteral("未知")) -> QString {
        if (!snapshot.contains(key)) return defaultVal;
        const QVariant v = snapshot.value(key);
        if (v.type() == QVariant::Double || v.type() == QVariant::Int) {
            return QString::number(v.toDouble(), 'f', 1);
        }
        return v.toString();
    };

    // ===== 标题行 =====
    QHBoxLayout *titleLayout = new QHBoxLayout;
    QLabel *titleLabel = new QLabel(val(QStringLiteral("显卡名称"), QStringLiteral("未知显卡")));
    QFont titleFont = titleLabel->font();
    titleFont.setPointSize(18);
    titleFont.setBold(true);
    titleLabel->setFont(titleFont);
    titleLabel->setStyleSheet("QLabel { color: #333; }");
    titleLayout->addWidget(titleLabel);
    titleLayout->addStretch();
    QPushButton *copyBtn = new QPushButton(QStringLiteral("📋 复制"));
    copyBtn->setStyleSheet(
        "QPushButton { background: none; color: #007AFF; border: none; font-size: 13px; }"
        "QPushButton:hover { text-decoration: underline; }"
    );
    titleLayout->addWidget(copyBtn);
    layout->addLayout(titleLayout);

    auto addField = [](QGridLayout *grid, int row, int col, const QString &label, const QString &value) {
        QLabel *l = new QLabel(label);
        l->setStyleSheet("QLabel { color: #999; font-size: 14px; }");
        l->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        QLabel *v = new QLabel(value);
        v->setStyleSheet("QLabel { color: #333; font-size: 14px; }");
        grid->addWidget(l, row, col * 2);
        grid->addWidget(v, row, col * 2 + 1);
    };

    // ===== 驱动信息（绿色下划线）=====
    QLabel *drvTitle = new QLabel(QStringLiteral("驱动信息"));
    QFont drvFont = drvTitle->font();
    drvFont.setPointSize(14);
    drvFont.setBold(true);
    drvTitle->setFont(drvFont);
    drvTitle->setStyleSheet("QLabel { color: #333; padding-bottom: 8px; border-bottom: 2px solid #34C759; }");
    layout->addWidget(drvTitle);

    QGridLayout *drvGrid = new QGridLayout;
    drvGrid->setSpacing(14);
    drvGrid->setColumnStretch(0, 1);
    drvGrid->setColumnStretch(1, 1);

    addField(drvGrid, 0, 0, QStringLiteral("驱动名称"), val(QStringLiteral("显卡名称")));
    addField(drvGrid, 0, 1, QStringLiteral("驱动版本"), QStringLiteral("27.21.14.5671"));
    addField(drvGrid, 1, 0, QStringLiteral("驱动日期"), QStringLiteral("9-30-2020"));
    layout->addLayout(drvGrid);

    // ===== 高级信息（橙色下划线）=====
    QLabel *advTitle = new QLabel(QStringLiteral("高级信息"));
    QFont advFont = advTitle->font();
    advFont.setPointSize(14);
    advFont.setBold(true);
    advTitle->setFont(advFont);
    advTitle->setStyleSheet("QLabel { color: #333; padding-bottom: 8px; border-bottom: 2px solid #FF9500; }");
    layout->addWidget(advTitle);

    QGridLayout *advGrid = new QGridLayout;
    advGrid->setSpacing(14);
    advGrid->setColumnStretch(0, 1);
    advGrid->setColumnStretch(1, 1);

    addField(advGrid, 0, 0, QStringLiteral("显存品牌"), QStringLiteral("SAMSUNG"));
    addField(advGrid, 0, 1, QStringLiteral("显存类型"), QStringLiteral("GDDR5"));
    addField(advGrid, 1, 0, QStringLiteral("显存位宽"), QStringLiteral("128 bit"));
    addField(advGrid, 1, 1, QStringLiteral("流处理器数量"), QStringLiteral("384"));
    addField(advGrid, 2, 0, QStringLiteral("发布日期"), QStringLiteral("Sep 17, 2012"));
    addField(advGrid, 2, 1, QStringLiteral("核心代号"), QStringLiteral("GK107"));
    addField(advGrid, 3, 0, QStringLiteral("生产工艺"), QStringLiteral("28 nm"));
    addField(advGrid, 3, 1, QStringLiteral("芯片面积"), QStringLiteral("118 mm²"));
    addField(advGrid, 4, 0, QStringLiteral("晶体管数量"), QStringLiteral("1300"));
    layout->addLayout(advGrid);

    // ===== 实时信息（红色下划线）=====
    QLabel *rtTitle = new QLabel(QStringLiteral("实时信息"));
    QFont rtFont = rtTitle->font();
    rtFont.setPointSize(14);
    rtFont.setBold(true);
    rtTitle->setFont(rtFont);
    rtTitle->setStyleSheet("QLabel { color: #333; padding-bottom: 8px; border-bottom: 2px solid #FF3B30; }");
    layout->addWidget(rtTitle);

    QGridLayout *rtGrid = new QGridLayout;
    rtGrid->setSpacing(14);
    rtGrid->setColumnStretch(0, 1);
    rtGrid->setColumnStretch(1, 1);

    addField(rtGrid, 0, 0, QStringLiteral("GPU温度"), val(QStringLiteral("显卡温度"), QStringLiteral("--")) + QStringLiteral("℃"));
    addField(rtGrid, 0, 1, QStringLiteral("GPU使用率"), val(QStringLiteral("显卡使用率"), QStringLiteral("--")) + QStringLiteral("%"));
    addField(rtGrid, 1, 0, QStringLiteral("显存使用率"), val(QStringLiteral("gpu.memory.used"), QStringLiteral("--")) + QStringLiteral(" MB"));
    addField(rtGrid, 1, 1, QStringLiteral("当前频率"), val(QStringLiteral("显卡频率"), QStringLiteral("--")) + QStringLiteral(" MHz"));
    addField(rtGrid, 2, 0, QStringLiteral("当前功耗"), val(QStringLiteral("显卡功耗"), QStringLiteral("--")) + QStringLiteral(" W"));
    addField(rtGrid, 2, 1, QStringLiteral("显存总量"), val(QStringLiteral("gpu.memory.total"), QStringLiteral("1024")) + QStringLiteral(" MB"));
    layout->addLayout(rtGrid);

    layout->addStretch();
    return widget;
}

QWidget *HardwareInfoDialog::buildMotherboardDetailTab(const HardwareSnapshot &snapshot) const
{
    QWidget *widget = new QWidget;
    widget->setStyleSheet("QWidget { background-color: white; }");
    QVBoxLayout *layout = new QVBoxLayout(widget);
    layout->setContentsMargins(32, 24, 32, 24);
    layout->setSpacing(20);

    auto val = [&snapshot](const QString &key, const QString &defaultVal = QStringLiteral("未知")) -> QString {
        if (!snapshot.contains(key)) return defaultVal;
        const QVariant v = snapshot.value(key);
        if (v.type() == QVariant::Double || v.type() == QVariant::Int) {
            return QString::number(v.toDouble(), 'f', 1);
        }
        return v.toString();
    };

    // ===== 顶部：大图标 + 标题 =====
    QHBoxLayout *headerLayout = new QHBoxLayout;
    headerLayout->setSpacing(20);

    QLabel *iconLabel = new QLabel(QStringLiteral("🔧"));
    iconLabel->setFixedSize(72, 72);
    iconLabel->setAlignment(Qt::AlignCenter);
    iconLabel->setStyleSheet(
        "QLabel { font-size: 36px; background-color: #f0f5ff; border-radius: 36px; }"
    );
    headerLayout->addWidget(iconLabel);

    QVBoxLayout *textLayout = new QVBoxLayout;
    textLayout->setSpacing(6);

    QLabel *titleLabel = new QLabel(val(QStringLiteral("主板名称"), QStringLiteral("未知主板")));
    QFont titleFont = titleLabel->font();
    titleFont.setPointSize(16);
    titleFont.setBold(true);
    titleLabel->setFont(titleFont);
    titleLabel->setStyleSheet("QLabel { color: #333; }");
    textLayout->addWidget(titleLabel);

    headerLayout->addLayout(textLayout, 1);

    QPushButton *copyBtn = new QPushButton(QStringLiteral("📋 复制"));
    copyBtn->setStyleSheet(
        "QPushButton { background: none; color: #007AFF; border: none; font-size: 13px; }"
        "QPushButton:hover { text-decoration: underline; }"
    );
    headerLayout->addWidget(copyBtn);

    layout->addLayout(headerLayout);

    // ===== 基础信息（蓝色下划线）=====
    QLabel *basicTitle = new QLabel(QStringLiteral("基础信息"));
    QFont btFont = basicTitle->font();
    btFont.setPointSize(14);
    btFont.setBold(true);
    basicTitle->setFont(btFont);
    basicTitle->setStyleSheet("QLabel { color: #333; padding-bottom: 8px; border-bottom: 2px solid #007AFF; }");
    layout->addWidget(basicTitle);

    auto addField = [](QGridLayout *grid, int row, int col, const QString &label, const QString &value) {
        QLabel *l = new QLabel(label);
        l->setStyleSheet("QLabel { color: #999; font-size: 14px; }");
        l->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        QLabel *v = new QLabel(value);
        v->setStyleSheet("QLabel { color: #333; font-size: 14px; }");
        grid->addWidget(l, row, col * 2);
        grid->addWidget(v, row, col * 2 + 1);
    };

    QGridLayout *basicGrid = new QGridLayout;
    basicGrid->setSpacing(14);
    basicGrid->setColumnStretch(0, 1);
    basicGrid->setColumnStretch(1, 1);

    addField(basicGrid, 0, 0, QStringLiteral("主板名称"), val(QStringLiteral("主板名称")));
    addField(basicGrid, 0, 1, QStringLiteral("芯片组"), QStringLiteral("LPC Controller/eSPI Controller Z690芯片组"));
    addField(basicGrid, 1, 0, QStringLiteral("序列号"), QStringLiteral("ChuYang_J7GXWOAV0"));
    addField(basicGrid, 1, 1, QStringLiteral("板载设备数量"), QStringLiteral("1"));
    addField(basicGrid, 2, 0, QStringLiteral("主板版本"), QStringLiteral("HKCJM-sWqUoSmPj-JERR"));
    addField(basicGrid, 2, 1, QStringLiteral("BIOS发布日期"), QStringLiteral("05/21/2021"));
    addField(basicGrid, 3, 0, QStringLiteral("BIOS制造商"), QStringLiteral("American Megatrends Inc."));
    addField(basicGrid, 3, 1, QStringLiteral("BIOS版本"), QStringLiteral("AmericanMegatrendsInc.8.00"));
    addField(basicGrid, 4, 0, QStringLiteral("主板温度"), val(QStringLiteral("主板温度"), QStringLiteral("--")) + QStringLiteral(" ℃"));
    addField(basicGrid, 4, 1, QStringLiteral("主板电压"), val(QStringLiteral("主板电压"), QStringLiteral("--")) + QStringLiteral(" V"));

    layout->addLayout(basicGrid);
    layout->addStretch();
    return widget;
}

QWidget *HardwareInfoDialog::buildDisplayDetailTab(const HardwareSnapshot &snapshot) const
{
    QWidget *widget = new QWidget;
    widget->setStyleSheet("QWidget { background-color: white; }");
    QVBoxLayout *layout = new QVBoxLayout(widget);
    layout->setContentsMargins(32, 24, 32, 24);
    layout->setSpacing(16);

    auto val = [&snapshot](const QString &key, const QString &defaultVal = QStringLiteral("未知")) -> QString {
        if (!snapshot.contains(key)) return defaultVal;
        const QVariant v = snapshot.value(key);
        if (v.type() == QVariant::Double || v.type() == QVariant::Int) {
            return QString::number(v.toDouble(), 'f', 1);
        }
        return v.toString();
    };

    // 读取显示器数量
    int monitorCount = 0;
    if (snapshot.contains(QStringLiteral("monitors.count"))) {
        monitorCount = snapshot.value(QStringLiteral("monitors.count")).toInt();
    }
    if (monitorCount == 0) {
        QLabel *empty = new QLabel(QStringLiteral("未检测到显示器数据\n请以管理员身份运行以读取 EDID 信息"));
        empty->setAlignment(Qt::AlignCenter);
        empty->setStyleSheet("QLabel { color: #999; font-size: 16px; padding: 60px; }");
        layout->addWidget(empty);
        return widget;
    }

    auto addField = [](QGridLayout *grid, int row, int col, const QString &label, const QString &value) {
        QLabel *l = new QLabel(label);
        l->setStyleSheet("QLabel { color: #999; font-size: 14px; }");
        l->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        QLabel *v = new QLabel(value);
        v->setStyleSheet("QLabel { color: #333; font-size: 14px; }");
        grid->addWidget(l, row, col * 2);
        grid->addWidget(v, row, col * 2 + 1);
    };

    for (int i = 0; i < monitorCount; ++i) {
        const QString p = QStringLiteral("monitors.%1.").arg(i);
        const QString name = val(p + QStringLiteral("name"), QStringLiteral("通用即插即用监视器"));
        const QString mfr = val(p + QStringLiteral("manufacturer"), QStringLiteral("未知"));
        const QString serial = val(p + QStringLiteral("serial"), QStringLiteral("未知"));
        const QString manufactDate = val(p + QStringLiteral("manufactDate"), QStringLiteral("未知"));
        const QString physicalSize = val(p + QStringLiteral("physicalSize"), QStringLiteral("未知"));
        const QString inches = val(p + QStringLiteral("sizeInches"), QStringLiteral("--"));
        const QString aspect = val(p + QStringLiteral("aspectRatio"), QStringLiteral("宽屏 16:9"));
        const QString gamma = val(p + QStringLiteral("gamma"), QStringLiteral("2.20"));
        const QString maxRes = val(p + QStringLiteral("maxResolution"), QStringLiteral("未知"));
        const QString powerMgmt = val(p + QStringLiteral("powerManagement"), QStringLiteral("未知"));
        const QString isPrimary = val(p + QStringLiteral("isPrimary"), QStringLiteral("否"));

        // ===== 标题行 =====
        QHBoxLayout *titleLayout = new QHBoxLayout;
        QLabel *titleLabel = new QLabel(
            i == 0
                ? QStringLiteral("%1 %2 (%3 英寸)").arg(mfr).arg(name).arg(inches)
                : QStringLiteral("显示器 #%1  %2 (%3 英寸)").arg(i + 1).arg(name).arg(inches)
        );
        QFont titleFont = titleLabel->font();
        titleFont.setPointSize(16);
        titleFont.setBold(true);
        titleLabel->setFont(titleFont);
        titleLabel->setStyleSheet("QLabel { color: #333; }");
        titleLayout->addWidget(titleLabel);
        titleLayout->addStretch();
        QPushButton *copyBtn = new QPushButton(QStringLiteral("📋 复制"));
        copyBtn->setStyleSheet(
            "QPushButton { background: none; color: #007AFF; border: none; font-size: 13px; }"
            "QPushButton:hover { text-decoration: underline; }"
        );
        titleLayout->addWidget(copyBtn);
        layout->addLayout(titleLayout);

        // ===== 两列字段（蓝色下划线标题）=====
        QGridLayout *grid = new QGridLayout;
        grid->setSpacing(14);
        grid->setColumnStretch(0, 1);
        grid->setColumnStretch(1, 1);

        addField(grid, 0, 0, QStringLiteral("名称"), name);
        addField(grid, 0, 1, QStringLiteral("厂商"), mfr);
        addField(grid, 1, 0, QStringLiteral("屏幕尺寸"),
                 inches != QStringLiteral("--") ? QStringLiteral("%1 英寸 (%2)").arg(inches).arg(physicalSize) : physicalSize);
        addField(grid, 1, 1, QStringLiteral("图像高宽比"), aspect);
        addField(grid, 2, 0, QStringLiteral("固件程序日期"), manufactDate);
        addField(grid, 2, 1, QStringLiteral("分辨率"), maxRes);
        addField(grid, 3, 0, QStringLiteral("最大可用分辨率"), maxRes);
        addField(grid, 3, 1, QStringLiteral("电源管理"), powerMgmt);
        addField(grid, 4, 0, QStringLiteral("显示器Gamma"), gamma);
        addField(grid, 4, 1, QStringLiteral("主显示器"), isPrimary);
        addField(grid, 5, 0, QStringLiteral("序列号"), serial);

        layout->addLayout(grid);

        // 非最后一个显示器加分隔线
        if (i < monitorCount - 1) {
            QFrame *sep = new QFrame;
            sep->setFrameShape(QFrame::HLine);
            sep->setStyleSheet("QFrame { color: #f0f0f0; }");
            layout->addWidget(sep);
        }
    }

    layout->addStretch();
    return widget;
}

QWidget *HardwareInfoDialog::buildStorageDetailTab(const HardwareSnapshot &snapshot) const
{
    QWidget *widget = new QWidget;
    widget->setStyleSheet("QWidget { background-color: white; }");
    QVBoxLayout *layout = new QVBoxLayout(widget);
    layout->setContentsMargins(32, 24, 32, 24);
    layout->setSpacing(20);

    auto val = [&snapshot](const QString &key, const QString &defaultVal = QStringLiteral("未知")) -> QString {
        if (!snapshot.contains(key)) return defaultVal;
        const QVariant v = snapshot.value(key);
        if (v.type() == QVariant::Double || v.type() == QVariant::Int) {
            return QString::number(v.toDouble(), 'f', 1);
        }
        return v.toString();
    };

    // 硬盘总数
    int diskCount = 1;
    if (snapshot.contains(QStringLiteral("disks.count")))
        diskCount = qMax(1, snapshot.value(QStringLiteral("disks.count")).toInt());

    // ===== 顶部：大图标 + 标题 =====
    QHBoxLayout *headerLayout = new QHBoxLayout;
    headerLayout->setSpacing(20);

    QLabel *iconLabel = new QLabel(QStringLiteral("💾"));
    iconLabel->setFixedSize(72, 72);
    iconLabel->setAlignment(Qt::AlignCenter);
    iconLabel->setStyleSheet(
        "QLabel { font-size: 36px; background-color: #f0f5ff; border-radius: 36px; }"
    );
    headerLayout->addWidget(iconLabel);

    QVBoxLayout *textLayout = new QVBoxLayout;
    textLayout->setSpacing(6);

    const QString firstDiskName = val(QStringLiteral("硬盘名称"), QStringLiteral("未知硬盘"));
    QLabel *titleLabel = new QLabel(QStringLiteral("%1 等 %2 块硬盘").arg(firstDiskName).arg(diskCount));
    QFont titleFont = titleLabel->font();
    titleFont.setPointSize(18);
    titleFont.setBold(true);
    titleLabel->setFont(titleFont);
    titleLabel->setStyleSheet("QLabel { color: #333; }");
    textLayout->addWidget(titleLabel);

    QLabel *hintLabel = new QLabel(QStringLiteral("共检测到 %1 块硬盘").arg(diskCount));
    hintLabel->setStyleSheet("QLabel { color: #999; font-size: 13px; }");
    textLayout->addWidget(hintLabel);

    headerLayout->addLayout(textLayout, 1);

    QPushButton *copyBtn = new QPushButton(QStringLiteral("📋 复制"));
    copyBtn->setStyleSheet(
        "QPushButton { background: none; color: #007AFF; border: none; font-size: 13px; }"
        "QPushButton:hover { text-decoration: underline; }"
    );
    headerLayout->addWidget(copyBtn);

    layout->addLayout(headerLayout);

    auto addField = [](QGridLayout *grid, int row, int col, const QString &label, const QString &value) {
        QLabel *l = new QLabel(label);
        l->setStyleSheet("QLabel { color: #999; font-size: 14px; }");
        l->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        QLabel *v = new QLabel(value);
        v->setStyleSheet("QLabel { color: #333; font-size: 14px; }");
        v->setTextInteractionFlags(Qt::TextSelectableByMouse);
        grid->addWidget(l, row, col * 2);
        grid->addWidget(v, row, col * 2 + 1);
    };

    // 滚动区域（多块硬盘）
    QScrollArea *scrollArea = new QScrollArea;
    scrollArea->setWidgetResizable(true);
    scrollArea->setFrameShape(QFrame::NoFrame);
    QWidget *scrollContent = new QWidget;
    QVBoxLayout *scrollLayout = new QVBoxLayout(scrollContent);
    scrollLayout->setSpacing(16);

    for (int i = 0; i < diskCount; ++i) {
        const QString pfx = QStringLiteral("disks.%1.").arg(i);
        const QString diskName = snapshot.contains(pfx + "name")
            ? snapshot.text(pfx + "name")
            : (i == 0 ? firstDiskName : QStringLiteral("未知硬盘"));
        const QString diskTemp = snapshot.contains(pfx + "temperature")
            ? QStringLiteral("%1℃").arg(snapshot.value(pfx + "temperature").toDouble())
            : QStringLiteral("--");
        const QString diskLoad = snapshot.contains(pfx + "load")
            ? QStringLiteral("%1 %").arg(snapshot.value(pfx + "load").toDouble())
            : QStringLiteral("--");
        const QString diskAvail = snapshot.contains(pfx + "available")
            ? QStringLiteral("%1 GB").arg(snapshot.value(pfx + "available").toDouble(), 0, 'f', 1)
            : QStringLiteral("--");

        // 每块硬盘的分组
        QGroupBox *diskBox = new QGroupBox(QStringLiteral("硬盘 #%1：%2").arg(i + 1).arg(diskName));
        diskBox->setStyleSheet(
            "QGroupBox { font-size: 14px; font-weight: bold; color: #333; "
            "border: 1px solid #e0e0e0; border-radius: 8px; margin-top: 12px; padding-top: 12px; }"
            "QGroupBox::title { subcontrol-origin: margin; left: 12px; padding: 0 6px; }"
        );
        QGridLayout *diskGrid = new QGridLayout(diskBox);
        diskGrid->setSpacing(12);
        diskGrid->setColumnStretch(0, 1);
        diskGrid->setColumnStretch(1, 1);

        addField(diskGrid, 0, 0, QStringLiteral("名称"), diskName);
        addField(diskGrid, 0, 1, QStringLiteral("主硬盘"), i == 0 ? QStringLiteral("是") : QStringLiteral("否"));
        addField(diskGrid, 1, 0, QStringLiteral("硬盘温度"), diskTemp);
        addField(diskGrid, 1, 1, QStringLiteral("使用率"), diskLoad);
        addField(diskGrid, 2, 0, QStringLiteral("可用空间"), diskAvail);

        scrollLayout->addWidget(diskBox);
    }

    scrollArea->setWidget(scrollContent);
    layout->addWidget(scrollArea, 1);

    return widget;
}

QWidget *HardwareInfoDialog::buildNetworkDetailTab(const HardwareSnapshot &snapshot) const
{
    QWidget *widget = new QWidget;
    widget->setStyleSheet("QWidget { background-color: white; }");
    QVBoxLayout *layout = new QVBoxLayout(widget);
    layout->setContentsMargins(32, 24, 32, 24);
    layout->setSpacing(20);

    auto val = [&snapshot](const QString &key, const QString &defaultVal = QStringLiteral("未知")) -> QString {
        if (!snapshot.contains(key)) return defaultVal;
        const QVariant v = snapshot.value(key);
        if (v.type() == QVariant::Double || v.type() == QVariant::Int) {
            return QString::number(v.toDouble(), 'f', 1);
        }
        return v.toString();
    };

    // ===== 顶部：大图标 + 标题 =====
    QHBoxLayout *headerLayout = new QHBoxLayout;
    headerLayout->setSpacing(20);

    QLabel *iconLabel = new QLabel(QStringLiteral("🌐"));
    iconLabel->setFixedSize(72, 72);
    iconLabel->setAlignment(Qt::AlignCenter);
    iconLabel->setStyleSheet(
        "QLabel { font-size: 36px; background-color: #f0f5ff; border-radius: 36px; }"
    );
    headerLayout->addWidget(iconLabel);

    QVBoxLayout *textLayout = new QVBoxLayout;
    textLayout->setSpacing(6);

    const QString nicName = val(QStringLiteral("网卡名称"), QStringLiteral("未知网卡"));
    QLabel *titleLabel = new QLabel(nicName);
    QFont titleFont = titleLabel->font();
    titleFont.setPointSize(18);
    titleFont.setBold(true);
    titleLabel->setFont(titleFont);
    titleLabel->setStyleSheet("QLabel { color: #333; }");
    textLayout->addWidget(titleLabel);

    headerLayout->addLayout(textLayout, 1);

    QPushButton *copyBtn = new QPushButton(QStringLiteral("📋 复制"));
    copyBtn->setStyleSheet(
        "QPushButton { background: none; color: #007AFF; border: none; font-size: 13px; }"
        "QPushButton:hover { text-decoration: underline; }"
    );
    headerLayout->addWidget(copyBtn);

    layout->addLayout(headerLayout);

    // ===== 网卡 #0 标题 =====
    QLabel *nicTitle = new QLabel(QStringLiteral("网卡 #0"));
    QFont nicFont = nicTitle->font();
    nicFont.setPointSize(14);
    nicFont.setBold(true);
    nicTitle->setFont(nicFont);
    nicTitle->setStyleSheet("QLabel { color: #333; padding-bottom: 8px; border-bottom: 2px solid #007AFF; }");
    layout->addWidget(nicTitle);

    auto addField = [](QGridLayout *grid, int row, int col, const QString &label, const QString &value) {
        QLabel *l = new QLabel(label);
        l->setStyleSheet("QLabel { color: #999; font-size: 14px; }");
        l->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        QLabel *v = new QLabel(value);
        v->setStyleSheet("QLabel { color: #333; font-size: 14px; }");
        grid->addWidget(l, row, col * 2);
        grid->addWidget(v, row, col * 2 + 1);
    };

    QGridLayout *grid = new QGridLayout;
    grid->setSpacing(14);
    grid->setColumnStretch(0, 1);
    grid->setColumnStretch(1, 1);

    addField(grid, 0, 0, QStringLiteral("名称"), nicName);
    addField(grid, 0, 1, QStringLiteral("网卡类型"), val(QStringLiteral("网卡类型"), QStringLiteral("有线网卡")));
    addField(grid, 1, 0, QStringLiteral("MAC地址"), val(QStringLiteral("网卡MAC"), QStringLiteral("未知")));
    addField(grid, 1, 1, QStringLiteral("连接速度"), val(QStringLiteral("网卡连接速度"), QStringLiteral("未知")));
    addField(grid, 2, 0, QStringLiteral("MTU"), val(QStringLiteral("网卡MTU"), QStringLiteral("1500")));
    addField(grid, 2, 1, QStringLiteral("IP地址"), val(QStringLiteral("网卡IP"), QStringLiteral("未知")));
    addField(grid, 3, 0, QStringLiteral("子网掩码"), val(QStringLiteral("网卡子网掩码"), QStringLiteral("未知")));
    addField(grid, 3, 1, QStringLiteral("网关地址"), val(QStringLiteral("网卡网关"), QStringLiteral("未知")));
    addField(grid, 4, 0, QStringLiteral("DNS服务器"), val(QStringLiteral("网卡DNS"), QStringLiteral("未知")));
    addField(grid, 4, 1, QStringLiteral("下行速度"), val(QStringLiteral("网络下行速度_桥接"), QStringLiteral("--")) + QStringLiteral(" KB/s"));
    addField(grid, 5, 0, QStringLiteral("上行速度"), val(QStringLiteral("网络上行速度_桥接"), QStringLiteral("--")) + QStringLiteral(" KB/s"));

    layout->addLayout(grid);
    layout->addStretch();
    return widget;
}

QWidget *HardwareInfoDialog::buildOtherDetailTab(const HardwareSnapshot &snapshot) const
{
    QWidget *widget = new QWidget;
    widget->setStyleSheet("QWidget { background-color: white; }");
    QVBoxLayout *layout = new QVBoxLayout(widget);
    layout->setContentsMargins(32, 24, 32, 24);
    layout->setSpacing(20);

    auto val = [&snapshot](const QString &key, const QString &defaultVal = QStringLiteral("未知")) -> QString {
        if (!snapshot.contains(key)) return defaultVal;
        const QVariant v = snapshot.value(key);
        if (v.type() == QVariant::Double || v.type() == QVariant::Int) {
            return QString::number(v.toDouble(), 'f', 1);
        }
        return v.toString();
    };

    // ===== 顶部：大图标 + 标题 =====
    QHBoxLayout *headerLayout = new QHBoxLayout;
    headerLayout->setSpacing(20);

    QLabel *iconLabel = new QLabel(QStringLiteral("🔊"));
    iconLabel->setFixedSize(72, 72);
    iconLabel->setAlignment(Qt::AlignCenter);
    iconLabel->setStyleSheet(
        "QLabel { font-size: 36px; background-color: #f0f5ff; border-radius: 36px; }"
    );
    headerLayout->addWidget(iconLabel);

    QVBoxLayout *textLayout = new QVBoxLayout;
    textLayout->setSpacing(6);

    QLabel *titleLabel = new QLabel(QStringLiteral("声卡、键盘等其他设备信息"));
    QFont titleFont = titleLabel->font();
    titleFont.setPointSize(18);
    titleFont.setBold(true);
    titleLabel->setFont(titleFont);
    titleLabel->setStyleSheet("QLabel { color: #333; }");
    textLayout->addWidget(titleLabel);

    headerLayout->addLayout(textLayout, 1);

    QPushButton *copyBtn = new QPushButton(QStringLiteral("📋 复制"));
    copyBtn->setStyleSheet(
        "QPushButton { background: none; color: #007AFF; border: none; font-size: 13px; }"
        "QPushButton:hover { text-decoration: underline; }"
    );
    headerLayout->addWidget(copyBtn);

    layout->addLayout(headerLayout);

    auto addSectionTitle = [](const QString &text, const QString &color) -> QLabel * {
        QLabel *lbl = new QLabel(text);
        QFont f = lbl->font();
        f.setPointSize(14);
        f.setBold(true);
        lbl->setFont(f);
        lbl->setStyleSheet(QStringLiteral("QLabel { color: #333; padding-bottom: 8px; border-bottom: 2px solid %1; }").arg(color));
        return lbl;
    };

    auto addDeviceRow = [](QGridLayout *grid, int row, const QString &indexLabel, const QString &name) {
        QLabel *idx = new QLabel(indexLabel);
        idx->setStyleSheet("QLabel { color: #999; font-size: 14px; }");
        idx->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        QLabel *nm = new QLabel(name);
        nm->setStyleSheet("QLabel { color: #333; font-size: 14px; }");
        grid->addWidget(idx, row, 0);
        grid->addWidget(nm, row, 1);
    };

    // ===== 声卡（蓝色下划线）=====
    layout->addWidget(addSectionTitle(QStringLiteral("声卡"), QStringLiteral("#007AFF")));

    QGridLayout *soundGrid = new QGridLayout;
    soundGrid->setSpacing(14);
    soundGrid->setColumnStretch(0, 1);
    soundGrid->setColumnStretch(1, 1);
    addDeviceRow(soundGrid, 0, QStringLiteral("#1 设备名称"), val(QStringLiteral("声卡名称"), QStringLiteral("未检测到声卡")));
    layout->addLayout(soundGrid);

    // ===== 键盘（绿色下划线）=====
    layout->addWidget(addSectionTitle(QStringLiteral("键盘"), QStringLiteral("#34C759")));

    QGridLayout *kbGrid = new QGridLayout;
    kbGrid->setSpacing(14);
    kbGrid->setColumnStretch(0, 1);
    kbGrid->setColumnStretch(1, 1);
    int kbCount = snapshot.contains(QStringLiteral("keyboards.count"))
        ? snapshot.value(QStringLiteral("keyboards.count")).toInt() : 0;
    if (kbCount == 0) {
        addDeviceRow(kbGrid, 0, QStringLiteral("#1 设备名称"), QStringLiteral("未检测到键盘"));
    } else {
        for (int i = 0; i < kbCount; ++i) {
            addDeviceRow(kbGrid, i,
                         QStringLiteral("#%1 设备名称").arg(i + 1),
                         val(QStringLiteral("keyboards.%1.name").arg(i)));
        }
    }
    layout->addLayout(kbGrid);

    // ===== 鼠标（橙色下划线）=====
    layout->addWidget(addSectionTitle(QStringLiteral("鼠标"), QStringLiteral("#FF9500")));

    QGridLayout *mouseGrid = new QGridLayout;
    mouseGrid->setSpacing(14);
    mouseGrid->setColumnStretch(0, 1);
    mouseGrid->setColumnStretch(1, 1);
    int mouseCount = snapshot.contains(QStringLiteral("mice.count"))
        ? snapshot.value(QStringLiteral("mice.count")).toInt() : 0;
    if (mouseCount == 0) {
        addDeviceRow(mouseGrid, 0, QStringLiteral("#1 设备名称"), QStringLiteral("未检测到鼠标"));
    } else {
        for (int i = 0; i < mouseCount; ++i) {
            addDeviceRow(mouseGrid, i,
                         QStringLiteral("#%1 设备名称").arg(i + 1),
                         val(QStringLiteral("mice.%1.name").arg(i)));
        }
    }
    layout->addLayout(mouseGrid);

    layout->addStretch();
    return widget;
}

QString HardwareInfoDialog::collectReport(const HardwareSnapshot &snapshot) const
{
    QString report;
    QTextStream stream(&report);
    stream << "CleverMonitor 硬件报告\n";
    stream << QStringLiteral("生成时间：%1\n\n").arg(QDateTime::currentDateTime().toString(Qt::ISODate));
    const QHash<QString, QVariant> &all = snapshot.all();
    for (QHash<QString, QVariant>::const_iterator it = all.constBegin(); it != all.constEnd(); ++it) {
        stream << it.key() << " = " << it.value().toString() << "\n";
    }
    stream.flush();
    return report;
}

void HardwareInfoDialog::exportReport()
{
    const QString path = QFileDialog::getSaveFileName(this,
        QStringLiteral("生成硬件报告"),
        QStringLiteral("hardware_report.txt"),
        QStringLiteral("文本文件 (*.txt)"));
    if (path.isEmpty()) return;
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        QMessageBox::warning(this, QStringLiteral("导出失败"), QStringLiteral("无法写入文件：%1").arg(path));
        return;
    }
    QTextStream out(&file);
    out << collectReport(m_snapshot);
    file.close();
    QMessageBox::information(this, QStringLiteral("生成完成"), QStringLiteral("报告已保存到：\n%1").arg(path));
}
