# PresentMon（裁剪版）

本目录是 [Microsoft PresentMon](https://github.com/microsoft/PresentMon) 的裁剪副本，
仅用于 CleverMonitor 的实时帧率采集。

- 上游版本：`v1.9.2`（tag）
- 许可证：MIT，见 [LICENSE.txt](LICENSE.txt)
- 版权归 Intel Corporation / Microsoft 及 PresentMon 贡献者所有

## 保留了哪些内容

只保留 `PresentData` 中与 ETW 会话和呈现（Present）事件解析直接相关的部分：

| 文件 | 作用 |
| --- | --- |
| `PresentData/TraceSession.*` | 启动/停止实时 ETW 会话，启用 DxgKrnl、DXGI、D3D9、Dwm 等提供程序 |
| `PresentData/TraceConsumer.*` | ETW 事件解码、TDH 元数据缓存 |
| `PresentData/PresentMonTraceConsumer.*` | 解析 Present 事件并生成完整的帧记录 |
| `PresentData/GpuTrace.*` | DxgKrnl GPU 队列事件跟踪（PresentMon 内部依赖） |
| `PresentData/MixedRealityTraceConsumer.*` | Windows Mixed Reality 事件跟踪（会话代码依赖，未启用） |
| `PresentData/ETW/*.h` | 各 ETW 提供程序的事件/GUID 定义 |
| `PresentData/Debug.cpp` | 裁剪为空实现，代替上游的 verbose trace |

## 删除了哪些内容

- `PresentMon/` 命令行程序（参数解析、CSV 输出、控制台输出）
- `IntelPresentMon/` 图形界面
- `PresentMonAPI2/`、`PresentMonSDK/` 新 API 层
- Late Stage Reprojection、GPU 可视化等与帧率无关的分析
- 上游 `Debug.cpp` 的 verbose trace 实现（换成空实现以适配 MinGW）

## 为 MinGW 做的适配

上游仅支持 MSVC。本目录可被 MinGW 8.1（Qt 5.15.2 工具链）编译，改动如下：

1. `PresentData/ETW/EtwCompat.h`：补充老版 mingw-w64 头文件缺失的
   `ENABLE_TRACE_PARAMETERS` v2 字段、`EVENT_FILTER_EVENT_ID`、
   `TDH_INTYPE_*`、`PropertyParamFixedCount`、`D3DPRESENT_*` 等定义。
2. `PresentData/ETW/*.h`：GCC 会忽略 `__declspec(uuid(...))`，因此为每个
   GUID 结构补充显式的 `GUID` 常量（仅 `__MINGW32__` 分支）。
3. `Debug.cpp`：重写为最小空实现，避免上游依赖 MSVC 特有语法的 verbose trace。
4. `GpuTrace.hpp`、`TraceSession.cpp` 等：统一 include 路径大小写、补充
   强转，保证 GCC 可编译。

## 使用要求

- 仅 Windows 可用，代码在 `src/sensors/PresentMonFps.cpp` 中调用。
- 采集需要**管理员权限**（创建内核 ETW 会话需要 `SeSystemProfilePrivilege`）。
- 实时会话基于事件过滤器，Windows 8.1 及以上可用。
- 采集的是应用提交到系统的呈现事件，按最近 1 秒的 Present 数计算 FPS，
  优先取前台窗口进程，并排除 DWM、explorer 等系统进程。

## 升级注意

上游结构在 2.x 版本有较大变化（引入 `PresentMonAPI2` 与 WIL）。
升级时不能直接覆盖本目录，需要重新挑选 `PresentData` 源码并重复上述 MinGW 适配。
