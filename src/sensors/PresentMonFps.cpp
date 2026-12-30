#include "PresentMonFps.h"

#ifdef Q_OS_WIN

#include <windows.h>

#include <QDebug>
#include <QHash>
#include <QSet>

#include <atomic>
#include <chrono>
#include <deque>
#include <map>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

#include "PresentMonTraceConsumer.hpp"
#include "TraceSession.hpp"

namespace {

const char *kSessionName = "CleverMonitor-PresentMon";
const qint64 kKeepSeconds = 3;
const qint64 kWindowSeconds = 1;

qint64 qpcFrequency()
{
    static const qint64 frequency = []() {
        LARGE_INTEGER value = {};
        QueryPerformanceFrequency(&value);
        return static_cast<qint64>(value.QuadPart > 0 ? value.QuadPart : 1);
    }();
    return frequency;
}

qint64 nowTicks()
{
    LARGE_INTEGER value = {};
    QueryPerformanceCounter(&value);
    return static_cast<qint64>(value.QuadPart);
}

bool enableSystemProfilePrivilege()
{
    HANDLE token = nullptr;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY, &token))
        return false;
    LUID luid = {};
    bool enabled = false;
    if (LookupPrivilegeValueW(nullptr, SE_SYSTEM_PROFILE_NAME, &luid)) {
        TOKEN_PRIVILEGES privileges = {};
        privileges.PrivilegeCount = 1;
        privileges.Privileges[0].Luid = luid;
        privileges.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED;
        if (AdjustTokenPrivileges(token, FALSE, &privileges, sizeof(privileges), nullptr, nullptr))
            enabled = GetLastError() == ERROR_SUCCESS;
    }
    CloseHandle(token);
    return enabled;
}

QString processImageName(DWORD processId)
{
    static std::mutex cacheMutex;
    static QHash<DWORD, QString> cache;
    {
        std::lock_guard<std::mutex> lock(cacheMutex);
        const QHash<DWORD, QString>::const_iterator cached = cache.constFind(processId);
        if (cached != cache.constEnd()) return cached.value();
    }

    QString name;
    HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, processId);
    if (process != nullptr) {
        wchar_t buffer[MAX_PATH] = {};
        DWORD size = MAX_PATH;
        if (QueryFullProcessImageNameW(process, 0, buffer, &size)) {
            const QString path = QString::fromWCharArray(buffer, static_cast<int>(size));
            name = path.mid(path.lastIndexOf(QLatin1Char('\\')) + 1).toLower();
        }
        CloseHandle(process);
    }

    std::lock_guard<std::mutex> lock(cacheMutex);
    if (cache.size() > 512) cache.clear();
    cache.insert(processId, name);
    return name;
}

bool isExcludedProcess(DWORD processId)
{
    static const QSet<QString> excluded = {
        QStringLiteral("dwm.exe"),
        QStringLiteral("explorer.exe"),
        QStringLiteral("csrss.exe"),
        QStringLiteral("winlogon.exe"),
        QStringLiteral("services.exe"),
        QStringLiteral("lsass.exe"),
        QStringLiteral("sihost.exe"),
        QStringLiteral("taskhostw.exe"),
        QStringLiteral("runtimebroker.exe"),
        QStringLiteral("shellexperiencehost.exe"),
        QStringLiteral("startmenuexperiencehost.exe"),
        QStringLiteral("searchhost.exe"),
        QStringLiteral("textinputhost.exe"),
        QStringLiteral("applicationframehost.exe"),
        QStringLiteral("clevermonitor.exe"),
    };
    const QString name = processImageName(processId);
    return !name.isEmpty() && excluded.contains(name);
}

class Collector
{
public:
    static Collector &instance()
    {
        static Collector collector;
        return collector;
    }

    void ensureStarted()
    {
        if (m_started.exchange(true)) return;
        m_thread = std::thread(&Collector::threadMain, this);
    }

    double fps() const
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        return m_fps;
    }

    QString statusText() const
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        return m_status;
    }

    bool isRunning() const { return m_running.load(); }

    void stop()
    {
        if (!m_thread.joinable()) return;
        m_stop.store(true);
        m_thread.join();
        m_running.store(false);
    }

private:
    Collector() = default;
    ~Collector() { stop(); }

    void threadMain();
    void sampleEvents(std::vector<std::shared_ptr<PresentEvent> > &events);
    void recompute();

    std::thread m_thread;
    std::atomic<bool> m_started{false};
    std::atomic<bool> m_stop{false};
    std::atomic<bool> m_running{false};
    mutable std::mutex m_mutex;
    double m_fps = 0.0;
    QString m_status;

    // 以下成员只在采集线程中访问。
    std::map<DWORD, std::deque<qint64> > m_presents;
    DWORD m_chosen = 0;
};

void Collector::threadMain()
{
    if (!enableSystemProfilePrivilege()) {
        qWarning().noquote() << QStringLiteral("[PresentMon] 无法启用 SeSystemProfilePrivilege，需要管理员权限");
        std::lock_guard<std::mutex> lock(m_mutex);
        m_status = QStringLiteral("需要以管理员身份运行才能采集帧率");
        return;
    }

    PMTraceConsumer consumer;
    consumer.mTrackDisplay = false; // 只统计呈现事件，不跟踪到屏幕
    consumer.mTrackGPU = false;
    consumer.mTrackGPUVideo = false;
    consumer.mTrackInput = false;

    TraceSession session;
    TraceSession::StopNamedSession(kSessionName);
    const ULONG status = session.Start(&consumer, nullptr, nullptr, kSessionName);
    if (status != ERROR_SUCCESS) {
        qWarning().noquote() << QStringLiteral("[PresentMon] 会话启动失败，错误码 %1").arg(status);
        std::lock_guard<std::mutex> lock(m_mutex);
        m_status = status == ERROR_ACCESS_DENIED
            ? QStringLiteral("需要以管理员身份运行才能采集帧率")
            : QStringLiteral("PresentMon 会话启动失败（错误码 %1）").arg(status);
        return;
    }

    m_running.store(true);
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_status = QStringLiteral("PresentMon 实时数据源");
    }
    qWarning().noquote() << QStringLiteral("[PresentMon] ETW 会话已启动");

    std::thread traceThread([&session]() {
        ProcessTrace(&session.mTraceHandle, 1, nullptr, nullptr);
    });

    while (!m_stop.load()) {
        std::this_thread::sleep_for(std::chrono::milliseconds(250));
        if (m_stop.load()) break;
        std::vector<std::shared_ptr<PresentEvent> > events;
        consumer.DequeuePresentEvents(events);
        sampleEvents(events);
        recompute();
    }

    session.Stop();
    if (traceThread.joinable()) traceThread.join();
    m_running.store(false);
}

void Collector::sampleEvents(std::vector<std::shared_ptr<PresentEvent> > &events)
{
    const qint64 frequency = qpcFrequency();
    const qint64 keep = kKeepSeconds * frequency;
    const qint64 now = nowTicks();

    for (size_t i = 0; i < events.size(); ++i) {
        const std::shared_ptr<PresentEvent> &event = events.at(i);
        if (!event || event->PresentStartTime == 0) continue;
        if (event->ProcessId == GetCurrentProcessId()) continue;
        if (isExcludedProcess(event->ProcessId)) continue;
        m_presents[event->ProcessId].push_back(static_cast<qint64>(event->PresentStartTime));
    }

    for (std::map<DWORD, std::deque<qint64> >::iterator it = m_presents.begin();
         it != m_presents.end();) {
        std::deque<qint64> &times = it->second;
        while (!times.empty() && times.front() < now - keep) times.pop_front();
        if (times.empty())
            it = m_presents.erase(it);
        else
            ++it;
    }
}

void Collector::recompute()
{
    const qint64 frequency = qpcFrequency();
    const qint64 window = kWindowSeconds * frequency;
    // ETW 实时会话约每 1 秒刷一次缓冲，留 1.5 秒余量用于判定“该进程已停止出帧”
    const qint64 stale = static_cast<qint64>(1.5 * static_cast<double>(frequency));
    const qint64 now = nowTicks();

    DWORD foreground = 0;
    const HWND foregroundWindow = GetForegroundWindow();
    if (foregroundWindow != nullptr)
        GetWindowThreadProcessId(foregroundWindow, &foreground);

    struct Sample {
        DWORD pid;
        double fps;
        int count;
    };
    std::vector<Sample> samples;

    for (std::map<DWORD, std::deque<qint64> >::const_iterator it = m_presents.begin();
         it != m_presents.end(); ++it) {
        if (it->second.empty()) continue;
        // 统计窗口以该进程最新一帧为终点，而不是系统当前时间：
        // 否则等待 ETW 刷缓冲期间“尚未送达的帧”会被排除，导致帧率周期性减半。
        const qint64 end = qMin<qint64>(it->second.back(), now);
        if (now - end > stale) continue;
        const qint64 start = end - window;
        int count = 0;
        qint64 first = 0;
        qint64 last = 0;
        for (size_t i = 0; i < it->second.size(); ++i) {
            const qint64 t = it->second.at(i);
            if (t < start || t > end) continue;
            if (count == 0) first = t;
            last = t;
            ++count;
        }
        if (count < 1) continue;
        // 用帧间隔估算：窗口内 n 帧的实际跨度为 last-first，避免整数取整带来的 ±1 抖动
        const double value = (count >= 2 && last > first)
            ? static_cast<double>(count - 1) * static_cast<double>(frequency)
                  / static_cast<double>(last - first)
            : static_cast<double>(count) * static_cast<double>(frequency)
                  / static_cast<double>(window);
        if (!(value > 0.0)) continue;
        Sample sample;
        sample.pid = it->first;
        sample.fps = value;
        sample.count = count;
        samples.push_back(sample);
    }

    double fps = 0.0;
    DWORD chosen = 0;

    // 前台窗口所属进程优先
    if (foreground != 0) {
        for (size_t i = 0; i < samples.size(); ++i) {
            if (samples.at(i).pid == foreground) {
                fps = samples.at(i).fps;
                chosen = foreground;
                break;
            }
        }
    }

    if (fps <= 0.0 && !samples.empty()) {
        size_t best = 0;
        for (size_t i = 1; i < samples.size(); ++i) {
            if (samples.at(i).count > samples.at(best).count) best = i;
        }
        // 滞回：上一次选中的进程仍活跃且帧量接近最多者时继续沿用，
        // 避免在两个进程之间来回切换导致帧率忽高忽低。
        if (m_chosen != 0) {
            for (size_t i = 0; i < samples.size(); ++i) {
                if (samples.at(i).pid == m_chosen &&
                    samples.at(i).count * 10 >= samples.at(best).count * 9) {
                    best = i;
                    break;
                }
            }
        }
        fps = samples.at(best).fps;
        chosen = samples.at(best).pid;
    }

    std::lock_guard<std::mutex> lock(m_mutex);
    m_fps = fps;
    m_chosen = chosen;
}

} // namespace

namespace PresentMonFps {

double readFps()
{
    Collector &collector = Collector::instance();
    collector.ensureStarted();
    return collector.fps();
}

bool isRunning()
{
    return Collector::instance().isRunning();
}

QString statusText()
{
    Collector &collector = Collector::instance();
    collector.ensureStarted();
    return collector.statusText();
}

void shutdown()
{
    Collector::instance().stop();
}

} // namespace PresentMonFps

#else

namespace PresentMonFps {

double readFps() { return 0.0; }
bool isRunning() { return false; }
QString statusText() { return QStringLiteral("仅 Windows 支持 PresentMon 帧率采集"); }
void shutdown() {}

}

#endif
