#ifndef PRESENTMONFPS_H
#define PRESENTMONFPS_H

#include <QList>
#include <QString>
#include <QtGlobal>

// 基于 PresentMon 的实时渲染帧率采集。
//
// PresentMon 由 Microsoft 开源（MIT 许可），本项目只保留 PresentData 中的
// ETW 采集与呈现事件解析部分，源码位于 third_party/presentmon。
// 采集需要管理员权限（内核 ETW 会话），仅 Windows 可用。
namespace PresentMonFps {

// 当前活动渲染进程的帧率；无数据、未启动或不可用时返回 0。
double readFps();

// 采集会话是否正在运行。
bool isRunning();

// 失败原因或运行状态，用于界面提示。
QString statusText();

// 停止采集线程并关闭 ETW 会话。
void shutdown();

// 测试用：时间戳均以 QPC tick 为单位，返回窗口内的帧率。
inline double calculateFps(const QList<qint64> &times, qint64 now, qint64 window, qint64 frequency)
{
    if (window <= 0 || frequency <= 0) return 0.0;
    int count = 0;
    const qint64 start = now - window;
    for (int i = 0; i < times.size(); ++i) {
        if (times.at(i) >= start && times.at(i) <= now) ++count;
    }
    return static_cast<double>(count) * static_cast<double>(frequency) / static_cast<double>(window);
}

}

#endif
