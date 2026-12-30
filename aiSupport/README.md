# aiSupport — AI / MCP 模板支持

供 AI（以及 AI 的 MCP 客户端）**通用地创建、修改 CleverMonitor 副屏模板**的文档与工具。
不管用哪个模型、哪个客户端，只要按这里的规范产出 `template.json` 与资源文件，模板就能被程序直接加载。

```
aiSupport/
├─ README.md                 本文件：入口与速查
├─ AI-Template-Guide.md      模板规范（给 AI 阅读的权威文档）
└─ mcp/
   ├─ server.js              零依赖 MCP 服务器（stdio JSON-RPC 2.0）
   ├─ README.md              MCP 接入说明、工具清单、典型流程
   └─ mcp-config.example.json 客户端配置片段
```

---

## 1. 两条使用路径

| 场景 | 做法 |
| --- | --- |
| 只是让 AI 帮你设计模板 | 把 [AI-Template-Guide.md](AI-Template-Guide.md) 作为上下文交给 AI，让它输出 `template.json`，你手动放进 `data/templates/<模板名>/` |
| 想让 AI 直接落盘 + 自检 | 接入 [mcp/README.md](mcp/README.md) 里的 MCP 服务器，AI 可 `create_template` / `apply_ops` / `validate_template` / `package_template` |

MCP 服务器零依赖，不需要 `npm install`，Node ≥ 16 即可。

---

## 2. 三分钟上手（MCP）

1. 把 `mcp/mcp-config.example.json` 的 `mcpServers` 合并进客户端配置（路径改成本机实际路径）。
2. 重启客户端，确认出现 8 个工具：`list_templates`、`read_template`、`create_template`、
   `apply_ops`、`write_template`、`validate_template`、`list_data_keys`、`package_template`。
3. 直接对话，例如：

```text
用 clever-monitor-template 按 800×480 新建模板「赛博仪表」：
左侧 CPU 使用率环形进度条，中间大字号 CPU 温度，右上角时间，底部网络上下行。
颜色用青蓝 #ff35e0ff 和深灰槽 #ff1b2430，完成后跑一遍校验并告诉我结果。
```

4. AI 保存后，打开 CleverMonitor →「副屏配置」→ 把副屏分辨率设成 800×480 → 选择该模板 → 保存，
   程序会重新生成 `total.png` / `preview.png`。

### 模板写到哪里（最容易踩的坑）

程序只认 **exe 同级目录** 的模板：`<CleverMonitor.exe 所在目录>\data\templates\<模板名>\`
（若 `config/settings.json` 里改过 `dataRoot`，则以 `dataRoot\templates` 为准）。

- MCP 默认模板根目录是本仓库的 `data/templates`（源码目录），**不是运行中程序读取的目录**；
- 所以 AI 生成/修改完成后，必须把整个模板文件夹复制到 `<exe 同级>\data\templates\<模板名>\`，
  或者把 MCP 配置里的 `CLEVER_MONITOR_TEMPLATES` 直接指向 exe 目录的 `data/templates`（推荐，省掉手工复制）；
- 只写源码目录不复制：程序模板列表里看不到该模板；
- 模板宽高还必须与「副屏配置」当前分辨率完全一致；程序每 3 秒检查一次模板目录（新增/删除模板、修改 template.json），
  发现变化自动刷新模板列表，无需重启。

---

## 3. 必须记住的事实（AI 最容易错的地方）

| 事实 | 说明 |
| --- | --- |
| 模板 = 一个目录 | 核心只有一个 `template.json`，背景 `back.png`，资源 `images/`、`anim/`、`fonts/` |
| 程序读的是 exe 同级 `data/templates` | MCP 默认写仓库源码目录；生成后要复制到 exe 同级目录，或把 `CLEVER_MONITOR_TEMPLATES` 指到 exe 目录 |
| 分辨率必须一致 | 程序只列出宽高与当前副屏设置完全相同的模板；支持 16×16 ~ 4096×4096（含手机竖屏） |
| 文字 `y` 是基线 | 视觉顶部 ≈ `y - 0.8 × fontSize`；`alignment` 决定 `x` 是左边界/中心/右边界 |
| 数据键是中文 | `cpu温度`、`cpu使用率`、`显卡使用率`、`城市湿度`… 键不对就显示 `--` |
| `bar` 吃 0~100 | 温度条用 `地区温度`（已归一化），不要把 `cpu温度` 直接接进度条 |
| 颜色是 `#AARRGGBB` | Alpha 在前，不是 `#RRGGBBAA` |
| 层级 = 数组顺序 | 保存时 `z` 会被重写成数组下标 |
| 最多 1 个动画 | 多个 `anim` 会让手机网页镜像退化为逐帧推送，画面卡顿 |
| 性能优先 | 屏幕刷新率是项目最高优先级指标：别堆上千组件、别用 1ms 间隔动画、别用大图代替色块 |

完整字段表、坐标语义、校验清单、上传接口见 [AI-Template-Guide.md](AI-Template-Guide.md)。

---

## 4. 维护：源码改动后要同步哪里

本目录的规范来自这些源码，改动它们时要同步更新文档与 MCP 校验规则：

| 源码 | 影响 |
| --- | --- |
| `src/core/Component.cpp` | 组件字段、默认值、数据键映射（`canonicalDataKey`）、显示格式 |
| `src/core/TemplateDocument.cpp` | `template.json` 结构、分辨率范围（16~4096）、保存规则 |
| `src/core/ScreenRenderer.cpp` | 坐标语义、绘制方式、资源加载路径 |
| `src/sensors/*.cpp` | 传感器数据键与单位（对应 `mcp/server.js` 的 `DATA_KEYS`） |
| `src/ui/TemplateMarketDialog.cpp` | 模板打包与上传接口 |
| `src/app/AppSettings.*` | 模板根目录 `dataRoot/templates` |

对照点：`mcp/server.js` 顶部 `DATA_KEYS`、`KEY_ALIASES`、`COMPONENT_TYPES`、`SHAPES` 即为文档表格的代码镜像。
