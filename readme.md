# CleverMonitor（Qt/C++ 重实现）



原 `clever-monitor-open-source-master` 的跨平台重实现，使用 C++11 + Qt Widgets + qmake。
公共代码限制在 Qt 5.6 已有 API，以便后续出 Windows XP 专用构建。

## 平台支持现状

代码按跨平台编写，但**目前只在 Windows 上真正编译、测试并运行过**。

| 系统 | 当前状态 | 说明 |
| --- | --- | --- |
| Windows 10 / 11 | 可运行，已验证 | 主程序启动正常，core、protocol、transport、sensors、runtime、firmware、web 七组 QtTest 全部通过 |
| Windows 7 / 8 | 大概率可运行，未实测 | Qt 5.15.2 + MinGW 8.1 官方支持 Windows 7 起，代码未使用更高版本系统 API，但缺少实机/虚拟机验证 |
| Windows XP | 当前 exe **不能**运行 | Qt 5.15 已放弃 XP，需改用 **Qt 5.6.3 + MinGW 4.9.2** 单独构建。代码按 C++11 与 Qt 5.6 API 限制编写，`CleverMonitor.pro` 已设 `WINVER=0x0501`、`_WIN32_WINNT=0x0501`，但该工具链尚未搭建和编译验证 |
| Linux | 代码已具备，未编译验证 | `.pro` 有 `linux` 分支（hidapi + `-ludev`），传感器读取 `/proc`、`/sys`。需安装 Qt5 与 libudev 开发包后构建，可能需修复编译问题 |
| macOS | 代码已具备，未编译验证 | `.pro` 有 `macx` 分支（IOKit/CoreFoundation），采集使用 `sysctl`。Qt 5.15.2 仅支持 Intel Mac，Apple Silicon 需 Rosetta 或更新的 Qt |

### 跨平台功能限制

- 高级传感器（CPU 温度/功耗、GPU 详情）依赖 `deploy/sensor-bridge/SensorBridge.exe`，
  基于 .NET + LibreHardwareMonitor，**仅 Windows 可用**。
- 游戏帧率由内置 PresentMon 采集，**仅 Windows 可用**，需要管理员权限，且实时事件过滤要求 Windows 8.1 及以上；Linux/macOS 显示 `--`。
  为集成 PresentMon，Windows 构建的 `WINVER`/`_WIN32_WINNT` 已从 `0x0501` 提升到 `0x0601`。
- Linux/macOS 仅提供 CPU 占用、内存、网络等基础指标，无法获取的指标按设计显示 `--`，不伪造数据。
- 自启动：Windows 写 HKCU Run 注册表，Linux 写 `~/.config/autostart/`，macOS 写 `~/Library/LaunchAgents/`。
- UF2 升级：Windows 按卷标 `RPI-RP2` 查找启动盘，Linux 检查 `/media`、`/run/media`、`/mnt`，macOS 检查 `/Volumes/RPI-RP2`。

### 达到全平台支持还需完成

1. 搭建 Qt 5.6.3 + MinGW 4.9.2 环境，出 XP 专用构建并解决编译问题；
2. 在 Linux 实际构建并验证传感器、串口/HID；
3. 在 macOS 实际构建并验证采集与设备通信。

## 构建

```bat
build.bat                 仅构建主程序
build.bat /tests          构建主程序并运行全部测试
build.bat /clean          构建前 distclean
build.bat /debug          构建 debug 版本
build.bat /?              显示帮助
```

PowerShell 等价用法：`.\build.ps1`、`-Tests`、`-Clean`、`-Config debug`。

- 默认工具链：`E:\pcb\.tools\Qt\5.15.2\mingw81_64` + `E:\pcb\.tools\Qt\Tools\mingw810_64`。
- 通过 ASCII 目录联接 `E:\pcb\.tools\clever-monitor-src` 构建，规避 MinGW 的中文路径问题。
- 输出目录：项目下 `clever-monitor-core\`（可用 `BUILD_ROOT` 环境变量或 `-BuildRoot` 覆盖）。
- 主程序：`clever-monitor-core\clever-monitor-app\release\CleverMonitor.exe`。
- 编译与测试日志：各构建目录下的 `build-qmake.log`、`build-make.log`、`test-<name>.log`。

## 运行

release 目录已手动部署 Qt/MinGW 运行库与插件（该 Qt 套件为精简版，无 `windeployqt.exe`）：

- Qt 库：`Qt5Core/Gui/Widgets/Network/SerialPort.dll`
- MinGW 运行时：`libgcc_s_seh-1.dll`、`libstdc++-6.dll`、`libwinpthread-1.dll`
- 插件：`platforms/`、`styles/qwindowsvistastyle.dll`、`imageformats/`

部署后可双击 `CleverMonitor.exe` 直接启动，无需安装 Qt。

## 近期问题与解决记录（2026-11-20）

### 1. 传感器已采集数据，但副屏和模板不显示

- **现象**：开源版在 `COM51`、`480×320` 下显示正常，Qt/C++ 版没有动态数据。
- **原因**：采集端、模板和渲染端使用的传感器数据键命名不一致。
- **解决**：统一使用与开源版一致的中文键，例如 `cpu温度`、`cpu使用率`、`显卡使用率`、`游戏帧率`；在 `Component::canonicalDataKey()` 中自动迁移旧英文键，并同步迁移九套源模板及 `tools/template-converter/TemplateConverter.java`。
- **验证**：已在 `COM51`、`480×320` 下验证新旧模板的数据展示与同步。

### 2. HID 的 VID / PID 是否还需要手动填写

不需要。界面中的 VID/PID 输入项已删除，程序固定使用：

- VID：`0x2E8A`（十进制 `11914`）
- PID：`0x000A`（十进制 `10`）

旧配置中的 VID/PID 字段不再生效；默认值也已加入软件“常见问题”。

### 3. 是否支持 32 位 Windows

**当前发布包不支持 32 位 Windows。** 主程序、Qt/MinGW 运行库及 `SensorBridge.exe` 均为 x64 构建。

代码本身没有必须绑定 x64 的业务逻辑，但若要提供 32 位版本，必须使用 32 位 Qt/MinGW 工具链重新构建主程序和全部运行库，同时将传感器桥接编译为 x86 并重新测试；不能只替换主程序 exe。目前尚未制作或验证 32 位发布包。

### 4. 交付时是否需要安装其他依赖

- **主程序**：release 目录已包含 Qt、MinGW 运行库和插件，无需用户另外安装 Qt 或 Visual C++ 运行库。分发时必须保留完整目录，不能只复制 `CleverMonitor.exe`。
- **高级传感器**：需保留随包的 `sensor-bridge/SensorBridge.exe` 及其 `lib` 目录。桥接基于 `.NET Framework 4.7.2`；系统未安装或版本不足时，需要安装后才能使用对应高级指标。
- **Windows 7**：除上述运行环境外，还可能需要按硬件安装 USB CDC 串口驱动。
- **按需组件**：游戏帧率由内置 PresentMon（ETW）采集，需要以管理员身份运行；部分 Intel CPU 指标需要 PawnIO，或在系统已有 WinRing0 驱动时使用程序的回退读取；显卡详情需要正常安装硬件驱动。天气需要有效的和风天气 KEY 和网络，手机查看需要同一局域网及防火墙放行。
- 任何传感器或可选组件不可用，缺失指标均显示 `--`，不会生成模拟值。

### 5. 图片集合 / 动画组件在实时预览中不动

- **原因**：渲染器虽然支持动画帧，但预览一直使用第 `0` 帧，没有按模板间隔推进帧号。
- **解决**：增加预览动画定时器，按动画组件的 `interval` 推进当前帧；切换、新建或编辑模板时重置帧号，没有动画组件时停止定时器。
- **结果**：`480×320` 默认模板 3 的图片集合动画已可播放；保存静态预览图仍使用第 1 帧，下位机通信协议未改。

### 6. CPU 温度、功耗读取失败

- **原因**：LibreHardwareMonitor 0.9.6 读取 Intel CPU 的 MSR 需要 PawnIO；本机缺少该驱动时，桥接会返回空值。
- **解决**：在 `NativeSensorBackendWindows.cpp` 中加入 WinRing0 直读 MSR 回退，用于补齐桥接未提供的 Intel CPU 温度、频率和功耗。桥接已有数据时仍以桥接为准。
- **限制**：回退仅在 Intel CPU 且系统已经存在 `WinRing0_1_2_0` 驱动时生效；程序不会伪造数据，仍不可用时显示 `--`。

### 7. 显卡占用率、频率、功耗不显示

- **原因**：原 `SensorBridge.cs` 只查询 AMD 显卡，导致 NVIDIA 显卡指标未被桥接读取。
- **解决**：桥接改为优先读取 NVIDIA 显卡，不存在时再读取 AMD 显卡；重新编译后同步更新 `deploy` 和 release 中的桥接程序。
- **结果**：NVIDIA 显卡占用率、温度、频率等可正常显示。当前验证机器为 GTX 650，该硬件没有可用的功耗传感器，因此显卡功耗继续显示 `--`，这是硬件限制而非显示故障。

### 8. 游戏帧率为什么没有数据

游戏帧率由内置的 **PresentMon** 采集（Microsoft 开源，MIT 许可，源码裁剪后位于 `third_party/presentmon`），通过 ETW 监听图形呈现事件，不再依赖 RTSS。需要：

1. 以**管理员身份**运行 CleverMonitor（创建内核 ETW 会话需要 `SeSystemProfilePrivilege`）；
2. 启动一个持续渲染的 3D 游戏或视频播放器；
3. 程序会取前台窗口进程或最近呈现最活跃的进程，按最近 1 秒的 Present 次数计算帧率。

未以管理员运行、没有应用在渲染，或系统低于 Windows 8.1 时，显示 `--` 属于正常行为。
PresentMon 的版本、裁剪范围与 MinGW 适配说明见 [third_party/presentmon/README.md](third_party/presentmon/README.md)。

### 9. 连接设备后按钮仍显示“连接设备”

已将按钮改为连接状态切换：

- 未连接时显示“连接设备”；
- 连接成功后显示“断开设备”；
- 点击“断开设备”会关闭并释放当前传输，按钮恢复为“连接设备”；
- 连接失败时仍保持“连接设备”。

已在 `COM51` 上验证连接和断开行为。

### 10. 编辑界面的字体名不方便查找

“样式”页的“字体名”已改为可编辑下拉框：

- 下拉列表加载系统已安装字体；
- 可直接输入关键字，按包含关系匹配且不区分大小写；
- 保留模板原有字体和手动输入的自定义字体名；
- 输入或选择后立即应用并刷新编辑器预览。

### 11. 如何添加并使用自己的字体

#### 方法一：安装为 Windows 系统字体

1. 在 Windows 中安装 `.ttf` 或 `.otf` 字体，建议完成后重启 CleverMonitor。
2. 打开“副屏配置”，点击“编辑组件”，选中文字或数据组件。
3. 进入“样式 - 字体名”，从下拉列表选择字体，或输入字体名称关键字搜索。
4. 点击“应用并关闭”，返回“副屏配置”后点击“保存”。

这种方式按**字体家族名称**查找，字体也会出现在系统字体下拉列表中。

#### 方法二：作为当前模板的自带字体

1. 在当前模板目录下新建 `fonts` 文件夹。默认位置为 `程序目录\data\templates\<模板名>\fonts\`；如果修改过 `dataRoot`，以实际模板目录为准。
2. 将字体文件复制到该目录，支持 `.ttf`、`.otf`、`.ttc`、`.otc`。
3. 在“样式 - 字体名”中手动输入**不含扩展名的完整文件名**。例如文件为 `digital.ttf`，字体名填写 `digital`；文件名比较不区分大小写。
4. 点击“应用并关闭”，返回后保存模板。

模板自带字体不会出现在系统字体下拉列表中，必须手动输入文件名。复制、分享或备份模板时需一并保留 `fonts` 文件夹，否则其他电脑可能回退为系统默认字体。

## 部署依赖与旧系统（Windows 7）运行问题

在 Windows 10/11 上通常直接可用；运行环境较为干净或使用 Windows 7 虚拟机时，常见以下两个缺少运行库的报错。

### 1. 提示“计算机中丢失 MSVCR120.dll”

现象：双击 `CleverMonitor.exe` 弹系统错误框“无法启动此程序，因为计算机中丢失 MSVCR120.dll”。

原因：它不是程序自身依赖，而是随包分发的 OpenSSL 动态库 `libcrypto-1_1-x64.dll`、`libssl-1_1-x64.dll` 依赖 **VC++ 2013 运行库**（`MSVCR120.dll`）。这两个库用于天气模块、模板中心等 HTTPS 请求。

解决办法（任选其一）：

- **推荐**：`release` 目录中已附带 `msvcr120.dll`，把整个程序目录一起复制过去即可免安装运行库；
- 或在目标机器安装「Microsoft Visual C++ 2013 Redistributable (x64)」。

如果连同目录复制仍报错，检查是否把该 DLL 漏拷或被杀软隔离。

### 2. `SensorBridge.exe` 提示“.NET Framework 初始化错误（v4.0.30319）”

现象：`SensorBridge.exe - .NET Framework 初始化错误：若要运行此应用程序，您必须首先安装 .NET Framework 的以下版本之一：v4.0.30319`。

原因：`SensorBridge.exe` 是 .NET 程序，需要 .NET Framework **4.x** 运行时；Windows 7 自带只有 3.5，新建虚拟机通常未安装。

解决办法：

1. 安装 .NET Framework 4.x（4.0 / 4.5 / 4.6 / 4.8 任一均可，建议 4.8 离线包），装完重启系统；
2. 重启后再启动 CleverMonitor，硬件传感器（CPU/主板/内存/显卡/硬盘/网卡等）即可正常采集。

程序会在启动时自动检查 .NET Framework 4.x：若未安装，会弹出「缺少运行依赖」对话框并提供「前往下载」按钮，点击后用默认浏览器打开 Microsoft 官方下载地址（.NET Framework 4.8 离线安装包），无需自己找链接。

补充说明：

- 未打补丁的 Windows 7 SP1 安装 .NET 4.8 可能提示缺少 SHA-2 支持，需先安装 KB4490628（服务堆栈）与 KB4474419（SHA-2 代码签名）；
- 若系统缺少 UCRT，可能还会提示缺少 `api-ms-win-crt-*` 组件，安装 KB2999226 即可；本项目 Qt 5.15 + MinGW 构建本身不需要 UCRT；
- 只缺 .NET 时程序仍可启动，但传感器数据、硬件参数页会显示 `--`，不会伪造数据。

### 3. 在 VirtualBox 中运行时提示 `VERR_NEM_INIT_FAILED`

现象：启动虚拟机报 `Call to NEMR0InitVMPart2 failed: VERR_NEM_INIT_FAILED (VERR_NEM_VM_CREATE_FAILED)`。

原因：宿主机开启了 VBS/内核隔离（`HypervisorPresent=True`）时，VirtualBox 6.1 走 NEM 后端会失败。

解决办法：升级到 VirtualBox 7.x（对 Windows Hypervisor Platform 支持完善，无需关闭内核隔离）；或关闭 Hyper-V/VBS 后重启。此为宿主机环境问题，与本程序无关。
