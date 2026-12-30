#ifndef EDITORDIALOG_H
#define EDITORDIALOG_H

#include <QDialog>
#include "../core/TemplateDocument.h"

class QCheckBox;
class QComboBox;
class QDialogButtonBox;
class QLineEdit;
class QListWidget;
class QPushButton;
class QSpinBox;
class EditorScene;
class EditorView;

class EditorDialog : public QDialog
{
    Q_OBJECT
public:
    explicit EditorDialog(TemplateDocument *document, QWidget *parent = 0);

private slots:
    void rebuild(const QString &selectedId = QString());
    void selectComponent(const QString &id);
    void addComponent();
    void deleteComponent();
    void moveLayerUp();
    void moveLayerDown();
    void applyProperties();
    void componentMoved(const QString &id, int x, int y);
    void chooseColor();
    void chooseStrokeColor();
    void chooseBorderColor();
    void browseImage();
    void addAnimationFrames();
    void removeAnimationFrame();
    void chooseBackground();

private:
    Component *selectedComponent();
    QString selectedId() const;
    void populateProperties();
    void moveLayer(int delta);
    QString copyResource(const QString &source, const QString &folder);
    QColor editColor(const QColor &initial);

    TemplateDocument *m_document;
    TemplateDocument m_original;
    EditorScene *m_scene;
    EditorView *m_view;
    bool m_updating;

    QListWidget *m_componentList;
    QComboBox *m_newType;
    QSpinBox *m_x;
    QSpinBox *m_y;
    QSpinBox *m_width;
    QSpinBox *m_height;
    QLineEdit *m_content;
    QComboBox *m_dataName;
    QComboBox *m_alignment;
    QComboBox *m_fontName;
    QSpinBox *m_fontSize;
    QCheckBox *m_unit;
    QCheckBox *m_stroke;
    QCheckBox *m_stretch;
    QComboBox *m_shape;
    QComboBox *m_direction;
    QComboBox *m_style;
    QSpinBox *m_arc;
    QSpinBox *m_lineWidth;
    QSpinBox *m_borderWidth;
    QSpinBox *m_interval;
    QLineEdit *m_resource;
    QListWidget *m_frames;
    QPushButton *m_color;
    QPushButton *m_strokeColorButton;
    QPushButton *m_borderColorButton;
};
#endif
