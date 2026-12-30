#include "Theme.h"

#include <QApplication>
#include <QFont>
#include <QPalette>

namespace Theme {
void apply(QApplication &application)
{
    QPalette palette;
    palette.setColor(QPalette::Window, QColor(QStringLiteral("#0D1117")));
    palette.setColor(QPalette::WindowText, QColor(QStringLiteral("#E6EDF3")));
    palette.setColor(QPalette::Base, QColor(QStringLiteral("#111722")));
    palette.setColor(QPalette::AlternateBase, QColor(QStringLiteral("#171C26")));
    palette.setColor(QPalette::ToolTipBase, QColor(QStringLiteral("#171C26")));
    palette.setColor(QPalette::ToolTipText, QColor(QStringLiteral("#E6EDF3")));
    palette.setColor(QPalette::Text, QColor(QStringLiteral("#E6EDF3")));
    palette.setColor(QPalette::Button, QColor(QStringLiteral("#171C26")));
    palette.setColor(QPalette::ButtonText, QColor(QStringLiteral("#E6EDF3")));
    palette.setColor(QPalette::BrightText, QColor(QStringLiteral("#FFFFFF")));
    palette.setColor(QPalette::Link, QColor(QStringLiteral("#22D3EE")));
    palette.setColor(QPalette::Highlight, QColor(QStringLiteral("#164E63")));
    palette.setColor(QPalette::HighlightedText, QColor(QStringLiteral("#F0FDFF")));
    palette.setColor(QPalette::PlaceholderText, QColor(QStringLiteral("#718096")));
    palette.setColor(QPalette::Disabled, QPalette::WindowText, QColor(QStringLiteral("#596579")));
    palette.setColor(QPalette::Disabled, QPalette::Text, QColor(QStringLiteral("#596579")));
    palette.setColor(QPalette::Disabled, QPalette::ButtonText, QColor(QStringLiteral("#596579")));
    application.setPalette(palette);

    QFont font = application.font();
    font.setFamily(QStringLiteral("Microsoft YaHei UI"));
    font.setPointSize(9);
    application.setFont(font);

    application.setStyleSheet(QStringLiteral(R"QSS(
QMainWindow, QDialog, QMessageBox, QInputDialog, QFileDialog {
    background: #0D1117;
    color: #E6EDF3;
}
QWidget#centralWorkspace, QStackedWidget, QStackedWidget > QWidget {
    background: #0D1117;
}
QWidget {
    color: #E6EDF3;
    selection-background-color: #164E63;
    selection-color: #F0FDFF;
}
QFrame#brandBar {
    background: qlineargradient(x1:0, y1:0, x2:1, y2:0,
        stop:0 #171C26, stop:0.58 #151B27, stop:1 #1B1830);
    border: 1px solid #2A3342;
    border-radius: 12px;
}
QLabel {
    background: transparent;
}
QLabel#brandTitle {
    color: #F3F8FF;
    font-family: "Segoe UI";
    font-size: 18px;
    font-weight: 700;
}
QLabel#brandSubtitle, QLabel#pageSubtitle, QLabel[secondary="true"], QLabel#sensorStatus {
    color: #8B98A9;
}
QLabel#brandSubtitle {
    font-family: "Segoe UI";
    font-size: 9px;
    font-weight: 600;
}
QLabel#pageTitle {
    color: #F4F8FC;
    font-size: 24px;
    font-weight: 700;
}
QLabel#pageSubtitle {
    font-size: 11px;
}
QLabel#sectionEyebrow {
    color: #22D3EE;
    font-family: "Segoe UI";
    font-size: 9px;
    font-weight: 700;
}
QLabel#deviceStatus {
    color: #9DE9F4;
    background: #10272E;
    border: 1px solid #1D5260;
    border-radius: 9px;
    padding: 5px 10px;
    font-size: 9px;
}
QToolButton#navButton {
    color: #9AA8B8;
    background: transparent;
    border: 1px solid transparent;
    border-radius: 7px;
    padding: 8px 13px;
    font-weight: 600;
}
QToolButton#navButton:hover {
    color: #E6FBFF;
    background: #1C2936;
    border-color: #2A4352;
}
QToolButton#navButton:checked {
    color: #CFFAFE;
    background: qlineargradient(x1:0, y1:0, x2:1, y2:1,
        stop:0 #164E63, stop:1 #31315C);
    border: 1px solid #2C8CA1;
}
QPushButton, QToolButton {
    min-height: 20px;
}
QPushButton {
    color: #D8E3EC;
    background: #1B2330;
    border: 1px solid #334155;
    border-radius: 6px;
    padding: 7px 13px;
    font-weight: 600;
}
QPushButton:hover {
    color: #F0FDFF;
    background: #243244;
    border-color: #4B647A;
}
QPushButton:pressed {
    background: #111A25;
    border-color: #22D3EE;
}
QPushButton:checked {
    color: #CFFAFE;
    background: #164E63;
    border-color: #22D3EE;
}
QPushButton:disabled {
    color: #596579;
    background: #131923;
    border-color: #242D3A;
}
QPushButton[accent="true"] {
    color: #071116;
    background: qlineargradient(x1:0, y1:0, x2:1, y2:0,
        stop:0 #22D3EE, stop:1 #67E8F9);
    border: 1px solid #67E8F9;
}
QPushButton[accent="true"]:hover {
    background: #A5F3FC;
    border-color: #CFFAFE;
}
QPushButton[danger="true"] {
    color: #FDA4AF;
    background: #2A1822;
    border-color: #6B2D42;
}
QPushButton[danger="true"]:hover {
    color: #FFE4E6;
    background: #3B1B2A;
    border-color: #BE526F;
}
QGroupBox {
    color: #E6EDF3;
    background: #171C26;
    border: 1px solid #2A3342;
    border-radius: 10px;
    margin-top: 14px;
    padding: 15px 12px 12px 12px;
    font-size: 11px;
    font-weight: 700;
}
QGroupBox::title {
    subcontrol-origin: margin;
    subcontrol-position: top left;
    left: 12px;
    padding: 0 6px;
    color: #C9D5E1;
    background: #171C26;
}
QLineEdit, QComboBox, QSpinBox, QDoubleSpinBox, QDateTimeEdit {
    color: #E6EDF3;
    background: #101722;
    border: 1px solid #303C4D;
    border-radius: 6px;
    padding: 6px 9px;
    min-height: 20px;
    selection-background-color: #155E75;
}
QLineEdit:hover, QComboBox:hover, QSpinBox:hover, QDoubleSpinBox:hover {
    border-color: #486176;
}
QLineEdit:focus, QComboBox:focus, QSpinBox:focus, QDoubleSpinBox:focus {
    border: 1px solid #22D3EE;
}
QLineEdit:disabled, QComboBox:disabled, QSpinBox:disabled {
    color: #596579;
    background: #121720;
    border-color: #242D3A;
}
QComboBox QAbstractItemView {
    color: #E6EDF3;
    background: #171C26;
    border: 1px solid #3A4B5E;
    selection-background-color: #164E63;
    selection-color: #F0FDFF;
    outline: none;
    padding: 4px;
}
QCheckBox, QRadioButton {
    color: #D8E3EC;
    background: transparent;
    spacing: 9px;
    min-height: 22px;
}
QCheckBox::indicator, QRadioButton::indicator {
    width: 15px;
    height: 15px;
    border: 1px solid #526175;
    background: #101722;
    border-radius: 4px;
}
QCheckBox::indicator:hover, QRadioButton::indicator:hover {
    border-color: #22D3EE;
}
QCheckBox::indicator:checked {
    background: #22D3EE;
    border-color: #67E8F9;
}
QRadioButton::indicator {
    border-radius: 8px;
}
QRadioButton::indicator:checked {
    background: #A78BFA;
    border: 4px solid #2E2750;
}
QTreeWidget, QTreeView, QTableWidget, QTableView, QListWidget, QListView, QTextEdit, QPlainTextEdit {
    color: #D8E3EC;
    background: #111722;
    alternate-background-color: #151D29;
    border: 1px solid #2A3342;
    border-radius: 8px;
    outline: none;
    gridline-color: #263244;
}
QTreeWidget::item, QTreeView::item, QListWidget::item {
    min-height: 26px;
    border-bottom: 1px solid #1D2734;
}
QTreeWidget::item:hover, QTreeView::item:hover, QListWidget::item:hover {
    background: #192635;
}
QTreeWidget::item:selected, QTreeView::item:selected, QListWidget::item:selected {
    color: #CFFAFE;
    background: #164E63;
}
QHeaderView::section {
    color: #9FB0C1;
    background: #1A2230;
    border: none;
    border-right: 1px solid #2A3342;
    border-bottom: 1px solid #354256;
    padding: 8px 10px;
    font-weight: 700;
}
QScrollArea {
    background: transparent;
    border: none;
}
QScrollArea > QWidget > QWidget {
    background: transparent;
}
QScrollBar:vertical {
    background: transparent;
    width: 10px;
    margin: 3px;
}
QScrollBar::handle:vertical {
    background: #354256;
    min-height: 30px;
    border-radius: 4px;
}
QScrollBar::handle:vertical:hover {
    background: #22A6BC;
}
QScrollBar:horizontal {
    background: transparent;
    height: 10px;
    margin: 3px;
}
QScrollBar::handle:horizontal {
    background: #354256;
    min-width: 30px;
    border-radius: 4px;
}
QScrollBar::handle:horizontal:hover {
    background: #22A6BC;
}
QScrollBar::add-line, QScrollBar::sub-line, QScrollBar::add-page, QScrollBar::sub-page {
    background: transparent;
    border: none;
    width: 0;
    height: 0;
}
QMenu {
    color: #E6EDF3;
    background: #171C26;
    border: 1px solid #354256;
    padding: 6px;
}
QMenu::item {
    padding: 7px 24px;
    border-radius: 4px;
}
QMenu::item:selected {
    color: #CFFAFE;
    background: #164E63;
}
QFrame#faqItem {
    background: #151C27;
    border: 1px solid #273345;
    border-radius: 8px;
}
QLabel#faqGroup {
    color: #A78BFA;
    font-size: 13px;
    font-weight: 700;
    padding-top: 6px;
}
QLabel#faqQuestion {
    color: #E6EDF3;
    font-size: 11px;
    font-weight: 700;
}
QLabel#faqAnswer {
    color: #9AA8B8;
}
QLabel#webUrl {
    color: #A5F3FC;
    background: #101722;
    border: 1px solid #303C4D;
    border-radius: 6px;
    padding: 8px;
}
QStatusBar {
    color: #8B98A9;
    background: #0D1117;
    border-top: 1px solid #202A38;
    padding: 3px 8px;
}
QStatusBar::item {
    border: none;
}
QTabWidget::pane {
    background: #171C26;
    border: 1px solid #2A3342;
    border-radius: 8px;
}
QTabBar::tab {
    color: #8B98A9;
    background: #121923;
    border: 1px solid #2A3342;
    padding: 8px 14px;
}
QTabBar::tab:selected {
    color: #CFFAFE;
    background: #164E63;
    border-color: #22A6BC;
}
QToolTip {
    color: #E6EDF3;
    background: #1B2431;
    border: 1px solid #3D5267;
    padding: 6px;
}
QSplitter::handle {
    background: #2A3342;
}
QSlider::groove:horizontal {
    height: 4px;
    background: #2A3342;
    border-radius: 2px;
}
QSlider::handle:horizontal {
    width: 14px;
    margin: -5px 0;
    background: #22D3EE;
    border-radius: 7px;
}
QGraphicsView {
    background: #111722;
    border: 1px solid #2A3342;
}
)QSS"));
}
}
