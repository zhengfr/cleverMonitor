#include "EditorDialog.h"

#include <QCheckBox>
#include <QColorDialog>
#include <QComboBox>
#include <QCompleter>
#include <QDialogButtonBox>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFontDatabase>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QScrollArea>
#include <QSpinBox>
#include <QTabWidget>
#include <QUuid>
#include <QVBoxLayout>

#include "EditorScene.h"

namespace {
QSpinBox *spin(int minimum, int maximum, QWidget *parent)
{
    QSpinBox *box = new QSpinBox(parent);
    box->setRange(minimum, maximum);
    return box;
}
}

EditorDialog::EditorDialog(TemplateDocument *document, QWidget *parent)
    : QDialog(parent), m_document(document), m_original(*document), m_updating(false)
{
    setWindowTitle(QStringLiteral("组件编辑器 - %1").arg(document->name));
    resize(1180, 760);
    QHBoxLayout *rootLayout = new QHBoxLayout(this);

    QWidget *left = new QWidget(this);
    QVBoxLayout *leftLayout = new QVBoxLayout(left);
    QPushButton *backgroundButton = new QPushButton(QStringLiteral("更换背景图"), left);
    m_view = new EditorView(left);
    m_scene = new EditorScene(m_document, m_view);
    m_view->setScene(m_scene);
    leftLayout->addWidget(backgroundButton);
    leftLayout->addWidget(m_view, 1);
    rootLayout->addWidget(left, 1);

    QScrollArea *scroll = new QScrollArea(this);
    scroll->setWidgetResizable(true);
    scroll->setMinimumWidth(380);
    scroll->setMaximumWidth(440);
    QWidget *panel = new QWidget(scroll);
    QVBoxLayout *panelLayout = new QVBoxLayout(panel);
    scroll->setWidget(panel);
    rootLayout->addWidget(scroll);

    QGroupBox *componentsBox = new QGroupBox(QStringLiteral("组件与层级"), panel);
    QVBoxLayout *componentsLayout = new QVBoxLayout(componentsBox);
    m_componentList = new QListWidget(componentsBox);
    m_componentList->setMaximumHeight(150);
    componentsLayout->addWidget(m_componentList);
    m_newType = new QComboBox(componentsBox);
    m_newType->addItem(QStringLiteral("文字组件"), static_cast<int>(Component::Text));
    m_newType->addItem(QStringLiteral("图片组件"), static_cast<int>(Component::Image));
    m_newType->addItem(QStringLiteral("形状组件"), static_cast<int>(Component::Shape));
    m_newType->addItem(QStringLiteral("条形组件"), static_cast<int>(Component::Bar));
    m_newType->addItem(QStringLiteral("数据组件"), static_cast<int>(Component::Data));
    m_newType->addItem(QStringLiteral("动画组件"), static_cast<int>(Component::Anim));
    componentsLayout->addWidget(m_newType);
    QHBoxLayout *componentButtons = new QHBoxLayout();
    QPushButton *addButton = new QPushButton(QStringLiteral("添加"), componentsBox);
    QPushButton *deleteButton = new QPushButton(QStringLiteral("删除"), componentsBox);
    QPushButton *upButton = new QPushButton(QStringLiteral("上移"), componentsBox);
    QPushButton *downButton = new QPushButton(QStringLiteral("下移"), componentsBox);
    componentButtons->addWidget(addButton);
    componentButtons->addWidget(deleteButton);
    componentButtons->addWidget(upButton);
    componentButtons->addWidget(downButton);
    componentsLayout->addLayout(componentButtons);
    panelLayout->addWidget(componentsBox);

    QGroupBox *geometryBox = new QGroupBox(QStringLiteral("位置与尺寸"), panel);
    QFormLayout *geometry = new QFormLayout(geometryBox);
    m_x = spin(-4096, 8192, geometryBox);
    m_y = spin(-4096, 8192, geometryBox);
    m_width = spin(0, 8192, geometryBox);
    m_height = spin(0, 8192, geometryBox);
    geometry->addRow(QStringLiteral("X"), m_x);
    geometry->addRow(QStringLiteral("Y / 文字基线"), m_y);
    geometry->addRow(QStringLiteral("宽度 / 直线终点X"), m_width);
    geometry->addRow(QStringLiteral("高度 / 直线终点Y"), m_height);
    panelLayout->addWidget(geometryBox);

    QTabWidget *tabs = new QTabWidget(panel);
    QWidget *contentTab = new QWidget(tabs);
    QFormLayout *contentForm = new QFormLayout(contentTab);
    m_content = new QLineEdit(contentTab);
    contentForm->addRow(QStringLiteral("固定文字"), m_content);
    m_dataName = new QComboBox(contentTab);
    const QStringList dataKeys = QStringList()
        << QStringLiteral("cpu名称") << QStringLiteral("cpu温度") << QStringLiteral("cpu使用率")
        << QStringLiteral("cpu频率") << QStringLiteral("cpu功耗") << QStringLiteral("显卡名称")
        << QStringLiteral("显卡温度") << QStringLiteral("显卡使用率") << QStringLiteral("显卡频率")
        << QStringLiteral("显卡功耗") << QStringLiteral("显卡风扇转速") << QStringLiteral("游戏帧率")
        << QStringLiteral("内存名称") << QStringLiteral("内存使用率") << QStringLiteral("内存频率")
        << QStringLiteral("网络上行速度") << QStringLiteral("网络下行速度") << QStringLiteral("年")
        << QStringLiteral("月") << QStringLiteral("日") << QStringLiteral("时")
        << QStringLiteral("分") << QStringLiteral("秒") << QStringLiteral("星期")
        << QStringLiteral("城市温度") << QStringLiteral("城市湿度") << QStringLiteral("地区温度")
        << QStringLiteral("地区湿度") << QStringLiteral("城市名称") << QStringLiteral("空气指数")
        << QStringLiteral("天气情况");
    for (int i = 0; i < dataKeys.size(); ++i) m_dataName->addItem(dataKeys.at(i), dataKeys.at(i));
    contentForm->addRow(QStringLiteral("数据键"), m_dataName);
    m_unit = new QCheckBox(QStringLiteral("显示单位"), contentTab);
    contentForm->addRow(m_unit);
    QHBoxLayout *resourceRow = new QHBoxLayout();
    m_resource = new QLineEdit(contentTab);
    QPushButton *browseImageButton = new QPushButton(QStringLiteral("选择图片"), contentTab);
    resourceRow->addWidget(m_resource, 1);
    resourceRow->addWidget(browseImageButton);
    contentForm->addRow(QStringLiteral("图片资源"), resourceRow);
    m_stretch = new QCheckBox(QStringLiteral("拉伸到组件尺寸"), contentTab);
    contentForm->addRow(m_stretch);
    m_frames = new QListWidget(contentTab);
    m_frames->setMaximumHeight(110);
    contentForm->addRow(QStringLiteral("动画帧"), m_frames);
    QHBoxLayout *frameButtons = new QHBoxLayout();
    QPushButton *addFramesButton = new QPushButton(QStringLiteral("添加帧"), contentTab);
    QPushButton *removeFrameButton = new QPushButton(QStringLiteral("移除帧"), contentTab);
    frameButtons->addWidget(addFramesButton);
    frameButtons->addWidget(removeFrameButton);
    contentForm->addRow(frameButtons);
    m_interval = spin(0, 65535, contentTab);
    m_interval->setSuffix(QStringLiteral(" ms"));
    contentForm->addRow(QStringLiteral("动画间隔"), m_interval);
    tabs->addTab(contentTab, QStringLiteral("内容"));

    QWidget *styleTab = new QWidget(tabs);
    QFormLayout *styleForm = new QFormLayout(styleTab);
    m_fontName = new QComboBox(styleTab);
    m_fontName->setEditable(true);
    m_fontName->setInsertPolicy(QComboBox::NoInsert);
    m_fontName->setMaxVisibleItems(20);
    const QStringList fontFamilies = QFontDatabase().families();
    m_fontName->addItems(fontFamilies);
    if (QLineEdit *fontEdit = m_fontName->lineEdit())
        fontEdit->setPlaceholderText(QStringLiteral("输入以搜索字体"));
    QCompleter *fontCompleter = new QCompleter(fontFamilies, m_fontName);
    fontCompleter->setCaseSensitivity(Qt::CaseInsensitive);
    fontCompleter->setFilterMode(Qt::MatchContains);
    fontCompleter->setCompletionMode(QCompleter::PopupCompletion);
    m_fontName->setCompleter(fontCompleter);
    styleForm->addRow(QStringLiteral("字体名"), m_fontName);
    m_fontSize = spin(16, 512, styleTab);
    styleForm->addRow(QStringLiteral("字号"), m_fontSize);
    m_alignment = new QComboBox(styleTab);
    m_alignment->addItem(QStringLiteral("左对齐"), QStringLiteral("left"));
    m_alignment->addItem(QStringLiteral("居中"), QStringLiteral("center"));
    m_alignment->addItem(QStringLiteral("右对齐"), QStringLiteral("right"));
    styleForm->addRow(QStringLiteral("对齐"), m_alignment);
    m_color = new QPushButton(styleTab);
    styleForm->addRow(QStringLiteral("填充颜色"), m_color);
    m_strokeColorButton = new QPushButton(styleTab);
    styleForm->addRow(QStringLiteral("描边颜色"), m_strokeColorButton);
    m_stroke = new QCheckBox(QStringLiteral("文字描边"), styleTab);
    styleForm->addRow(m_stroke);
    m_shape = new QComboBox(styleTab);
    m_shape->addItem(QStringLiteral("直线"), QStringLiteral("line"));
    m_shape->addItem(QStringLiteral("空心矩形"), QStringLiteral("strokeRect"));
    m_shape->addItem(QStringLiteral("实心矩形"), QStringLiteral("fillRect"));
    m_shape->addItem(QStringLiteral("空心椭圆"), QStringLiteral("strokeOval"));
    m_shape->addItem(QStringLiteral("实心椭圆"), QStringLiteral("fillOval"));
    styleForm->addRow(QStringLiteral("形状"), m_shape);
    m_direction = new QComboBox(styleTab);
    m_direction->addItem(QStringLiteral("水平"), QStringLiteral("horizontal"));
    m_direction->addItem(QStringLiteral("垂直"), QStringLiteral("vertical"));
    styleForm->addRow(QStringLiteral("条形方向"), m_direction);
    m_style = new QComboBox(styleTab);
    m_style->addItem(QStringLiteral("样式一"), QStringLiteral("style1"));
    m_style->addItem(QStringLiteral("样式二"), QStringLiteral("style2"));
    styleForm->addRow(QStringLiteral("条形样式"), m_style);
    m_arc = spin(0, 1024, styleTab);
    styleForm->addRow(QStringLiteral("圆角"), m_arc);
    m_lineWidth = spin(1, 100, styleTab);
    styleForm->addRow(QStringLiteral("线宽"), m_lineWidth);
    m_borderWidth = spin(0, 100, styleTab);
    styleForm->addRow(QStringLiteral("条形边框"), m_borderWidth);
    m_borderColorButton = new QPushButton(styleTab);
    styleForm->addRow(QStringLiteral("边框颜色"), m_borderColorButton);
    tabs->addTab(styleTab, QStringLiteral("样式"));
    panelLayout->addWidget(tabs, 1);

    QDialogButtonBox *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, panel);
    buttons->button(QDialogButtonBox::Ok)->setText(QStringLiteral("应用并关闭"));
    buttons->button(QDialogButtonBox::Cancel)->setText(QStringLiteral("取消修改"));
    panelLayout->addWidget(buttons);

    connect(backgroundButton, &QPushButton::clicked, this, &EditorDialog::chooseBackground);
    connect(addButton, &QPushButton::clicked, this, &EditorDialog::addComponent);
    connect(deleteButton, &QPushButton::clicked, this, &EditorDialog::deleteComponent);
    connect(upButton, &QPushButton::clicked, this, &EditorDialog::moveLayerUp);
    connect(downButton, &QPushButton::clicked, this, &EditorDialog::moveLayerDown);
    connect(m_componentList, &QListWidget::currentRowChanged, this, [this](int row) {
        if (row >= 0) selectComponent(m_componentList->item(row)->data(Qt::UserRole).toString());
    });
    connect(m_scene, &EditorScene::componentSelected, this, &EditorDialog::selectComponent);
    connect(m_scene, &EditorScene::componentMoved, this, &EditorDialog::componentMoved);
    connect(browseImageButton, &QPushButton::clicked, this, &EditorDialog::browseImage);
    connect(addFramesButton, &QPushButton::clicked, this, &EditorDialog::addAnimationFrames);
    connect(removeFrameButton, &QPushButton::clicked, this, &EditorDialog::removeAnimationFrame);
    connect(m_color, &QPushButton::clicked, this, &EditorDialog::chooseColor);
    connect(m_strokeColorButton, &QPushButton::clicked, this, &EditorDialog::chooseStrokeColor);
    connect(m_borderColorButton, &QPushButton::clicked, this, &EditorDialog::chooseBorderColor);

    const QList<QSpinBox *> spins = QList<QSpinBox *>()
        << m_x << m_y << m_width << m_height << m_fontSize << m_arc << m_lineWidth << m_borderWidth << m_interval;
    for (int i = 0; i < spins.size(); ++i)
        connect(spins.at(i), static_cast<void (QSpinBox::*)(int)>(&QSpinBox::valueChanged), this, &EditorDialog::applyProperties);
    const QList<QLineEdit *> edits = QList<QLineEdit *>() << m_content << m_resource;
    for (int i = 0; i < edits.size(); ++i)
        connect(edits.at(i), &QLineEdit::textChanged, this, &EditorDialog::applyProperties);
    connect(m_fontName, &QComboBox::currentTextChanged, this, &EditorDialog::applyProperties);
    const QList<QComboBox *> combos = QList<QComboBox *>() << m_dataName << m_alignment << m_shape << m_direction << m_style;
    for (int i = 0; i < combos.size(); ++i)
        connect(combos.at(i), static_cast<void (QComboBox::*)(int)>(&QComboBox::currentIndexChanged), this, &EditorDialog::applyProperties);
    const QList<QCheckBox *> checks = QList<QCheckBox *>() << m_unit << m_stroke << m_stretch;
    for (int i = 0; i < checks.size(); ++i)
        connect(checks.at(i), &QCheckBox::toggled, this, &EditorDialog::applyProperties);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, [this]() {
        *m_document = m_original;
        reject();
    });
    rebuild();
}

QString EditorDialog::selectedId() const
{
    return m_componentList->currentItem() ? m_componentList->currentItem()->data(Qt::UserRole).toString() : QString();
}

Component *EditorDialog::selectedComponent()
{
    const QString id = selectedId();
    for (int i = 0; i < m_document->components.size(); ++i)
        if (m_document->components[i].id == id) return &m_document->components[i];
    return 0;
}

void EditorDialog::rebuild(const QString &requestedId)
{
    QString id = requestedId;
    if (id.isEmpty()) id = selectedId();
    m_updating = true;
    m_componentList->clear();
    for (int i = 0; i < m_document->components.size(); ++i) {
        const Component &c = m_document->components.at(i);
        QListWidgetItem *item = new QListWidgetItem(QStringLiteral("%1 [%2]").arg(c.typeName()).arg(c.name.isEmpty() ? c.content : c.name));
        item->setData(Qt::UserRole, c.id);
        m_componentList->addItem(item);
    }
    if (id.isEmpty() && m_document->components.size() > 0) id = m_document->components.last().id;
    m_scene->rebuild(id);
    m_updating = false;
    if (!id.isEmpty()) {
        for (int i = 0; i < m_componentList->count(); ++i) {
            if (m_componentList->item(i)->data(Qt::UserRole).toString() == id) {
                m_componentList->setCurrentRow(i);
                break;
            }
        }
    }
    populateProperties();
    m_view->fitScreen();
}

void EditorDialog::selectComponent(const QString &id)
{
    if (id.isEmpty() || m_updating) return;
    for (int i = 0; i < m_componentList->count(); ++i) {
        if (m_componentList->item(i)->data(Qt::UserRole).toString() == id) {
            if (m_componentList->currentRow() != i) m_componentList->setCurrentRow(i);
            break;
        }
    }
    ComponentItem *item = m_scene->item(id);
    if (item) {
        m_scene->clearSelection();
        item->setSelected(true);
    }
    populateProperties();
}

void EditorDialog::populateProperties()
{
    m_updating = true;
    Component *c = selectedComponent();
    const QList<QWidget *> widgets = QList<QWidget *>()
        << m_x << m_y << m_width << m_height << m_content << m_dataName << m_alignment << m_fontName
        << m_fontSize << m_unit << m_stroke << m_stretch << m_shape << m_direction << m_style
        << m_arc << m_lineWidth << m_borderWidth << m_interval << m_resource << m_frames
        << m_color << m_strokeColorButton << m_borderColorButton;
    for (int i = 0; i < widgets.size(); ++i) widgets.at(i)->setEnabled(c != 0);
    if (c) {
        m_x->setValue(c->x); m_y->setValue(c->y); m_width->setValue(c->width); m_height->setValue(c->height);
        m_content->setText(c->content);
        const int dataIndex = m_dataName->findData(c->name);
        m_dataName->setCurrentIndex(dataIndex >= 0 ? dataIndex : 0);
        m_fontName->setCurrentText(c->fontName); m_fontSize->setValue(qMax(16, c->fontSize));
        m_alignment->setCurrentIndex(qMax(0, m_alignment->findData(c->alignment)));
        m_unit->setChecked(c->unit); m_stroke->setChecked(c->stroke); m_stretch->setChecked(c->stretch);
        m_shape->setCurrentIndex(qMax(0, m_shape->findData(c->shapeType)));
        m_direction->setCurrentIndex(qMax(0, m_direction->findData(c->direction)));
        m_style->setCurrentIndex(qMax(0, m_style->findData(c->style)));
        m_arc->setValue(c->arc); m_lineWidth->setValue(c->lineWidth); m_borderWidth->setValue(c->borderWidth);
        m_interval->setValue(c->interval); m_resource->setText(c->resource);
        m_frames->clear(); m_frames->addItems(c->frames);
        m_color->setText(c->color.name(QColor::HexArgb)); m_color->setStyleSheet(QStringLiteral("background:%1").arg(c->color.name()));
        m_strokeColorButton->setText(c->strokeColor.name(QColor::HexArgb));
        m_borderColorButton->setText(c->borderColor.name(QColor::HexArgb));
        const bool text = c->type == Component::Text || c->type == Component::Data;
        m_content->setEnabled(c->type == Component::Text);
        m_dataName->setEnabled(c->type == Component::Data || c->type == Component::Bar);
        m_fontName->setEnabled(text); m_fontSize->setEnabled(text); m_alignment->setEnabled(text);
        m_unit->setEnabled(c->type == Component::Data); m_stroke->setEnabled(c->type == Component::Text);
        m_resource->setEnabled(c->type == Component::Image); m_stretch->setEnabled(c->type == Component::Image);
        m_frames->setEnabled(c->type == Component::Anim); m_interval->setEnabled(c->type == Component::Anim);
        m_shape->setEnabled(c->type == Component::Shape); m_direction->setEnabled(c->type == Component::Bar);
        m_style->setEnabled(c->type == Component::Bar); m_borderWidth->setEnabled(c->type == Component::Bar);
        m_borderColorButton->setEnabled(c->type == Component::Bar);
    }
    m_updating = false;
}

void EditorDialog::addComponent()
{
    Component c;
    c.id = QUuid::createUuid().toString();
    c.type = static_cast<Component::Type>(m_newType->currentData().toInt());
    c.x = 20; c.y = c.type == Component::Text || c.type == Component::Data ? 50 : 20;
    c.z = m_document->components.size();
    c.content = QStringLiteral("文本");
    c.name = QStringLiteral("cpu使用率");
    if (c.type == Component::Image || c.type == Component::Anim) { c.width = 100; c.height = 100; }
    if (c.type == Component::Bar) { c.width = 180; c.height = 18; c.arc = 5; c.borderColor = QColor(60, 80, 95); }
    m_document->components.append(c);
    rebuild(c.id);
}

void EditorDialog::deleteComponent()
{
    for (int i = 0; i < m_document->components.size(); ++i) {
        if (m_document->components.at(i).id == selectedId()) {
            m_document->components.removeAt(i);
            break;
        }
    }
    rebuild();
}

void EditorDialog::moveLayerUp() { moveLayer(1); }
void EditorDialog::moveLayerDown() { moveLayer(-1); }

void EditorDialog::moveLayer(int delta)
{
    const QString id = selectedId();
    for (int i = 0; i < m_document->components.size(); ++i) {
        if (m_document->components.at(i).id != id) continue;
        const int target = i + delta;
        if (target < 0 || target >= m_document->components.size()) return;
        m_document->components.swap(i, target);
        for (int n = 0; n < m_document->components.size(); ++n) m_document->components[n].z = n;
        rebuild(id);
        return;
    }
}

void EditorDialog::applyProperties()
{
    if (m_updating) return;
    Component *c = selectedComponent();
    if (!c) return;
    c->x = m_x->value(); c->y = m_y->value(); c->width = m_width->value(); c->height = m_height->value();
    c->content = m_content->text(); c->name = m_dataName->currentData().toString();
    c->fontName = m_fontName->currentText(); c->fontSize = m_fontSize->value(); c->alignment = m_alignment->currentData().toString();
    c->unit = m_unit->isChecked(); c->stroke = m_stroke->isChecked(); c->stretch = m_stretch->isChecked();
    c->shapeType = m_shape->currentData().toString(); c->direction = m_direction->currentData().toString();
    c->style = m_style->currentData().toString(); c->arc = m_arc->value(); c->lineWidth = m_lineWidth->value();
    c->borderWidth = m_borderWidth->value(); c->interval = m_interval->value(); c->resource = m_resource->text();
    m_scene->rebuild(c->id);
}

void EditorDialog::componentMoved(const QString &id, int x, int y)
{
    for (int i = 0; i < m_document->components.size(); ++i) {
        if (m_document->components.at(i).id == id) {
            m_document->components[i].x = x;
            m_document->components[i].y = y;
            break;
        }
    }
    if (id == selectedId()) populateProperties();
}

QColor EditorDialog::editColor(const QColor &initial)
{
    return QColorDialog::getColor(initial, this, QStringLiteral("选择颜色"), QColorDialog::ShowAlphaChannel);
}

void EditorDialog::chooseColor()
{
    Component *c = selectedComponent(); if (!c) return;
    const QColor color = editColor(c->color); if (!color.isValid()) return;
    c->color = color; populateProperties(); m_scene->rebuild(c->id);
}
void EditorDialog::chooseStrokeColor()
{
    Component *c = selectedComponent(); if (!c) return;
    const QColor color = editColor(c->strokeColor); if (!color.isValid()) return;
    c->strokeColor = color; populateProperties(); m_scene->rebuild(c->id);
}
void EditorDialog::chooseBorderColor()
{
    Component *c = selectedComponent(); if (!c) return;
    const QColor color = editColor(c->borderColor); if (!color.isValid()) return;
    c->borderColor = color; populateProperties(); m_scene->rebuild(c->id);
}

QString EditorDialog::copyResource(const QString &source, const QString &folder)
{
    if (m_document->directory().isEmpty()) {
        QMessageBox::information(this, QStringLiteral("资源"), QStringLiteral("请先关闭编辑器并保存模板，再导入资源。"));
        return QString();
    }
    QDir root(m_document->directory());
    if (!root.mkpath(folder)) return QString();
    const QString fileName = QUuid::createUuid().toString().mid(1, 8) + QLatin1Char('_') + QFileInfo(source).fileName();
    const QString target = root.absoluteFilePath(folder + QLatin1Char('/') + fileName);
    if (!QFile::copy(source, target)) {
        QMessageBox::warning(this, QStringLiteral("资源"), QStringLiteral("资源复制失败。"));
        return QString();
    }
    return folder + QLatin1Char('/') + fileName;
}

void EditorDialog::browseImage()
{
    Component *c = selectedComponent(); if (!c || c->type != Component::Image) return;
    const QString source = QFileDialog::getOpenFileName(this, QStringLiteral("选择图片"), QString(),
        QStringLiteral("图片 (*.png *.jpg *.jpeg *.bmp *.gif)"));
    if (source.isEmpty()) return;
    const QString relative = copyResource(source, QStringLiteral("images"));
    if (relative.isEmpty()) return;
    QImage image(source);
    c->resource = relative;
    if (c->width <= 0) c->width = image.width();
    if (c->height <= 0) c->height = image.height();
    rebuild(c->id);
}

void EditorDialog::addAnimationFrames()
{
    Component *c = selectedComponent(); if (!c || c->type != Component::Anim) return;
    const QStringList sources = QFileDialog::getOpenFileNames(this, QStringLiteral("选择动画帧"), QString(),
        QStringLiteral("图片 (*.png *.jpg *.jpeg *.bmp)"));
    for (int i = 0; i < sources.size() && c->frames.size() < 255; ++i) {
        const QString relative = copyResource(sources.at(i), QStringLiteral("anim"));
        if (!relative.isEmpty()) c->frames.append(relative);
    }
    rebuild(c->id);
}

void EditorDialog::removeAnimationFrame()
{
    Component *c = selectedComponent(); if (!c || c->type != Component::Anim) return;
    const int row = m_frames->currentRow();
    if (row >= 0 && row < c->frames.size()) c->frames.removeAt(row);
    rebuild(c->id);
}

void EditorDialog::chooseBackground()
{
    const QString source = QFileDialog::getOpenFileName(this, QStringLiteral("选择背景图"), QString(),
        QStringLiteral("图片 (*.png *.jpg *.jpeg *.bmp)"));
    if (source.isEmpty()) return;
    const QImage image(source);
    if (image.isNull()) return;
    m_document->setBackground(image.scaled(m_document->width, m_document->height, Qt::IgnoreAspectRatio, Qt::SmoothTransformation));
    m_scene->rebuild(selectedId());
    m_view->fitScreen();
}
