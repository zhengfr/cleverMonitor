#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QElapsedTimer>
#include <QMainWindow>
#include <QPointer>

#include "../app/AppSettings.h"
#include "../core/HardwareSnapshot.h"
#include "../core/TemplateDocument.h"
#include "../transport/SendQueue.h"

class QCheckBox;
class QComboBox;
class QLabel;
class QVBoxLayout;
class MetricCard;
class QPushButton;
class QSpinBox;
class QStackedWidget;
class QTreeWidget;
class QLineEdit;
class QSystemTrayIcon;
class ITransport;
class ScreenPreview;
class SensorProvider;
class DynamicScreenController;
class FirmwareService;
class WebMirrorService;
class UpdateChecker;

class MainWindow : public QMainWindow
{
    Q_OBJECT
public:
    explicit MainWindow(QWidget *parent = 0);
    ~MainWindow();

protected:
    void closeEvent(QCloseEvent *event);

private slots:
    void refreshPreview();
    void scanTemplates();
    void checkTemplateChanges();
    QString templateDirectorySignature() const;
    void loadSelectedTemplate();
    void saveTemplate();
    void newTemplate();
    void deleteTemplate();
    void openEditor();
    void connectDevice();
    void syncBackground();
    void upgradeFirmware();
    void applyPreferences();
    void refreshPorts();
    void sendingFinished(bool success, const QString &message);
    void firmwareFinished(bool success, const QString &message);
    void quitApplication();
    void queryDeviceInfo();
    void openTemplateMarket();
    void updateWebMirror();
    void copyWebUrl();
    void checkForUpdates();
    void autoCheckUpdates();
    void contactUs();
    void buyScreen();
    void donate();
    void enterPreviewFullScreen();
    void exitPreviewFullScreen();

private:
    QWidget *createSensorPage();
    QWidget *createScreenPage();
    QWidget *createPreferencesPage();
    QWidget *createAboutPage();
    QWidget *createFaqPage();
    void updateSensorTable();
    void updateMetricCards();
    void updateAboutInfo();
    bool loadTemplateDirectory(const QString &directory);
    void updateAnimationTimer();
    void updateWebAnimation();
    void persistScreenSettings();
    void fillResolutionList();
    QList<QSize> savedResolutions() const;
    void startUpdateCheck(bool manual);
    void promptUpdate(const QString &version, const QString &downloadUrl, const QString &notes);
    QString updateServerUrl() const;
    void setStatus(const QString &text);
    void setTrayEnabled(bool enabled);
    void shutdown();

    AppSettings m_settings;
    TemplateDocument m_document;
    HardwareSnapshot m_snapshot;
    HardwareSnapshot m_weatherSnapshot;  // 独立获取的天气数据（不被 SensorProvider 覆盖）
    ITransport *m_transport;
    SendQueue *m_sendQueue;
    SensorProvider *m_sensorProvider;
    DynamicScreenController *m_dynamicController;
    FirmwareService *m_firmwareService;
    QSystemTrayIcon *m_trayIcon;

    QStackedWidget *m_pages;
    QTreeWidget *m_sensorTable;
    QLabel *m_sensorStatus;
    MetricCard *m_cpuCard;
    MetricCard *m_gpuCard;
    MetricCard *m_memoryCard;
    MetricCard *m_fpsCard;
    ScreenPreview *m_preview;
    QVBoxLayout *m_previewLayout;
    QCheckBox *m_realPreview;
    QComboBox *m_templateList;
    QComboBox *m_transportType;
    QComboBox *m_portList;
    QSpinBox *m_width;
    QSpinBox *m_height;
    QSpinBox *m_brightness;
    QComboBox *m_resolution;
    QComboBox *m_rotation;
    QComboBox *m_firmwareFont;
    QCheckBox *m_webEnabled;
    QSpinBox *m_webPort;
    QSpinBox *m_wifiPort;
    QLabel *m_wifiHint;
    QLabel *m_webUrl;
    QLabel *m_qrCode;
    QLabel *m_aboutPcInfo;
    WebMirrorService *m_webMirror;
    QLineEdit *m_weatherKey;
    QLineEdit *m_city;
    QComboBox *m_weatherProvider;
    QLineEdit *m_caiyunKey;
    QLineEdit *m_caiyunLocation;
    QWidget *m_qweatherRow;
    QWidget *m_caiyunRow;
    QPushButton *m_weatherHelp;
    QCheckBox *m_systemTray;
    QCheckBox *m_autoStart;
    QLabel *m_deviceStatus;
    QPushButton *m_syncButton;
    QPushButton *m_connectButton;
    UpdateChecker *m_updateChecker;
    QLabel *m_updateStatus;
    bool m_updateManual;
    bool m_updateBusy;
    QTimer *m_previewTimer;
    QTimer *m_animTimer;
    QTimer *m_templatePollTimer;
    int m_templateRetries = 0;
    QString m_templateSignature;    int m_animationFrame;
    QElapsedTimer m_webClock;
    bool m_quitting;
    bool m_shutdown;
    bool m_trayNoticeShown;
};
#endif
