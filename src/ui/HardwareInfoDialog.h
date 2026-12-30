#ifndef HARDWAREINFODIALOG_H
#define HARDWAREINFODIALOG_H

#include <QDialog>

class HardwareSnapshot;
class QTabWidget;
class QPushButton;
class QLabel;
class QListWidget;

class HardwareInfoDialog : public QDialog
{
    Q_OBJECT
public:
    explicit HardwareInfoDialog(const HardwareSnapshot &snapshot, QWidget *parent = 0);

private slots:
    void exportReport();

private:
    QWidget *buildOverviewTab(const HardwareSnapshot &snapshot) const;
    QWidget *buildSimpleTab(const QString &title, const QStringList &rows) const;
    QWidget *buildCpuDetailTab(const HardwareSnapshot &snapshot) const;
    QWidget *buildMemoryDetailTab(const HardwareSnapshot &snapshot) const;
    QWidget *buildGpuDetailTab(const HardwareSnapshot &snapshot) const;
    QWidget *buildMotherboardDetailTab(const HardwareSnapshot &snapshot) const;
    QWidget *buildDisplayDetailTab(const HardwareSnapshot &snapshot) const;
    QWidget *buildStorageDetailTab(const HardwareSnapshot &snapshot) const;
    QWidget *buildNetworkDetailTab(const HardwareSnapshot &snapshot) const;
    QWidget *buildOtherDetailTab(const HardwareSnapshot &snapshot) const;
    QString collectReport(const HardwareSnapshot &snapshot) const;

    QTabWidget *m_tabs;
    const HardwareSnapshot &m_snapshot;
};

#endif
