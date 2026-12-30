#!/usr/bin/env node
/*
 * CleverMonitor 模板 MCP 服务器（零依赖，stdio JSON-RPC 2.0）
 *
 * 用途：让任意支持 MCP 的 AI 客户端（TRAE / Claude Desktop / Cursor / Cline ...）
 *       直接读取、创建、修改、校验、打包 CleverMonitor 副屏模板。
 *
 * 运行：node server.js            （由 MCP 客户端拉起，不手工调用）
 * 文档：aiSupport/AI-Template-Guide.md（模板规范）、aiSupport/mcp/README.md（接入说明）
 */
'use strict';

const fs = require('fs');
const path = require('path');
const zlib = require('zlib');
const crypto = require('crypto');

const SERVER_NAME = 'clever-monitor-template';
const SERVER_VERSION = '1.0.0';
const PROTOCOL_VERSION = '2024-11-05';

const DEFAULT_TEMPLATES_ROOT = process.env.CLEVER_MONITOR_TEMPLATES
  ? path.resolve(process.env.CLEVER_MONITOR_TEMPLATES)
  : path.resolve(__dirname, '..', '..', 'data', 'templates');

const COMPONENT_TYPES = ['text', 'image', 'shape', 'bar', 'data', 'anim'];
const SHAPES = ['strokeRect', 'fillRect', 'strokeOval', 'fillOval', 'line'];
const ALIGNMENTS = ['left', 'center', 'right'];
const BAR_DIRECTIONS = ['horizontal', 'vertical'];
const BAR_STYLES = ['style1', 'style2'];

// 组件允许的字段（Component::toJson / fromJson）
const KNOWN_FIELDS = new Set([
  'id', 'type', 'x', 'y', 'z', 'width', 'height', 'name', 'content', 'font', 'fontSize',
  'alignment', 'color', 'stroke', 'strokeColor', 'unit', 'resource', 'stretch', 'frames',
  'interval', 'shape', 'arc', 'lineWidth', 'direction', 'style', 'borderWidth', 'borderColor'
]);

// 传感器数据键（与 src/sensors/*.cpp 输出、Component::displayText 一致）
const DATA_KEYS = [
  { key: 'cpu名称', unit: '', format: '文本', group: 'cpu' },
  { key: 'cpu使用率', unit: '%', format: '整数', group: 'cpu' },
  { key: 'cpu频率', unit: 'MHz', format: '整数', group: 'cpu' },
  { key: 'cpu温度', unit: '℃', format: '整数', group: 'cpu' },
  { key: 'cpu功耗', unit: 'W', format: '一位小数', group: 'cpu' },
  { key: '显卡名称', unit: '', format: '文本', group: 'gpu' },
  { key: '显卡使用率', unit: '%', format: '整数', group: 'gpu' },
  { key: '显卡温度', unit: '℃', format: '整数', group: 'gpu' },
  { key: '显卡频率', unit: 'MHz', format: '整数', group: 'gpu' },
  { key: '显卡功耗', unit: 'W', format: '一位小数', group: 'gpu' },
  { key: '显卡风扇转速', unit: '%', format: '整数', group: 'gpu' },
  { key: '游戏帧率', unit: 'FPS', format: '一位小数', group: 'gpu' },
  { key: '内存名称', unit: '', format: '文本', group: 'memory' },
  { key: '内存使用率', unit: '%', format: '整数', group: 'memory' },
  { key: '内存频率', unit: 'MHz', format: '整数', group: 'memory' },
  { key: 'memory.total', unit: 'MiB', format: '数值', group: 'memory' },
  { key: 'memory.used', unit: 'MiB', format: '数值', group: 'memory' },
  { key: '硬盘名称', unit: '', format: '文本', group: 'disk' },
  { key: '硬盘温度', unit: '℃', format: '整数', group: 'disk' },
  { key: '硬盘使用率', unit: '%', format: '整数', group: 'disk' },
  { key: 'disk.available', unit: 'MiB', format: '数值', group: 'disk' },
  { key: 'disks.count', unit: '个', format: '整数', group: 'disk' },
  { key: '网卡名称', unit: '', format: '文本', group: 'net' },
  { key: '网卡MAC', unit: '', format: '文本', group: 'net' },
  { key: '网卡IP', unit: '', format: '文本', group: 'net' },
  { key: '网卡子网掩码', unit: '', format: '文本', group: 'net' },
  { key: '网卡网关', unit: '', format: '文本', group: 'net' },
  { key: '网卡DNS', unit: '', format: '文本', group: 'net' },
  { key: '网卡连接速度', unit: '', format: '文本', group: 'net' },
  { key: '网卡类型', unit: '', format: '文本', group: 'net' },
  { key: '网络上行速度', unit: '自适应', format: 'K/s 或 M/s', group: 'net' },
  { key: '网络下行速度', unit: '自适应', format: 'K/s 或 M/s', group: 'net' },
  { key: '城市名称', unit: '', format: '文本', group: 'weather' },
  { key: '城市温度', unit: '℃', format: '整数', group: 'weather' },
  { key: '城市湿度', unit: '%', format: '整数', group: 'weather' },
  { key: '空气指数', unit: '', format: '优/良/中/差', group: 'weather' },
  { key: '天气情况', unit: '', format: '文本', group: 'weather' },
  { key: '年', unit: '', format: '四位', group: 'date' },
  { key: '月', unit: '', format: '两位', group: 'date' },
  { key: '日', unit: '', format: '两位', group: 'date' },
  { key: '时', unit: '', format: '两位', group: 'date' },
  { key: '分', unit: '', format: '两位', group: 'date' },
  { key: '秒', unit: '', format: '两位', group: 'date' },
  { key: '星期', unit: '', format: '星期一…星期日', group: 'date' },
  { key: '地区温度', unit: 'bar 专用', format: '0~100 归一化', group: 'weather' },
  { key: '地区湿度', unit: 'bar 专用', format: '0~100', group: 'weather' }
];

// 旧英文键 → 中文键（Component::canonicalDataKey 中的映射表）
const KEY_ALIASES = {
  'cpu.name': 'cpu名称', 'cpu.temp': 'cpu温度', 'cpu.clock': 'cpu频率',
  'cpu.usage': 'cpu使用率', 'cpu.power': 'cpu功耗',
  'gpu.name': '显卡名称', 'gpu.temp': '显卡温度', 'gpu.clock': '显卡频率',
  'gpu.usage': '显卡使用率', 'gpu.power': '显卡功耗', 'gpu.fan': '显卡风扇转速',
  'game.fps': '游戏帧率', 'memory.name': '内存名称', 'memory.usage': '内存使用率',
  'memory.clock': '内存频率', 'net.up': '网络上行速度', 'net.down': '网络下行速度',
  'date.year': '年', 'date.month': '月', 'date.day': '日', 'date.hour': '时',
  'date.minute': '分', 'date.second': '秒', 'date.week': '星期',
  'weather.city': '城市名称', 'weather.aqi': '空气指数',
  'weather.text': '天气情况', 'weather.temp': '城市温度', 'weather.humidity': '城市湿度'
};

const KNOWN_KEYS = new Set(DATA_KEYS.map((item) => item.key));

// ---------------------------------------------------------------- 基础工具

function fail(message) {
  const error = new Error(message);
  error.isToolError = true;
  return error;
}

function templatesRoot(override) {
  return override ? path.resolve(override) : DEFAULT_TEMPLATES_ROOT;
}

function resolveTemplateDir(template, rootOverride) {
  if (typeof template !== 'string' || !template.trim())
    throw fail('缺少 template 参数（模板目录名，或模板目录的绝对路径）');
  const value = template.trim();
  const looksLikePath = path.isAbsolute(value) || value.includes('/') || value.includes('\\');
  const dir = looksLikePath ? path.resolve(value) : path.join(templatesRoot(rootOverride), value);
  if (!fs.existsSync(dir) || !fs.statSync(dir).isDirectory())
    throw fail('模板目录不存在：' + dir);
  return dir;
}

function readTemplate(dir) {
  const file = path.join(dir, 'template.json');
  if (!fs.existsSync(file))
    throw fail('模板缺少 template.json：' + file);
  const raw = fs.readFileSync(file, 'utf8').replace(/^\uFEFF/, '');
  let doc;
  try {
    doc = JSON.parse(raw);
  } catch (error) {
    throw fail('template.json 不是合法 JSON：' + error.message);
  }
  return { file, doc };
}

function writeTemplate(dir, doc) {
  if (!fs.existsSync(dir)) fs.mkdirSync(dir, { recursive: true });
  if (Array.isArray(doc.components))
    doc.components.forEach((component, index) => { component.z = index; });
  const file = path.join(dir, 'template.json');
  fs.writeFileSync(file, JSON.stringify(doc, null, 2) + '\n', 'utf8');
  return file;
}

function listFiles(dir, base, out) {
  const current = base ? path.join(dir, base) : dir;
  const entries = fs.readdirSync(current, { withFileTypes: true });
  for (const entry of entries) {
    const relative = base ? base + '/' + entry.name : entry.name;
    if (entry.isDirectory()) listFiles(dir, relative, out);
    else out.push({ path: relative, size: fs.statSync(path.join(dir, relative)).size });
  }
  return out;
}

function uuid() {
  return crypto.randomUUID();
}

function isInt(value) {
  return typeof value === 'number' && Number.isInteger(value);
}

function normalizeColor(value) {
  if (typeof value !== 'string') return null;
  let text = value.trim().toLowerCase();
  if (/^#[0-9a-f]{3}$/.test(text)) {
    text = '#' + text[1] + text[1] + text[2] + text[2] + text[3] + text[3];
  }
  if (/^#[0-9a-f]{6}$/.test(text)) text = '#ff' + text.slice(1);
  if (/^#[0-9a-f]{8}$/.test(text))
    return { argb: text, a: parseInt(text.slice(1, 3), 16), r: parseInt(text.slice(3, 5), 16), g: parseInt(text.slice(5, 7), 16), b: parseInt(text.slice(7, 9), 16) };
  const named = {
    white: [255, 255, 255, 255], black: [0, 0, 0, 255], red: [255, 0, 0, 255],
    green: [0, 128, 0, 255], blue: [0, 0, 255, 255], gray: [128, 128, 128, 255],
    grey: [128, 128, 128, 255], yellow: [255, 255, 0, 255], cyan: [0, 255, 255, 255],
    magenta: [255, 0, 255, 255], orange: [255, 165, 0, 255], transparent: [0, 0, 0, 0]
  };
  if (named[text]) {
    const [r, g, b, a] = named[text];
    return { argb: '#' + [a, r, g, b].map((n) => n.toString(16).padStart(2, '0')).join(''), a, r, g, b };
  }
  return null;
}

function canonicalKey(name) {
  const text = String(name || '');
  const stripped = text.startsWith('bar.') ? text.slice(4) : text;
  return KEY_ALIASES[stripped] || stripped;
}

// ---------------------------------------------------------------- PNG（纯色背景）

let CRC_TABLE = null;

function crc32(buffer) {
  if (!CRC_TABLE) {
    CRC_TABLE = new Int32Array(256);
    for (let n = 0; n < 256; n++) {
      let c = n;
      for (let k = 0; k < 8; k++) c = c & 1 ? 0xedb88320 ^ (c >>> 1) : c >>> 1;
      CRC_TABLE[n] = c;
    }
  }
  let crc = -1;
  for (let i = 0; i < buffer.length; i++) crc = (crc >>> 8) ^ CRC_TABLE[(crc ^ buffer[i]) & 0xff];
  return (crc ^ -1) >>> 0;
}

function pngChunk(type, data) {
  const length = Buffer.alloc(4);
  length.writeUInt32BE(data.length, 0);
  const typeBuffer = Buffer.from(type, 'ascii');
  const crc = Buffer.alloc(4);
  crc.writeUInt32BE(crc32(Buffer.concat([typeBuffer, data])), 0);
  return Buffer.concat([length, typeBuffer, data, crc]);
}

function solidPng(width, height, color) {
  if (width * height > 12000000)
    throw fail('背景图过大（像素超过 1200 万），请改用已有图片或降低分辨率');
  const rowBytes = width * 4 + 1;
  const raw = Buffer.alloc(rowBytes * height);
  for (let y = 0; y < height; y++) {
    const offset = y * rowBytes;
    raw[offset] = 0;
    for (let x = 0; x < width; x++) {
      const pixel = offset + 1 + x * 4;
      raw[pixel] = color.r;
      raw[pixel + 1] = color.g;
      raw[pixel + 2] = color.b;
      raw[pixel + 3] = color.a;
    }
  }
  const ihdr = Buffer.alloc(13);
  ihdr.writeUInt32BE(width, 0);
  ihdr.writeUInt32BE(height, 4);
  ihdr[8] = 8;
  ihdr[9] = 6;
  ihdr[10] = 0;
  ihdr[11] = 0;
  ihdr[12] = 0;
  return Buffer.concat([
    Buffer.from([0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a]),
    pngChunk('IHDR', ihdr),
    pngChunk('IDAT', zlib.deflateSync(raw, { level: 6 })),
    pngChunk('IEND', Buffer.alloc(0))
  ]);
}

// ---------------------------------------------------------------- ZIP（store，不含压缩）

function zipDirectory(dir) {
  const files = listFiles(dir, '', []);
  const localParts = [];
  const centralParts = [];
  let offset = 0;
  for (const file of files) {
    const nameBuffer = Buffer.from(file.path, 'utf8');
    const data = fs.readFileSync(path.join(dir, file.path));
    const crc = crc32(data);
    const local = Buffer.alloc(30);
    local.writeUInt32LE(0x04034b50, 0);
    local.writeUInt16LE(20, 4);
    local.writeUInt16LE(0x0800, 6); // UTF-8 文件名
    local.writeUInt16LE(0, 8);      // 存储，不压缩
    local.writeUInt16LE(0, 10);
    local.writeUInt16LE(0, 12);
    local.writeUInt32LE(crc, 14);
    local.writeUInt32LE(data.length, 18);
    local.writeUInt32LE(data.length, 22);
    local.writeUInt16LE(nameBuffer.length, 26);
    local.writeUInt16LE(0, 28);
    localParts.push(local, nameBuffer, data);

    const central = Buffer.alloc(46);
    central.writeUInt32LE(0x02014b50, 0);
    central.writeUInt16LE(20, 4);
    central.writeUInt16LE(20, 6);
    central.writeUInt16LE(0x0800, 8);
    central.writeUInt16LE(0, 10);
    central.writeUInt16LE(0, 12);
    central.writeUInt16LE(0, 14);
    central.writeUInt32LE(crc, 16);
    central.writeUInt32LE(data.length, 20);
    central.writeUInt32LE(data.length, 24);
    central.writeUInt16LE(nameBuffer.length, 28);
    central.writeUInt16LE(0, 30);
    central.writeUInt16LE(0, 32);
    central.writeUInt16LE(0, 34);
    central.writeUInt16LE(0, 36);
    central.writeUInt32LE(0, 38);
    central.writeUInt32LE(offset, 42);
    centralParts.push(central, nameBuffer);

    offset += local.length + nameBuffer.length + data.length;
  }
  const centralBuffer = Buffer.concat(centralParts);
  const end = Buffer.alloc(22);
  end.writeUInt32LE(0x06054b50, 0);
  end.writeUInt16LE(0, 4);
  end.writeUInt16LE(0, 6);
  end.writeUInt16LE(files.length, 8);
  end.writeUInt16LE(files.length, 10);
  end.writeUInt32LE(centralBuffer.length, 12);
  end.writeUInt32LE(offset, 16);
  end.writeUInt16LE(0, 20);
  return { buffer: Buffer.concat([Buffer.concat(localParts), centralBuffer, end]), fileCount: files.length };
}

// ---------------------------------------------------------------- 校验

function estimateTextWidth(text, fontSize) {
  let width = 0;
  for (const char of String(text)) {
    width += char.codePointAt(0) > 0x2e80 ? fontSize : fontSize * 0.55;
  }
  return Math.round(width);
}

function validateDocument(doc, dir) {
  const errors = [];
  const warnings = [];
  if (!doc || typeof doc !== 'object' || Array.isArray(doc)) {
    errors.push('根节点必须是 JSON 对象');
    return { errors, warnings };
  }
  if (doc.version !== 1) warnings.push('version 应为 1，当前为 ' + JSON.stringify(doc.version));
  if (!isInt(doc.width) || !isInt(doc.height)) {
    errors.push('width / height 必须是整数');
    return { errors, warnings };
  }
  if (doc.width < 16 || doc.height < 16 || doc.width > 4096 || doc.height > 4096)
    errors.push('分辨率超出 16×16 ~ 4096×4096，程序会拒绝加载');
  if (!Array.isArray(doc.components)) {
    errors.push('components 必须是数组');
    return { errors, warnings };
  }
  if (doc.components.length > 120)
    warnings.push('组件数量 ' + doc.components.length + ' 过多，会影响刷新率与 CPU 占用');

  const seenIds = new Set();
  const resourceExists = (relative) => {
    if (typeof relative !== 'string' || !relative) return false;
    const cleaned = relative.replace(/\\/g, '/');
    if (path.isAbsolute(cleaned)) return false;
    const full = path.resolve(dir, cleaned);
    const root = path.resolve(dir);
    if (!full.startsWith(root + path.sep) && full !== root) return false;
    return fs.existsSync(full);
  };

  let animCount = 0;
  doc.components.forEach((component, index) => {
    const label = '组件 #' + index + (component && component.id ? ' (' + component.id + ')' : '');
    if (!component || typeof component !== 'object' || Array.isArray(component)) {
      errors.push(label + '：不是对象，模板会加载失败');
      return;
    }
    const type = component.type;
    if (!COMPONENT_TYPES.includes(type)) {
      errors.push(label + '：未知组件类型 ' + JSON.stringify(type) + '，模板会加载失败');
      return;
    }
    Object.keys(component).forEach((field) => {
      if (!KNOWN_FIELDS.has(field))
        warnings.push(label + '：未知字段 ' + JSON.stringify(field) + '，程序会忽略（是否拼错？）');
    });
    if (component.id !== undefined) {
      if (typeof component.id !== 'string' || !component.id) warnings.push(label + '：id 为空，加载时会自动生成');
      else if (seenIds.has(component.id)) errors.push(label + '：id 重复，编辑器会出现两个相同组件');
      else seenIds.add(component.id);
    }
    ['x', 'y', 'width', 'height', 'z', 'arc', 'lineWidth', 'borderWidth', 'interval', 'fontSize']
      .forEach((field) => {
        if (component[field] !== undefined && !isInt(component[field]))
          warnings.push(label + '：' + field + ' 不是整数，会被截断');
      });
    if (component.width !== undefined && component.width < 0) errors.push(label + '：width 不能为负');
    if (component.height !== undefined && component.height < 0) errors.push(label + '：height 不能为负');
    if (component.fontSize !== undefined && component.fontSize < 1) errors.push(label + '：fontSize 必须 ≥ 1');
    if (component.interval !== undefined && component.interval < 0) errors.push(label + '：interval 不能为负');

    ['color', 'strokeColor', 'borderColor'].forEach((field) => {
      if (component[field] !== undefined && !normalizeColor(component[field]))
        warnings.push(label + '：' + field + ' 不是合法颜色（需 #AARRGGBB / #RRGGBB / 颜色名），会回退默认色');
    });

    const width = isInt(component.width) ? component.width : 0;
    const height = isInt(component.height) ? component.height : 0;
    const x = isInt(component.x) ? component.x : 0;
    const y = isInt(component.y) ? component.y : 0;

    if (type === 'text' || type === 'data') {
      if (component.alignment !== undefined && !ALIGNMENTS.includes(component.alignment))
        warnings.push(label + '：alignment 只能是 left/center/right');
      const fontSize = isInt(component.fontSize) ? component.fontSize : 20;
      // data 的文本长度按典型数值（5 位数字）估算，避免把正常的大字号数值误判为越界
      const content = type === 'text' ? String(component.content || '') : '00000';
      if (type === 'text' && !component.content) warnings.push(label + '：text 组件没有 content，画面上不显示');
      const textWidth = estimateTextWidth(content, fontSize);
      const alignment = component.alignment || 'left';
      const left = alignment === 'center' ? x - textWidth / 2 : alignment === 'right' ? x - textWidth : x;
      const top = y - fontSize * 0.8;
      if (top < -2 || left < -2 || left + textWidth > doc.width + 2 || y > doc.height)
        warnings.push(label + '：文字估算范围 (' + Math.round(left) + ',' + Math.round(top) + ') ~ ('
          + Math.round(left + textWidth) + ',' + Math.round(y) + ') 超出画布或贴边，请复核坐标');
    }

    if (type === 'data' || type === 'bar') {
      const name = String(component.name || '');
      if (!name) errors.push(label + '：' + type + ' 缺少 name（数据键），会一直显示 --');
      else if (!KNOWN_KEYS.has(canonicalKey(name))) {
        warnings.push(label + '：数据键 "' + name + '" 不在已知列表，会显示 --');
      } else if (KEY_ALIASES[name]) {
        warnings.push(label + '：数据键 "' + name + '" 是旧英文键，建议改为 "' + KEY_ALIASES[name] + '"');
      }
    }

    if (type === 'bar') {
      if (component.direction !== undefined && !BAR_DIRECTIONS.includes(component.direction))
        warnings.push(label + '：direction 只能是 horizontal/vertical');
      if (component.style !== undefined && !BAR_STYLES.includes(component.style))
        warnings.push(label + '：style 只能是 style1/style2');
      if (component.direction === 'vertical' && (x + height > doc.width || y + width > doc.height))
        warnings.push(label + '：垂直进度条宽高互换后超出画布（视觉宽=height，视觉高=width）');
      else if (component.direction !== 'vertical' && (x + width > doc.width || y + height > doc.height))
        warnings.push(label + '：进度条超出画布');
    }

    if (type === 'shape') {
      if (component.shape !== undefined && !SHAPES.includes(component.shape))
        warnings.push(label + '：未知 shape "' + component.shape + '"，此组件不会被绘制');
      if (component.shape === 'line') {
        if (x < 0 || y < 0 || width > doc.width || height > doc.height)
          warnings.push(label + '：line 的 (width,height) 是终点坐标，当前终点超出画布');
      } else if (x < 0 || y < 0 || x + width > doc.width || y + height > doc.height) {
        warnings.push(label + '：形状超出画布（x+width=' + (x + width) + '，y+height=' + (y + height) + '）');
      }
    }

    if (type === 'image' || type === 'anim') {
      if (x + width > doc.width || y + height > doc.height)
        warnings.push(label + '：绘制区域超出画布');
    }

    if (type === 'image') {
      if (!component.resource) errors.push(label + '：image 缺少 resource，不会显示任何内容');
      else if (!resourceExists(component.resource))
        warnings.push(label + '：resource "' + component.resource + '" 文件不存在，不会显示');
    }

    if (type === 'anim') {
      animCount += 1;
      if (!Array.isArray(component.frames) || component.frames.length < 2)
        errors.push(label + '：anim 需要至少 2 帧 frames');
      else {
        const missing = component.frames.filter((frame) => !resourceExists(frame));
        if (missing.length) warnings.push(label + '：以下帧文件不存在：' + missing.join(', '));
      }
      if (isInt(component.interval) && component.interval > 0 && component.interval < 30)
        warnings.push(label + '：interval=' + component.interval + 'ms 过快，会拉高 CPU 占用');
      if (component.interval === 0) warnings.push(label + '：interval=0 时动画不会推进');
    }
  });

  if (animCount > 1)
    warnings.push('模板含 ' + animCount + ' 个 anim 组件：手机网页镜像会退化为逐帧推送，建议合并为 1 个');
  doc.components.forEach((component, index) => {
    if (component && component.z !== undefined && isInt(component.z) && component.z !== index)
      warnings.push('组件 #' + index + ' 的 z=' + component.z + '，保存时会被重写为 ' + index);
  });
  return { errors: [...new Set(errors)], warnings: [...new Set(warnings)] };
}

// ---------------------------------------------------------------- 组件规范化

function normalizeComponentInput(input) {
  if (!input || typeof input !== 'object' || Array.isArray(input))
    throw fail('component 必须是对象');
  const component = Object.assign({}, input);
  if (component.type === undefined) throw fail('component.type 必填（text/image/shape/bar/data/anim）');
  if (!COMPONENT_TYPES.includes(component.type))
    throw fail('component.type 非法：' + component.type);
  if (!component.id) component.id = uuid();
  if (component.x === undefined) component.x = 0;
  if (component.y === undefined) component.y = 0;
  if (component.width === undefined) component.width = component.type === 'bar' ? 180 : 100;
  if (component.height === undefined) component.height = component.type === 'bar' ? 18 : component.type === 'image' || component.type === 'anim' ? 100 : 40;
  ['color', 'strokeColor', 'borderColor'].forEach((field) => {
    if (component[field] === undefined) return;
    const color = normalizeColor(component[field]);
    if (!color) throw fail(field + ' 不是合法颜色：' + component[field]);
    component[field] = color.argb;
  });
  if (component.type === 'data' || component.type === 'bar') {
    if (!component.name) throw fail(component.type + ' 组件必须提供 name（数据键）');
  }
  if (component.type === 'image' && !component.resource) throw fail('image 组件必须提供 resource');
  if (component.type === 'anim' && (!Array.isArray(component.frames) || component.frames.length < 2))
    throw fail('anim 组件必须提供至少 2 帧 frames');
  if (component.type === 'shape' && component.shape === undefined) component.shape = 'strokeRect';
  if (component.type === 'bar') {
    if (component.direction === undefined) component.direction = 'horizontal';
    if (component.style === undefined) component.style = 'style1';
    if (component.borderWidth === undefined) component.borderWidth = 1;
    if (component.borderColor === undefined) component.borderColor = '#ff808080';
  }
  return component;
}

function findComponent(doc, id) {
  if (!id) throw fail('该操作需要 id');
  const index = doc.components.findIndex((component) => component && component.id === id);
  if (index < 0) throw fail('找不到 id 为 ' + id + ' 的组件');
  return index;
}

function applyOperations(doc, dir, operations) {
  if (!Array.isArray(operations) || !operations.length)
    throw fail('operations 必须是非空数组');
  const results = [];
  for (const operation of operations) {
    if (!operation || typeof operation !== 'object') throw fail('operations 的元素必须是对象');
    const op = String(operation.op || '').trim();
    switch (op) {
      case 'add': {
        const component = normalizeComponentInput(operation.component);
        component.z = doc.components.length;
        doc.components.push(component);
        results.push({ op, id: component.id, index: doc.components.length - 1 });
        break;
      }
      case 'update': {
        const index = findComponent(doc, operation.id);
        const patch = Object.assign({}, operation.patch || operation.component || {});
        if (!patch || typeof patch !== 'object') throw fail('update 需要 patch 对象');
        delete patch.id;
        delete patch.z;
        if (patch.color !== undefined) {
          const color = normalizeColor(patch.color);
          if (!color) throw fail('color 非法：' + patch.color);
          patch.color = color.argb;
        }
        doc.components[index] = Object.assign({}, doc.components[index], patch);
        results.push({ op, id: operation.id, index });
        break;
      }
      case 'remove': {
        const index = findComponent(doc, operation.id);
        doc.components.splice(index, 1);
        results.push({ op, id: operation.id, index });
        break;
      }
      case 'move': {
        const index = findComponent(doc, operation.id);
        if (isInt(operation.x)) doc.components[index].x = operation.x;
        if (isInt(operation.y)) doc.components[index].y = operation.y;
        results.push({ op, id: operation.id, x: doc.components[index].x, y: doc.components[index].y });
        break;
      }
      case 'reorder': {
        const index = findComponent(doc, operation.id);
        const target = operation.index;
        if (!isInt(target) || target < 0 || target >= doc.components.length)
          throw fail('reorder 的 index 必须在 0 ~ ' + (doc.components.length - 1) + ' 之间');
        const [component] = doc.components.splice(index, 1);
        doc.components.splice(target, 0, component);
        results.push({ op, id: operation.id, index: target });
        break;
      }
      case 'set_size': {
        if (!isInt(operation.width) || !isInt(operation.height))
          throw fail('set_size 需要整数 width/height');
        if (operation.width < 16 || operation.height < 16 || operation.width > 4096 || operation.height > 4096)
          throw fail('分辨率必须在 16×16 ~ 4096×4096 之间');
        doc.width = operation.width;
        doc.height = operation.height;
        results.push({ op, width: doc.width, height: doc.height });
        break;
      }
      case 'set_background': {
        const color = normalizeColor(operation.color || '#ff0c141e');
        if (!color) throw fail('set_background 的 color 非法');
        fs.writeFileSync(path.join(dir, 'back.png'), solidPng(doc.width, doc.height, color));
        results.push({ op, color: color.argb, file: 'back.png' });
        break;
      }
      case 'set_background_image': {
        if (!operation.file) throw fail('set_background_image 需要 file');
        const source = path.resolve(operation.file);
        if (!fs.existsSync(source)) throw fail('背景图不存在：' + source);
        fs.copyFileSync(source, path.join(dir, 'back.png'));
        results.push({ op, file: 'back.png', source });
        break;
      }
      case 'import_asset': {
        if (!operation.file) throw fail('import_asset 需要 file');
        const source = path.resolve(operation.file);
        if (!fs.existsSync(source)) throw fail('资源文件不存在：' + source);
        const folder = String(operation.folder || (operation.as ? path.dirname(operation.as) : 'images')).replace(/^[\\/]+|[\\/]+$/g, '');
        const targetDir = path.join(dir, folder);
        fs.mkdirSync(targetDir, { recursive: true });
        let fileName = operation.as ? path.basename(operation.as) : path.basename(source);
        if (fs.existsSync(path.join(targetDir, fileName)) && !operation.overwrite)
          fileName = path.basename(source, path.extname(source)) + '_' + crypto.randomBytes(3).toString('hex') + path.extname(source);
        fs.copyFileSync(source, path.join(targetDir, fileName));
        const relative = (folder ? folder + '/' : '') + fileName;
        results.push({ op, resource: relative });
        break;
      }
      default:
        throw fail('未知操作 op="' + op + '"（支持 add/update/remove/move/reorder/set_size/set_background/set_background_image/import_asset）');
    }
  }
  return results;
}

// ---------------------------------------------------------------- 工具实现

function toolListTemplates(args) {
  const root = templatesRoot(args && args.root);
  if (!fs.existsSync(root)) throw fail('模板根目录不存在：' + root);
  const entries = fs.readdirSync(root, { withFileTypes: true }).filter((entry) => entry.isDirectory());
  const templates = [];
  for (const entry of entries) {
    const dir = path.join(root, entry.name);
    const file = path.join(dir, 'template.json');
    if (!fs.existsSync(file)) continue;
    try {
      const doc = JSON.parse(fs.readFileSync(file, 'utf8').replace(/^\uFEFF/, ''));
      templates.push({
        name: entry.name,
        title: doc.name || entry.name,
        width: doc.width,
        height: doc.height,
        components: Array.isArray(doc.components) ? doc.components.length : 0,
        hasBackground: fs.existsSync(path.join(dir, 'back.png')),
        directory: dir
      });
    } catch (error) {
      templates.push({ name: entry.name, directory: dir, error: 'template.json 解析失败：' + error.message });
    }
  }
  return { root, total: templates.length, templates };
}

function toolReadTemplate(args) {
  const dir = resolveTemplateDir(args.template, args.root);
  const { doc } = readTemplate(dir);
  return {
    directory: dir,
    document: doc,
    files: listFiles(dir, '', []),
    validation: validateDocument(doc, dir)
  };
}

function toolCreateTemplate(args) {
  const root = templatesRoot(args.root);
  const name = String(args.name || '').trim();
  if (!name) throw fail('name 必填');
  if (/[\\/:*?"<>|]/.test(name)) throw fail('模板名不能包含 \\ / : * ? " < > |');
  const dir = path.join(root, name);
  if (fs.existsSync(dir) && !args.overwrite)
    throw fail('模板已存在：' + dir + '（如需覆盖请传 overwrite=true）');
  const width = isInt(args.width) ? args.width : 480;
  const height = isInt(args.height) ? args.height : 320;
  if (width < 16 || height < 16 || width > 4096 || height > 4096)
    throw fail('分辨率必须在 16×16 ~ 4096×4096 之间');

  const doc = { version: 1, name, width, height, components: [] };
  if (args.scaffold) {
    const title = normalizeComponentInput({ type: 'text', x: 24, y: 48, fontSize: 26, content: 'CLEVER MONITOR', color: '#ff50d2ff' });
    const usage = normalizeComponentInput({ type: 'data', x: 24, y: 108, fontSize: 24, name: 'cpu使用率', unit: true, color: '#ffffffff' });
    const bar = normalizeComponentInput({
      type: 'bar', x: 24, y: 120, width: 260, height: 18, name: 'cpu使用率',
      arc: 6, color: '#ff50d2ff', borderColor: '#ff324655'
    });
    doc.components.push(title, usage, bar);
  }
  fs.mkdirSync(dir, { recursive: true });
  const color = normalizeColor(args.background || '#ff0c141e');
  if (!color) throw fail('background 必须是颜色值，例如 #ff0c141e');
  fs.writeFileSync(path.join(dir, 'back.png'), solidPng(width, height, color));
  writeTemplate(dir, doc);
  return {
    directory: dir,
    document: doc,
    background: color.argb,
    next: '用 apply_ops 添加组件，或 write_template 整体写入；完成后运行 validate_template 自检'
  };
}

function toolApplyOps(args) {
  const dir = resolveTemplateDir(args.template, args.root);
  const { doc } = readTemplate(dir);
  if (!Array.isArray(doc.components)) doc.components = [];
  const results = applyOperations(doc, dir, args.operations);
  const validation = validateDocument(doc, dir);
  if (validation.errors.length && !args.saveOnError)
    return { saved: false, results, validation, hint: '存在错误未保存；修正后重试，或传 saveOnError=true 强制保存' };
  const file = writeTemplate(dir, doc);
  return { saved: true, file, results, validation, componentCount: doc.components.length };
}

function toolWriteTemplate(args) {
  const dir = resolveTemplateDir(args.template, args.root);
  const document = args.document;
  if (!document || typeof document !== 'object' || Array.isArray(document))
    throw fail('document 必须是模板 JSON 对象');
  const normalized = Object.assign({}, document);
  if (normalized.version === undefined) normalized.version = 1;
  if (!Array.isArray(normalized.components)) throw fail('document.components 必须是数组');
  normalized.components = normalized.components.map((component) => normalizeComponentInput(component));
  const validation = validateDocument(normalized, dir);
  if (validation.errors.length && !args.force)
    return { saved: false, validation, hint: '存在错误未保存；修正后重试，或传 force=true 强制保存' };
  const file = writeTemplate(dir, normalized);
  return { saved: true, file, validation, componentCount: normalized.components.length };
}

function toolValidateTemplate(args) {
  const dir = resolveTemplateDir(args.template, args.root);
  const { doc } = readTemplate(dir);
  const validation = validateDocument(doc, dir);
  return {
    directory: dir,
    ok: validation.errors.length === 0,
    errors: validation.errors,
    warnings: validation.warnings,
    components: Array.isArray(doc.components) ? doc.components.length : 0,
    size: { width: doc.width, height: doc.height }
  };
}

function toolListDataKeys() {
  const groups = {};
  for (const item of DATA_KEYS) {
    if (!groups[item.group]) groups[item.group] = [];
    groups[item.group].push(item);
  }
  return {
    note: 'data/bar 组件的 name 必须使用下列键；bar 取数值并按 0~100 截断作为百分比',
    keys: DATA_KEYS,
    groups,
    aliases: KEY_ALIASES,
    barFriendly: ['cpu使用率', '显卡使用率', '内存使用率', '显卡风扇转速', '城市湿度', '地区温度', '地区湿度']
  };
}

function toolPackageTemplate(args) {
  const dir = resolveTemplateDir(args.template, args.root);
  const { doc } = readTemplate(dir);
  const { buffer, fileCount } = zipDirectory(dir);
  const output = args.output
    ? path.resolve(args.output)
    : path.join(path.dirname(dir), path.basename(dir) + '.zip');
  fs.mkdirSync(path.dirname(output), { recursive: true });
  fs.writeFileSync(output, buffer);
  const resolution = doc.width + 'x' + doc.height;
  return {
    output,
    bytes: buffer.length,
    fileCount,
    resolution,
    upload: {
      method: 'POST',
      url: 'https://pcbneo.com/cleverMonitor/api/templates/upload?name='
        + encodeURIComponent(doc.name || path.basename(dir)) + '&author=<作者>&resolution=' + resolution,
      contentType: 'application/octet-stream',
      body: 'zip 文件二进制内容'
    }
  };
}

// ---------------------------------------------------------------- 工具注册

const TOOLS = [
  {
    name: 'list_templates',
    description: '列出模板根目录下所有模板（名称、分辨率、组件数、是否有背景图）。默认根目录为 CleverMonitor 的 data/templates。',
    inputSchema: {
      type: 'object',
      properties: { root: { type: 'string', description: '可选，自定义模板根目录绝对路径' } }
    },
    handler: toolListTemplates
  },
  {
    name: 'read_template',
    description: '读取一个模板的 template.json、资源文件列表和校验结果。template 可传模板目录名或绝对路径。',
    inputSchema: {
      type: 'object',
      properties: {
        template: { type: 'string', description: '模板目录名（如 "我的模板"）或绝对路径' },
        root: { type: 'string', description: '可选，模板根目录' }
      },
      required: ['template']
    },
    handler: toolReadTemplate
  },
  {
    name: 'create_template',
    description: '新建模板目录，写入空 template.json 与纯色 back.png。scaffold=true 时附带标题/数值/进度条示例组件。',
    inputSchema: {
      type: 'object',
      properties: {
        name: { type: 'string', description: '模板名（即目录名）' },
        width: { type: 'integer', description: '画布宽 16~4096，需与副屏分辨率一致' },
        height: { type: 'integer', description: '画布高 16~4096' },
        background: { type: 'string', description: '背景色 #AARRGGBB，默认 #ff0c141e' },
        scaffold: { type: 'boolean', description: '是否附带示例组件' },
        overwrite: { type: 'boolean', description: '已存在时是否覆盖' },
        root: { type: 'string', description: '可选，模板根目录' }
      },
      required: ['name', 'width', 'height']
    },
    handler: toolCreateTemplate
  },
  {
    name: 'apply_ops',
    description: '对一个已有模板执行增量操作（增删改组件、调整层级、改分辨率、设背景、导入图片/字体），保存前自动校验。',
    inputSchema: {
      type: 'object',
      properties: {
        template: { type: 'string', description: '模板目录名或绝对路径' },
        operations: {
          type: 'array',
          description: '操作数组：add/update/remove/move/reorder/set_size/set_background/set_background_image/import_asset',
          items: {
            type: 'object',
            properties: {
              op: { type: 'string', enum: ['add', 'update', 'remove', 'move', 'reorder', 'set_size', 'set_background', 'set_background_image', 'import_asset'] },
              id: { type: 'string', description: 'update/remove/move/reorder 必填' },
              component: { type: 'object', description: 'add 的组件定义' },
              patch: { type: 'object', description: 'update 的字段补丁' },
              x: { type: 'integer' }, y: { type: 'integer' },
              index: { type: 'integer', description: 'reorder 的目标位置' },
              width: { type: 'integer' }, height: { type: 'integer' },
              color: { type: 'string' }, file: { type: 'string' },
              folder: { type: 'string' }, as: { type: 'string' }, overwrite: { type: 'boolean' }
            },
            required: ['op']
          }
        },
        saveOnError: { type: 'boolean', description: '校验存在 error 时仍强制保存（默认 false）' },
        root: { type: 'string' }
      },
      required: ['template', 'operations']
    },
    handler: toolApplyOps
  },
  {
    name: 'write_template',
    description: '用完整 JSON 覆盖写入 template.json（自动补 id、规范化颜色、按数组顺序重写 z 层级），保存前自动校验。',
    inputSchema: {
      type: 'object',
      properties: {
        template: { type: 'string', description: '模板目录名或绝对路径' },
        document: { type: 'object', description: '完整模板 JSON：{version,name,width,height,components[]}' },
        force: { type: 'boolean', description: '校验存在 error 时仍强制保存（默认 false）' },
        root: { type: 'string' }
      },
      required: ['template', 'document']
    },
    handler: toolWriteTemplate
  },
  {
    name: 'validate_template',
    description: '校验模板：分辨率范围、组件类型/ID、数据键是否存在、资源文件是否缺失、坐标越界、动画与性能问题。',
    inputSchema: {
      type: 'object',
      properties: {
        template: { type: 'string', description: '模板目录名或绝对路径' },
        root: { type: 'string' }
      },
      required: ['template']
    },
    handler: toolValidateTemplate
  },
  {
    name: 'list_data_keys',
    description: '返回所有可用传感器数据键、单位、显示格式、旧英文键别名，以及适合做进度条（bar）的键。',
    inputSchema: { type: 'object', properties: {} },
    handler: toolListDataKeys
  },
  {
    name: 'package_template',
    description: '把模板目录打包成 zip（UTF-8 文件名、不压缩），返回可直接用于模板中心上传的接口信息。',
    inputSchema: {
      type: 'object',
      properties: {
        template: { type: 'string', description: '模板目录名或绝对路径' },
        output: { type: 'string', description: '可选，zip 输出绝对路径；默认与模板目录同级' },
        root: { type: 'string' }
      },
      required: ['template']
    },
    handler: toolPackageTemplate
  }
];

// ---------------------------------------------------------------- JSON-RPC

function send(message) {
  process.stdout.write(JSON.stringify(message) + '\n');
}

function reply(id, result) {
  send({ jsonrpc: '2.0', id, result });
}

function replyError(id, code, message) {
  send({ jsonrpc: '2.0', id, error: { code, message } });
}

function handleRequest(request) {
  const method = request.method;
  const id = request.id;
  if (method === 'initialize') {
    reply(id, {
      protocolVersion: PROTOCOL_VERSION,
      capabilities: { tools: { listChanged: false } },
      serverInfo: { name: SERVER_NAME, version: SERVER_VERSION },
      instructions: 'CleverMonitor 副屏模板工具。先读 aiSupport/AI-Template-Guide.md 了解字段语义，'
        + '再用 list_templates / read_template / apply_ops / validate_template 操作模板。'
        + '文字组件的 y 是基线不是顶部；模板分辨率必须与副屏设置一致。'
    });
    return;
  }
  if (method === 'ping') { reply(id, {}); return; }
  if (method === 'tools/list') {
    reply(id, {
      tools: TOOLS.map((tool) => ({
        name: tool.name,
        description: tool.description,
        inputSchema: tool.inputSchema
      }))
    });
    return;
  }
  if (method === 'tools/call') {
    const params = request.params || {};
    const tool = TOOLS.find((item) => item.name === params.name);
    if (!tool) { replyError(id, -32602, '未知工具：' + params.name); return; }
    let result;
    try {
      result = tool.handler(params.arguments || {});
    } catch (error) {
      send({
        jsonrpc: '2.0',
        id,
        result: {
          isError: true,
          content: [{ type: 'text', text: '错误：' + (error.message || String(error)) }]
        }
      });
      return;
    }
    reply(id, {
      content: [{ type: 'text', text: JSON.stringify(result, null, 2) }],
      isError: false
    });
    return;
  }
  if (method && method.startsWith('notifications/')) return;
  if (method === 'resources/list') { reply(id, { resources: [] }); return; }
  if (method === 'prompts/list') { reply(id, { prompts: [] }); return; }
  if (id !== undefined) replyError(id, -32601, '不支持的方法：' + method);
}

function handleLine(line) {
  let request;
  try {
    request = JSON.parse(line);
  } catch (error) {
    replyError(null, -32700, 'JSON 解析失败：' + error.message);
    return;
  }
  if (Array.isArray(request)) {
    request.forEach(handleRequest);
    return;
  }
  handleRequest(request);
}

let buffer = '';
process.stdin.setEncoding('utf8');
process.stdin.on('data', (chunk) => {
  buffer += chunk;
  let index = buffer.indexOf('\n');
  while (index >= 0) {
    const line = buffer.slice(0, index).trim();
    buffer = buffer.slice(index + 1);
    if (line) handleLine(line);
    index = buffer.indexOf('\n');
  }
});
process.stdin.on('end', () => process.exit(0));
