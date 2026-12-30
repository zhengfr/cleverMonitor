#include <QApplication>
#include <QDateTime>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QIcon>
#include <QLockFile>
#include <QMessageBox>
#include <QMutex>
#include <QMutexLocker>
#include <QProcess>
#include <QStandardPaths>

#include "../ui/MainWindow.h"
#include "../ui/Theme.h"

#ifdef Q_OS_WIN
#include <windows.h>
#include <shellapi.h>
#endif

namespace {
QFile logFile;
QMutex logMutex;
QtMessageHandler previousMessageHandler = 0;

void fileMessageHandler(QtMsgType type, const QMessageLogContext &context, const QString &message)
{
    const char *level = "INFO";
    switch (type) {
    case QtDebugMsg: level = "DEBUG"; break;
    case QtInfoMsg: level = "INFO"; break;
    case QtWarningMsg: level = "WARN"; break;
    case QtCriticalMsg: level = "ERROR"; break;
    case QtFatalMsg: level = "FATAL"; break;
    }
    {
        QMutexLocker locker(&logMutex);
        if (logFile.isOpen()) {
            const QByteArray line = QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd HH:mm:ss.zzz")).toUtf8()
                + " [" + level + "] " + message.toUtf8() + "\n";
            logFile.write(line);
            logFile.flush();
        }
    }
    if (previousMessageHandler) previousMessageHandler(type, context, message);
}

void startFileLogging()
{
    const QString path = QDir(QCoreApplication::applicationDirPath())
        .absoluteFilePath(QStringLiteral("logs/CleverMonitor.log"));
    if (!QDir().mkpath(QFileInfo(path).absolutePath())) return;
    logFile.setFileName(path);
    if (!logFile.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text)) return;
    previousMessageHandler = qInstallMessageHandler(fileMessageHandler);
}

void stopFileLogging()
{
    if (logFile.isOpen()) {
        qInstallMessageHandler(previousMessageHandler);
        previousMessageHandler = 0;
        logFile.close();
    }
}

#ifdef Q_OS_WIN
// 检测当前进程是否以管理员身份运行（管理员组成员且令牌已提升）。
bool isRunningAsAdmin()
{
    BOOL isAdmin = FALSE;
    PSID adminGroup = nullptr;
    SID_IDENTIFIER_AUTHORITY ntAuthority = SECURITY_NT_AUTHORITY;
    if (AllocateAndInitializeSid(&ntAuthority, 2, SECURITY_BUILTIN_DOMAIN_RID,
                                 DOMAIN_ALIAS_RID_ADMINS, 0, 0, 0, 0, 0, 0, &adminGroup)) {
        CheckTokenMembership(nullptr, adminGroup, &isAdmin);
        FreeSid(adminGroup);
    }
    return isAdmin == TRUE;
}

// 以管理员身份（UAC 提权）重新启动当前程序，并透传命令行参数。
// 成功返回 true（调用方应退出当前进程）；失败（如用户取消 UAC）返回 false。
bool relaunchAsAdmin()
{
    const QString appPath = QCoreApplication::applicationFilePath();
    if (appPath.isEmpty()) return false;

    QStringList args = QCoreApplication::arguments();
    args.removeFirst();
    QString params;
    for (const QString &arg : args) {
        if (!params.isEmpty()) params += QLatin1Char(' ');
        params += QLatin1Char('"') + arg + QLatin1Char('"');
    }

    SHELLEXECUTEINFOW sei;
    ZeroMemory(&sei, sizeof(sei));
    sei.cbSize = sizeof(sei);
    sei.fMask = SEE_MASK_NOCLOSEPROCESS;
    sei.lpVerb = L"runas";
    sei.lpFile = reinterpret_cast<LPCWSTR>(appPath.utf16());
    sei.lpParameters = params.isEmpty() ? nullptr : reinterpret_cast<LPCWSTR>(params.utf16());
    sei.nShow = SW_SHOWNORMAL;
    if (!ShellExecuteExW(&sei)) {
        return false;
    }
    if (sei.hProcess) CloseHandle(sei.hProcess);
    return true;
}

// 静默提权使用的计划任务名（当前用户 + 最高权限 + 交互令牌）。
static const QString kElevatedTaskName = QStringLiteral("CleverMonitor");

// 同步执行 schtasks.exe，隐藏控制台窗口，返回退出码（-1 表示启动失败）。
static int runSchtasks(const QStringList &arguments)
{
    QProcess process;
    process.setCreateProcessArgumentsModifier([](QProcess::CreateProcessArguments *cpa) {
        cpa->flags |= CREATE_NO_WINDOW;
    });
    process.start(QStringLiteral("schtasks.exe"), arguments);
    if (!process.waitForStarted(5000)) return -1;
    process.waitForFinished(15000);
    return process.exitCode();
}

// 静默提权计划任务是否已注册。
static bool isElevatedTaskRegistered()
{
    return runSchtasks({QStringLiteral("/Query"), QStringLiteral("/TN"), kElevatedTaskName}) == 0;
}

// 触发已注册的计划任务，以最高权限（无 UAC）拉起程序。成功返回 true。
static bool runElevatedTask()
{
    return runSchtasks({QStringLiteral("/Run"), QStringLiteral("/TN"), kElevatedTaskName}) == 0;
}

// 注册静默提权计划任务：当前用户 + HIGHEST + InteractiveToken。
// /SC ONCE 且 /ST 00:00（已过时间）：任务不会自动触发，仅作为按需提权载体。
// 省略 /SD 以避免不同区域设置下的日期格式差异。
// 调用方需具备管理员权限。成功返回 true。
static bool registerElevatedTask()
{
    const QString exe = QDir::toNativeSeparators(QCoreApplication::applicationFilePath());
    const QString taskRun = QLatin1Char('"') + exe + QLatin1Char('"');
    return runSchtasks({QStringLiteral("/Create"),
                        QStringLiteral("/TN"), kElevatedTaskName,
                        QStringLiteral("/TR"), taskRun,
                        QStringLiteral("/SC"), QStringLiteral("ONCE"),
                        QStringLiteral("/ST"), QStringLiteral("00:00"),
                        QStringLiteral("/RL"), QStringLiteral("HIGHEST"),
                        QStringLiteral("/IT"),
                        QStringLiteral("/F")}) == 0;
}
#endif
}

int main(int argc, char *argv[])
{
    QApplication application(argc, argv);
    QCoreApplication::setOrganizationName(QStringLiteral("CleverMonitor"));
    QCoreApplication::setApplicationName(QStringLiteral("CleverMonitorQt"));
    QCoreApplication::setApplicationVersion(QStringLiteral("2.0.0"));
    application.setWindowIcon(QIcon(QStringLiteral(":/images/logo.png")));
    application.setStyle(QStringLiteral("Fusion"));
    Theme::apply(application);

#ifdef Q_OS_WIN
    // 非管理员：优先触发计划任务静默提权（无 UAC）；失败再回退 runas 弹 UAC；
    // 仍失败则降级运行（PresentMon 会提示需要管理员），不反复弹窗。
    if (!isRunningAsAdmin()) {
        if ((isElevatedTaskRegistered() && runElevatedTask()) || relaunchAsAdmin()) {
            return 0;
        }
    }
#endif

    QLockFile lock(QDir(QStandardPaths::writableLocation(QStandardPaths::TempLocation))
                       .absoluteFilePath(QStringLiteral("clever-monitor-qt.lock")));
    lock.setStaleLockTime(0);
    if (!lock.tryLock(100)) {
        QMessageBox::information(0, QStringLiteral("CleverMonitor"), QStringLiteral("程序已经在运行。"));
        return 0;
    }

    startFileLogging();
    qInfo().noquote() << QStringLiteral("CleverMonitor %1 启动").arg(QCoreApplication::applicationVersion());

#ifdef Q_OS_WIN
    // 管理员态：确保静默提权计划任务已注册（一次配置，之后启动无 UAC）。
    if (isRunningAsAdmin() && !isElevatedTaskRegistered()) {
        if (registerElevatedTask()) {
            qInfo().noquote() << QStringLiteral("[提权] 已注册计划任务，后续启动将静默提权");
        } else {
            qWarning().noquote() << QStringLiteral("[提权] 注册静默提权计划任务失败，将继续使用 UAC 提权");
        }
    }
#endif

    MainWindow window;
    window.show();
    const int exitCode = application.exec();
    qInfo().noquote() << QStringLiteral("程序退出，退出码 %1").arg(exitCode);
    stopFileLogging();
    return exitCode;
}
