# CleverMonitor 模板规范（AI / MCP 通用）

本文件是 **给 AI 阅读的权威规范**：只要按本文生成/修改 `template.json` 与资源文件，模板即可被
CleverMonitor（Qt/C++ 版）直接加载、编辑、预览、下发到副屏，并可上传到模板中心。

- 代码依据：`src/core/Component.cpp`、`src/core/TemplateDocument.cpp`、`src/core/ScreenRenderer.cpp`、
  `src/sensors/*.cpp`、`src/ui/MainWindow.cpp`、`src/ui/TemplateMarketDialog.cpp`
- 配套工具：`aiSupport/mcp/server.js`（零依赖 MCP 服务器，见 `aiSupport/mcp/README.md`）
- 本文与源码不一致时，以源码为准；发现不一致请更新本文。

---

## 1. 模板目录结构

模板是一个**目录**，位于 `程序目录\data\templates\<模板名>\`
（`dataRoot` 可在 `config/settings.json` 中改写，`templatesRoot = <dataRoot>/templates`）。

```
<模板名>/
├─ template.json    必需，模板定义（唯一的配置入口）
├─ back.png         可选，背景图；缺失时背景为纯黑
├─ total.png        程序“保存模板”时自动生成（模拟数据整图预览），可删除
├─ preview.png      程序“保存模板”时自动生成（同上），上传模板中心时也会生成
├─ images/          图片资源，被 image 组件引用
├─ anim/            动画帧资源，被 anim 组件按顺序引用
└─ fonts/           模板自带字体，.ttf/.otf/.ttc/.otc
```

规则：

1. `template.json` 中的资源路径一律写**相对模板目录的 POSIX 风格路径**（如 `images/tmp.png`、
   `anim/0.jpg`）。绝对路径与跳出模板目录的路径会被忽略。
2. 模板名不能含 `\ / : * ? " < > |`；同名目录已存在时不能新建。
3. **模板按分辨率区分**：程序模板列表只显示 `template.json` 的 `width/height` 与当前副屏设置
   完全一致的模板。新建 / 修改模板时必须确认副屏分辨率一致，否则列表里看不到。
4. 保存模板时组件顺序会被重写：`components` 数组下标即层级 `z`（后面的盖前面的）。

> **路径提醒（必看）**：上面说的「程序目录 / 程序自带目录」指 **CleverMonitor.exe 所在目录**，
> 不是本仓库源码目录。AI / MCP 默认写入的是仓库 `data/templates`，而运行中的程序只读
> `<exe 同级>\data\templates`（或 `config/settings.json` 里 `dataRoot` 指向的目录）。
> 因此生成完成后必须：
> 1. 把整个模板文件夹复制到 `<exe 同级>\data\templates\<模板名>\`；或
> 2. 提前把 MCP 的 `CLEVER_MONITOR_TEMPLATES` 环境变量指向 exe 目录的 `data/templates`，让 AI 直接写对位置。
>
> 只写源码目录不复制 → 程序模板列表里看不到该模板。

---

## 2. template.json 结构

```json
{
  "version": 1,
  "name": "模板名称",
  "width": 480,
  "height": 320,
  "components": [ { "type": "text", "..." : "..." } ]
}
```

| 字段 | 类型 | 说明 |
| --- | --- | --- |
| `version` | int | 固定 `1` |
| `name` | string | 模板显示名；缺省取目录名 |
| `width` | int | 画布宽，**16 ~ 4096** |
| `height` | int | 画布高，**16 ~ 4096**（支持 1080×2400 / 1440×3200 等手机竖屏） |
| `components` | array | 组件数组，顺序 = 绘制顺序 = 层级 |

---

## 3. 组件通用字段

| 字段 | 类型 | 默认 | 说明 |
| --- | --- | --- | --- |
| `type` | string | — | **必填**：`text` / `image` / `shape` / `bar` / `data` / `anim` |
| `id` | string | 自动 UUID | 组件唯一标识，重复会被判定为错误 |
| `x`,`y` | int | 0 | 位置，语义随类型变化（见第 5 节） |
| `z` | int | 数组下标 | 层级；**保存时会被重写为数组下标**，不要依赖手写值 |
| `width`,`height` | int | 100 / 40 | 尺寸（`shape:line` 中表示终点坐标） |
| `name` | string | — | `data` / `bar` 的数据键（见第 6 节） |
| `content` | string | — | `text` 的静态文字 |
| `font` | string | `Microsoft YaHei` | 字体家族名，或模板 `fonts/` 下的文件名（不含扩展名） |
| `fontSize` | int | 20 | 像素字号，**≥ 1** |
| `alignment` | string | `left` | `left` / `center` / `right` |
| `color` | string | `#ffffffff` | `#AARRGGBB`（见第 7 节） |
| `stroke` | bool | false | 仅 `text`：是否描边 |
| `strokeColor` | string | `#ff000000` | 仅 `text`：描边颜色 |
| `unit` | bool | true | 仅 `data`：是否追加单位后缀（`℃` / `%` / `MHz` / `W` / `FPS`） |
| `resource` | string | — | 仅 `image`：图片相对路径 |
| `stretch` | bool | false | 仅 `image`：true 拉伸铺满；false 左上角裁切原尺寸 |
| `frames` | string[] | — | 仅 `anim`：帧图片相对路径数组 |
| `interval` | int | 100 | 仅 `anim`：帧间隔毫秒，**≥ 0** |
| `shape` | string | `strokeRect` | 仅 `shape`：`strokeRect` / `fillRect` / `strokeOval` / `fillOval` / `line` |
| `arc` | int | 0 | `shape` 圆角半径；`bar` 圆角半径 |
| `lineWidth` | int | 1 | `shape` 线宽 / `text` 描边宽度 |
| `direction` | string | `horizontal` | 仅 `bar`：`horizontal` / `vertical` |
| `style` | string | `style1` | 仅 `bar`：`style1` 描边+填充；`style2` 实心槽 |
| `borderWidth` | int | 1 | 仅 `bar` 边框宽度 |
| `borderColor` | string | `#ff808080` | 仅 `bar` 槽/边框颜色 |

约束（加载时校验，不满足会**整份模板加载失败**）：
`type` 合法、`fontSize ≥ 1`、`interval ≥ 0`、`width ≥ 0`、`height ≥ 0`、`color` 可解析。
其余字段越界只影响观感，不会报错。

---

## 4. 六种组件的最小可用写法

```json
{ "type": "text",  "x": 24, "y": 48, "fontSize": 26, "content": "CLEVER MONITOR", "color": "#ff50d2ff" }
{ "type": "data",  "x": 24, "y": 100, "fontSize": 24, "name": "cpu使用率", "unit": true }
{ "type": "bar",   "x": 24, "y": 120, "width": 260, "height": 18, "name": "cpu使用率",
  "arc": 6, "color": "#ff50d2ff", "borderColor": "#ff324655" }
{ "type": "shape", "x": 7, "y": 7, "width": 230, "height": 150, "shape": "strokeRect",
  "arc": 15, "lineWidth": 1, "color": "#ffffffff" }
{ "type": "image", "x": 165, "y": 200, "width": 30, "height": 30,
  "resource": "images/tmp.png", "stretch": true }
{ "type": "anim",  "x": 344, "y": 193, "width": 120, "height": 120,
  "frames": ["anim/0.jpg", "anim/1.jpg"], "interval": 50 }
```

---

## 5. 坐标与绘制语义（最容易出错的点）

渲染由 `QPainter` 完成，`x/y` **不是**统一的“左上角”：

| 类型 | 语义 |
| --- | --- |
| `text` / `data` | `y` 是**文字基线**（baseline），不是顶部。视觉顶部 ≈ `y - 0.8 * fontSize`。水平方向按 `alignment` 锚定：`left` → 从 `x` 向右；`center` → 以 `x` 为中心；`right` → 以 `x` 为右边界。`width/height` 对文字**不参与绘制**，仅用于编辑器框选。 |
| `image` / `anim` | `(x, y)` 为左上角，`width/height` 为绘制目标矩形。`stretch=false` 时按左上角裁切、不缩放。 |
| `shape` 矩形/椭圆 | `(x, y, width, height)` 为矩形区域，`arc` 为圆角半径（椭圆忽略 `arc`）。 |
| `shape: line` | `(x, y)` 是起点，`(width, height)` 是**终点坐标**（不是长度），`lineWidth` 为线宽。 |
| `bar` 水平 | `(x, y, width, height)`，填充从左侧向右增长。 |
| `bar` 垂直 | `direction=vertical` 时 **`width/height` 互换**：视觉宽 = `height`，视觉高 = `width`，填充从上往下增长。 |

层级：数组越靠后越在上层。全屏背景用 `shape:fillRect` 或 `back.png`。

建议的版式约定（非强制）：边框 `lineWidth = 1`、圆角 `arc = 12~15`、标题字号 20~28、
数值字号 28~48、进度条高度 10~18。

---

## 6. 传感器数据键（`data` / `bar` 的 `name`）

`name` 必须使用下列**中文键**（与原开源版一致）。键不存在时组件显示 `--`，不会崩溃。

### 6.1 CPU / GPU

| 键 | 单位 | 显示格式 | 来源 |
| --- | --- | --- | --- |
| `cpu名称` | — | 文本 | 注册表 / `/proc/cpuinfo` |
| `cpu使用率` | % | 整数 | 性能计数器 |
| `cpu频率` | MHz | 整数 | MSR / 桥接 |
| `cpu温度` | ℃ | 整数 | 桥接 / MSR / ACPI |
| `cpu功耗` | W | 一位小数 | 桥接 / MSR |
| `显卡名称` | — | 文本 | nvidia-smi / 桥接 |
| `显卡使用率` | % | 整数 | |
| `显卡温度` | ℃ | 整数 | |
| `显卡频率` | MHz | 整数 | |
| `显卡功耗` | W | 一位小数 | |
| `显卡风扇转速` | % | 整数 | |
| `游戏帧率` | FPS | 一位小数（需管理员 + PresentMon） | |

### 6.2 内存 / 存储 / 网络

| 键 | 单位 | 说明 |
| --- | --- | --- |
| `内存名称` | — | 形如 `DDR4 16GB` |
| `内存使用率` | % | |
| `内存频率` | MHz | |
| `memory.total` / `memory.used` | MiB | 原始数值，需自行换算时使用 |
| `硬盘名称` / `硬盘温度` / `硬盘使用率` | — / ℃ / % | 取第一块物理硬盘 |
| `disk.available` | MiB | 可用空间 |
| `disks.count` | 个 | 物理硬盘数量 |
| `网络上行速度` / `网络下行速度` | 自适应 | `<100` → `12.3 K/s`；`<1000` → `456 K/s`；否则 `12.6 M/s` |

> 兼容说明：`net.up` / `net.down` 等英文旧键读取时会自动映射到对应中文键，**新模板请直接写中文键**。

### 6.3 天气 / 日期

| 键 | 说明 |
| --- | --- |
| `城市名称` | 设置里配置的城市名 |
| `城市温度` | ℃，`unit=false` 时只显示数字 |
| `城市湿度` | % |
| `空气指数` | 数值会被翻译成 `优` / `良` / `中` / `差` |
| `天气情况` | 天气文字，如 `晴` |
| `年` `月` `日` `时` `分` `秒` | 两位数字符串（年四位） |
| `星期` | `星期一` … `星期日` |

> 天气键还接受 `weather.temp`、`weather.humidity`、`weather.city`、`weather.aqi`、`weather.text` 等旧写法。
> `地区温度` / `地区湿度` 是 `bar` 专用的 0~100 映射版本（温度按 `(t+10)*2` 归一化）。

### 6.4 bar 的百分比规则

`bar` 直接取键的数值，`qBound(0, value, 100)` 后作为百分比。因此 **`bar` 适合**
`cpu使用率`、`显卡使用率`、`内存使用率`、`城市湿度`、`显卡风扇转速` 等天然 0~100 的指标。
把 `cpu温度` 直接接到 `bar` 会导致 57℃ → 57% 的观感，如需温度条请用 `地区温度`
或在模板中用多个 `shape` 拼刻度。

---

## 7. 颜色格式

统一 `#AARRGGBB`（QColor::HexArgb，小写十六进制）：

| 写法 | 结果 |
| --- | --- |
| `#ffffffff` | 不透明白 |
| `#ff00bc31` | 不透明绿 |
| `#801a3399` | 50% 透明深蓝（AA = 0x80） |

也接受 `#RRGGBB`（等价于 `#ffRRGGBB`）与 Qt 颜色名（`white`、`black`、`red` 等）。
注意 **不是** `#RRGGBBAA`，顺序是 Alpha 在前。

---

## 8. 字体

1. **系统字体**：直接写家族名，如 `Microsoft YaHei`、`思源宋体`、`风雅黑体`。
2. **模板自带字体**：把字体文件放到 `<模板名>/fonts/`，`font` 写**不含扩展名的文件名**
   （`digital.ttf` → `"font": "digital"`），大小写不敏感。分发模板时必须带上 `fonts/`。

字体缺失时 Qt 回退到默认字体，不会报错，但版式会变，AI 输出时要说明这一风险。

---

## 9. 动画（`anim`）

- `frames` 按顺序播放，`interval` 为每帧毫秒数（`50` 约 20FPS）。
- 桌面预览按 `interval` 推进帧号；保存静态图（`total.png`/`preview.png`）固定用第 0 帧。
- 手机网页镜像：**整个模板只有 1 个 `anim` 组件**时，客户端预加载全部帧并在浏览器本地循环播放
  （服务端只推送非动画区域增量），这是推荐做法；有 2 个及以上 `anim` 组件时会退化为逐帧整包推送，
  观感变差且带宽升高。**新模板请控制 anim 组件数量 ≤ 1。**
- 下位机协议不传动画，动画仅存在于 PC 预览与网页镜像。

---

## 10. 写模板的工作流（AI 执行顺序）

1. **确认目标分辨率**（`width × height`）。必须与程序当前副屏分辨率一致，常见：480×320、800×480、
   1024×600、1280×720、1920×1080、2560×1440、1080×1920/2340/2400、1170×2532、1440×3200。
2. **规划版式**：先算栅格（例如 12 栏、边距 8~16px），再落组件坐标，避免越界与压字。
3. **生成 `template.json`**（可先无资源），用 MCP `apply_ops` 或 `write_template` 落盘。
4. **`validate_template` 自检**：错误必须为 0；警告逐条确认。
5. **导入资源**：`images/*.png|jpg`、`anim/*.jpg`、`fonts/*.ttf`（MCP `apply_ops` 的
   `import_asset` 操作可复制文件）。
6. **人工验收**：打开 CleverMonitor →「副屏配置」→ 选择模板 → 预览 / 编辑组件 → 保存，
   保存会重新生成 `total.png` 与 `preview.png`。
7. **按需上传模板中心**：见第 12 节。

**注意**：以上步骤默认写在仓库 `data/templates`。程序实际读取的是 `<exe 同级>\data\templates`，
所以第 3 步落盘后务必把模板目录复制过去（或提前把 MCP 的 `CLEVER_MONITOR_TEMPLATES` 指向 exe 目录），
否则打开软件看不到这个模板。

---

## 11. 校验清单（AI 自检清单）

- [ ] `width`/`height` 在 16~4096 且等于目标副屏分辨率
- [ ] 所有 `type` 合法；`id` 唯一
- [ ] 每个 `data`/`bar` 的 `name` 命中第 6 节的键
- [ ] `text`/`data` 的 `y` 按基线计算，文字顶部不出界、不被上边框压住
- [ ] `alignment` 与 `x` 匹配（`right` 时 `x` 是右边界，`center` 时 `x` 是中心）
- [ ] 所有矩形/椭圆/图片在画布内；`bar` 垂直时 `width/height` 已互换理解
- [ ] 所有 `resource` / `frames` 文件真实存在且为相对路径
- [ ] 颜色是 `#AARRGGBB`
- [ ] `anim` 组件不超过 1 个，`interval ≥ 30`（过低会拉高 CPU）
- [ ] 层级：背景 `shape:fillRect` 放数组最前，装饰框居中，文字/数值最上

---

## 12. 打包与上传模板中心

- 打包：模板目录整体压缩为 zip（程序内 `ZipArchive::compressDirectory`）。
- 上传接口：`POST <forumServerUrl>/api/templates/upload?name=<名>&author=<作者>&resolution=<宽>x<高>`
  - `Content-Type: application/octet-stream`，body 为 zip 二进制（该接口同时兼容 `multipart/form-data`）。
  - 默认服务器：`https://pcbneo.com/cleverMonitor`。
- 上传前请保证 `template.json` 的宽高与 `resolution` 参数一致，否则模板中心列表与下载筛选会错乱。
- 上传会被服务端记录；请勿上传第三方版权素材。

---

## 13. 常见故障对照

| 现象 | 原因 | 处理 |
| --- | --- | --- |
| 模板列表里看不到新模板 | 分辨率与当前副屏设置不一致，或目录下无 `template.json`，或只写到源码 `data/templates` 而未复制到 exe 同级 `data/templates` | 改分辨率、补 `template.json`、把模板复制到 exe 同级目录（或把 `CLEVER_MONITOR_TEMPLATES` 指到 exe 目录）；程序每 3 秒轮询模板目录，变化会自动刷新 |
| 数据组件一律显示 `--` | `name` 不是合法中文键（或拼错） | 用第 6 节的键 |
| 文字位置比预期高/低 | `y` 是基线不是顶部 | 视觉顶部 ≈ `y - 0.8*fontSize` |
| 图片不显示 | `resource` 用了绝对路径、反斜杠或文件不存在 | 改成 `images/xxx.png` 并确认文件在 |
| 保存后组件顺序被打乱 | 保存时按数组下标重写 `z` | 按绘制顺序排列数组 |
| 动画不动 | `frames` 少于 2 帧或 `interval=0` | 至少 2 帧，`interval` 30~100 |
| 手机网页卡顿 | 多个 `anim` 组件导致退化为逐帧推送 | 合并为 1 个 `anim` |
| 字体与设计不符 | 字体未安装、模板 `fonts/` 缺文件 | 装字体或放字体文件并写文件名 |
| 加载报“组件尺寸、字号或动画间隔无效” | `fontSize < 1`、`interval < 0`、宽或高为负 | 修正数值 |
| 加载报“未知组件类型” | `type` 拼错 | 只能是 6 种之一 |

---

## 14. 性能约定（与项目硬性指标一致）

- 屏幕刷新率与 CPU 占用优先级最高：**不要**用大量 `anim`、超大 `interval=1` 动画、
  或几千个组件堆叠来“炫技”。
- 单模板组件数建议 ≤ 120；纯装饰用 `shape`，不要用大图代替色块。
- 背景优先用 `back.png`（一次性位图），不要用几十个 `fillRect` 拼背景。
