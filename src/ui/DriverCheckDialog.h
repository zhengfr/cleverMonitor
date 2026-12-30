#ifndef DRIVERCHECKDIALOG_H
#define DRIVERCHECKDIALOG_H

#include <QDialog>

class QTableWidget;
class QPushButton;
class QLabel;
class QComboBox;

class DriverCheckDialog : public QDialog
{
    Q_OBJECT
public:
    explicit DriverCheckDialog(QWidget *parent = 0);

private slots:
    void refreshDevices();
    void filterChanged(int index);

private:
    QLabel *m_totalLabel;        // 顶部统计：总数/正常/异常
    QLabel *m_statusLabel;
    QComboBox *m_filterCombo;    // 筛选：全部/仅异常
    QTableWidget *m_table;
    QPushButton *m_refreshButton;
};

#endif
