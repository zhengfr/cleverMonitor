# CleverMonitor 模板 MCP 服务器

零依赖的 MCP（Model Context Protocol）服务器，让 AI 客户端直接**读写、校验、打包** CleverMonitor 副屏模板。
实现只用 Node 内置模块（`fs` / `path` / `zlib` / `crypto`），不需要 `npm install`。

- 协议：JSON-RPC 2.0 over **stdio**（每行一个 JSON）
- 版本：`2024-11-05`
- 入口：`node server.js`（由 MCP 客户端拉起，不要手工交互运行）
- 环境：Node.js ≥ 16（验证环境 Node 26）

模板字段与语义见 [../AI-Template-Guide.md](../AI-Template-Guide.md)，那是本服务器行为的权威说明。

---

## 1. 客户端配置

把 `mcp-config.example.json` 里的片段合并到客户端配置，路径改成实际位置：

```json
{
  "mcpServers": {
    "clever-monitor-template": {
      "command": "node",
      "args": ["E:\\pcb\\电脑副屏\\clever-monitor-QT\\aiSupport\\mcp\\server.js"],
      "env": {
        "CLEVER_MONITOR_TEMPLATES": "E:\\pcb\\电脑副屏\\clever-monitor-QT\\data\\templates"
      }
    }
  }
}
```

说明：

- `CLEVER_MONITOR_TEMPLATES` 可省略，省略时默认取 `<本仓库>/data/templates`。
- **注意目录差异**：运行中的 CleverMonitor 读取的是 `<CleverMonitor.exe 所在目录>\data\templates`，
  与本仓库的 `data/templates` **不是同一个目录**。想让 AI 直接写到程序目录，就把
  `CLEVER_MONITOR_TEMPLATES` 指向 exe 同级 `data/templates`；否则生成后要手工把整个模板文件夹复制过去。
  程序每 3 秒检查一次模板目录，新增/删除模板或改写 `template.json` 后会自动刷新模板列表，无需重启。
- `command` 必须是 MCP 客户端能直接执行的可执行文件名（`node` 需在 PATH 中；
  若客户端不认 PATH，可写 `node.exe` 的绝对路径）。
- 各客户端位置：TRAE / Claude Desktop → `mcpServers` 配置（GUI 里“添加 MCP 服务器”等价）；
  Cursor → `~/.cursor/mcp.json`；Cline → 扩展的 MCP Servers 面板。字段名统一为 `mcpServers`。

### 手工自检（不经客户端）

```powershell
'{"jsonrpc":"2.0","id":1,"method":"initialize","params":{}}' |
  node "E:\pcb\电脑副屏\clever-monitor-QT\aiSupport\mcp\server.js"
```

预期返回 `serverInfo.name = clever-monitor-template`。

---

## 2. 工具清单

| 工具 | 作用 | 关键参数 |
| --- | --- | --- |
| `list_templates` | 列出模板根目录下所有模板（分辨率、组件数、是否有背景） | `root?` |
| `read_template` | 读取 `template.json` + 资源清单 + 校验结果 | `template` |
| `create_template` | 新建模板目录（空模板或示例骨架），生成纯色 `back.png` | `name`,`width`,`height`,`background?`,`scaffold?`,`overwrite?` |
| `apply_ops` | 增量操作：增删改组件、改层级、改分辨率、设背景、导入资源 | `template`,`operations[]`,`saveOnError?` |
| `write_template` | 用完整 JSON 覆盖写入（自动补 `id`、规范颜色、重写 `z`） | `template`,`document`,`force?` |
| `validate_template` | 校验并返回 `errors` / `warnings` | `template` |
| `list_data_keys` | 返回全部传感器数据键、单位、显示格式、旧键别名 | — |
| `package_template` | 打包 zip（UTF-8、不压缩）并给出模板中心上传接口 | `template`,`output?` |

`template` 既可传**模板目录名**（相对模板根目录），也可传**绝对路径**。

### `apply_ops` 支持的操作

| `op` | 必填字段 | 说明 |
| --- | --- | --- |
| `add` | `component` | 追加组件到最上层；自动补 `id`、`z`、颜色规范化 |
| `update` | `id` + `patch` | 局部修改字段（不能改 `id`/`z`） |
| `remove` | `id` | 删除组件 |
| `move` | `id`,`x?`,`y?` | 只改位置 |
| `reorder` | `id`,`index` | 调整层级 |
| `set_size` | `width`,`height` | 改分辨率（16~4096） |
| `set_background` | `color` | 生成对应尺寸的纯色 `back.png` |
| `set_background_image` | `file` | 复制指定图片为 `back.png`（不缩放） |
| `import_asset` | `file`，可选 `folder`/`as`/`overwrite` | 复制图片/字体到模板目录，返回相对路径 |

`apply_ops` / `write_template` 在保存前自动跑一遍校验：有 `error` 默认不写盘，返回校验结果；
确需写入时传 `saveOnError=true` / `force=true`。

---

## 3. 典型对话流程

```text
用户：按 800x480 做一个「赛博仪表」模板，左边环形 CPU 使用率，右边大字号温度，底部时间。

AI  :
1. list_templates                                → 确认已有哪些模板，避免重名
2. create_template {name, width:800, height:480, background:"#ff080b12"}
3. list_data_keys                                → 确认 cpu使用率 / cpu温度 等键名合法
4. apply_ops  → add shape 边框、文字标题、bar 进度条、data 数值……
5. validate_template                             → errors 必须为 0，逐条处理 warnings
6. （可选）package_template                      → 得到 zip 与上传 URL
```

AI 侧强约束（详见 `AI-Template-Guide.md`）：

- 模板分辨率必须与程序当前副屏分辨率一致，否则模板列表里看不到；
- `text`/`data` 的 `y` 是**文字基线**，不是顶部；
- `bar` 直接用 0~100 的键（使用率/湿度等），温度百分比用 `地区温度`；
- 整个模板最多 1 个 `anim` 组件（否则手机网页镜像会退化）。

---

## 4. 行为与安全边界

- 只读写**模板目录内**的文件：`resource`/`frames` 使用绝对路径或跳出目录的相对路径会被判定为不存在。
- 不删除模板目录，不修改 `config/settings.json`，不触碰设备通信与传感器逻辑。
- 修改模板后需要重新打开程序里的模板（或在「副屏配置」重新选择模板）才会加载新内容；
  `total.png` / `preview.png` 由程序保存时重新生成，本服务器不渲染画面。
- 上传模板中心只是给出接口信息，不会自动发网络请求。

---

## 5. 故障排查

| 现象 | 原因 / 处理 |
| --- | --- |
| 客户端里看不到 8 个工具 | `command` 路径错误或 node 不在 PATH；先用第 1 节的手工自检 |
| `模板目录不存在` | `template` 名字拼错，或 `CLEVER_MONITOR_TEMPLATES` 指向了别的目录 |
| 中文模板名乱码 | 客户端未按 UTF-8 解析 stdio；本服务器始终输出 UTF-8，无 BOM |
| `模板已存在` | `create_template` 默认不覆盖，需要显式传 `overwrite=true` |
| 校验全通过但程序里显示 `--` | 程序未重启/未重新选模板，或数据键仍需 `list_data_keys` 再核对 |
| 打包后上传被拒 | 打包用 `package_template`，不要把模板目录套多一层外层文件夹 |
| 程序里看不到 AI 生成的模板 | 写到了本仓库 `data/templates`，而不是 exe 同级 `data/templates`；或分辨率不匹配 | 复制模板文件夹到 exe 同级目录（或改 `CLEVER_MONITOR_TEMPLATES` 指向 exe 目录），对齐分辨率，重启/切分辨率重扫 |
