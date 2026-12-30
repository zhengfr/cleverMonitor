#ifndef TEMPLATEMARKETDIALOG_H
#define TEMPLATEMARKETDIALOG_H

#include <QDialog>

class AppSettings;
class QComboBox;
class QLabel;
class QLineEdit;
class QNetworkAccessManager;
class QPushButton;
class QTableWidget;
class ScreenPreview;

class TemplateMarketDialog : public QDialog
{
    Q_OBJECT
public:
    explicit TemplateMarketDialog(AppSettings *settings, QWidget *parent = 0);

private slots:
    void refreshList();
    void loadPreview();
    void downloadSelected();
    void uploadTemplate();

private:
    QString baseUrl() const;
    void setStatus(const QString &text);
    void applyFilters();
    void rebuildResolutionFilter(const QStringList &resolutions);

    AppSettings *m_settings;
    QLineEdit *m_server;
    QLineEdit *m_search;
    QComboBox *m_resolutionFilter;
    QTableWidget *m_table;
    ScreenPreview *m_preview;
    QLabel *m_previewStatus;
    QLabel *m_status;
    QPushButton *m_downloadButton;
    QPushButton *m_uploadButton;
    QNetworkAccessManager *m_network;
    quint64 m_previewRequestId;
};

#endif
