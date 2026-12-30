import com.shsoft.component.AnimComponent;
import com.shsoft.component.BarComponent;
import com.shsoft.component.BaseComponent;
import com.shsoft.component.DataComponent;
import com.shsoft.component.ImageComponent;
import com.shsoft.component.ShapeComponent;
import com.shsoft.component.TextComponent;
import javafx.scene.paint.Color;

import javax.imageio.ImageIO;
import java.awt.image.BufferedImage;
import java.io.BufferedInputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.ObjectInputStream;
import java.nio.charset.StandardCharsets;
import java.nio.file.FileVisitResult;
import java.nio.file.Files;
import java.nio.file.LinkOption;
import java.nio.file.Path;
import java.nio.file.Paths;
import java.nio.file.SimpleFileVisitor;
import java.nio.file.StandardCopyOption;
import java.nio.file.StandardOpenOption;
import java.nio.file.attribute.BasicFileAttributes;
import java.util.ArrayList;
import java.util.Collections;
import java.util.Comparator;
import java.util.HashMap;
import java.util.HashSet;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Map;
import java.util.Set;
import java.util.UUID;
import java.util.zip.ZipEntry;
import java.util.zip.ZipInputStream;

/** 将旧 Java 序列化模板转换到全新目录；Qt 主程序不依赖本工具。 */
public final class TemplateConverter {
    private static final int MAX_ZIP_ENTRIES = 10000;
    private static final long MAX_ZIP_FILE_BYTES = 64L * 1024L * 1024L;
    private static final long MAX_ZIP_TOTAL_BYTES = 512L * 1024L * 1024L;
    private static final Map<String, String> DATA_KEYS = new HashMap<String, String>();
    private static final Map<String, String> ALIGNMENTS = new HashMap<String, String>();
    private static final Map<String, String> SHAPES = new HashMap<String, String>();

    static {
        DATA_KEYS.put("cpu名称", "cpu名称");
        DATA_KEYS.put("cpu温度", "cpu温度");
        DATA_KEYS.put("cpu频率", "cpu频率");
        DATA_KEYS.put("cpu使用率", "cpu使用率");
        DATA_KEYS.put("cpu功耗", "cpu功耗");
        DATA_KEYS.put("显卡名称", "显卡名称");
        DATA_KEYS.put("显卡温度", "显卡温度");
        DATA_KEYS.put("显卡频率", "显卡频率");
        DATA_KEYS.put("显卡使用率", "显卡使用率");
        DATA_KEYS.put("显卡功耗", "显卡功耗");
        DATA_KEYS.put("显卡风扇转速", "显卡风扇转速");
        DATA_KEYS.put("游戏帧率", "游戏帧率");
        DATA_KEYS.put("内存名称", "内存名称");
        DATA_KEYS.put("内存使用率", "内存使用率");
        DATA_KEYS.put("内存频率", "内存频率");
        DATA_KEYS.put("网络上行速度", "网络上行速度");
        DATA_KEYS.put("网络下行速度", "网络下行速度");
        DATA_KEYS.put("年", "年");
        DATA_KEYS.put("月", "月");
        DATA_KEYS.put("日", "日");
        DATA_KEYS.put("时", "时");
        DATA_KEYS.put("分", "分");
        DATA_KEYS.put("秒", "秒");
        DATA_KEYS.put("星期", "星期");
        DATA_KEYS.put("城市温度", "城市温度");
        DATA_KEYS.put("地区温度", "地区温度");
        DATA_KEYS.put("城市湿度", "城市湿度");
        DATA_KEYS.put("地区湿度", "地区湿度");
        DATA_KEYS.put("城市名称", "城市名称");
        DATA_KEYS.put("空气指数", "空气指数");
        DATA_KEYS.put("天气情况", "天气情况");
        ALIGNMENTS.put("左对齐", "left");
        ALIGNMENTS.put("居中", "center");
        ALIGNMENTS.put("右对齐", "right");
        SHAPES.put("直线", "line");
        SHAPES.put("空心矩形", "strokeRect");
        SHAPES.put("实心矩形", "fillRect");
        SHAPES.put("空心椭圆", "strokeOval");
        SHAPES.put("实心椭圆", "fillOval");
    }

    private TemplateConverter() {}

    public static void main(String[] args) {
        if (args.length != 2) {
            System.err.println("用法：TemplateConverter <旧模板目录或zip> <全新输出目录>");
            System.exit(2);
        }
        try {
            new TemplateConverter().run(Paths.get(args[0]), Paths.get(args[1]));
        } catch (Exception e) {
            System.err.println("转换失败：" + e.getMessage());
            System.exit(1);
        }
    }

    private void run(Path input, Path output) throws IOException {
        input = input.toAbsolutePath().normalize();
        output = output.toAbsolutePath().normalize();
        if (!Files.exists(input)) throw new IOException("输入不存在：" + input);

        Path temporaryZip = null;
        try {
            Path scanRoot = input;
            if (Files.isDirectory(input)) {
                Path realInput = input.toRealPath();
                if (output.startsWith(realInput) || realInput.startsWith(output)) {
                    throw new IOException("输出目录不能与输入目录相同或互相包含");
                }
            } else if (input.toString().toLowerCase().endsWith(".zip")) {
                temporaryZip = Files.createTempDirectory("clever-monitor-convert-");
                extractZip(input, temporaryZip);
                scanRoot = temporaryZip;
            } else {
                throw new IOException("输入必须是模板目录或 zip 文件");
            }

            List<Path> templates = findTemplates(scanRoot);
            if (templates.isEmpty()) throw new IOException("未找到 components.ser");
            Files.createDirectories(output);
            Set<String> names = new HashSet<String>();
            int converted = 0;
            int failed = 0;
            for (Path template : templates) {
                String name = template.getFileName().toString();
                try {
                    if (!names.add(name)) throw new IOException("模板名称重复：" + name);
                    convertTemplate(template, output, name);
                    ++converted;
                    System.out.println("已转换：" + name);
                } catch (Exception e) {
                    ++failed;
                    System.err.println("跳过 " + name + "：" + e.getMessage());
                }
            }
            System.out.println("完成：成功 " + converted + "，失败 " + failed);
            if (failed != 0) throw new IOException("有 " + failed + " 个模板未转换");
        } finally {
            if (temporaryZip != null) deleteTree(temporaryZip);
        }
    }

    private static List<Path> findTemplates(Path root) throws IOException {
        final List<Path> result = new ArrayList<Path>();
        Files.walkFileTree(root, new SimpleFileVisitor<Path>() {
            @Override
            public FileVisitResult visitFile(Path file, BasicFileAttributes attrs) {
                if (file.getFileName().toString().equals("components.ser")) result.add(file.getParent());
                return FileVisitResult.CONTINUE;
            }
        });
        Collections.sort(result, new Comparator<Path>() {
            @Override
            public int compare(Path a, Path b) { return a.toString().compareToIgnoreCase(b.toString()); }
        });
        return result;
    }

    private static void convertTemplate(Path source, Path output, String name) throws IOException {
        int[] size = readResolution(source);
        List<BaseComponent> components = readComponents(source.resolve("components.ser"));
        List<Object> jsonComponents = new ArrayList<Object>();
        for (int i = 0; i < components.size(); ++i) {
            jsonComponents.add(componentJson(components.get(i), i, source));
        }

        Map<String, Object> root = new LinkedHashMap<String, Object>();
        root.put("version", 1);
        root.put("name", name);
        root.put("width", size[0]);
        root.put("height", size[1]);
        root.put("components", jsonComponents);

        Path target = output.resolve(name).normalize();
        if (!target.startsWith(output) || Files.exists(target)) {
            throw new IOException("输出模板已存在或名称无效：" + name);
        }
        Path temporary = output.resolve("." + name + ".tmp-" + UUID.randomUUID().toString());
        try {
            Files.createDirectory(temporary);
            copyResources(source, temporary);
            Files.write(temporary.resolve("template.json"),
                    (toJson(root) + "\n").getBytes(StandardCharsets.UTF_8), StandardOpenOption.CREATE_NEW);
            Files.move(temporary, target);
        } finally {
            if (Files.exists(temporary)) deleteTree(temporary);
        }
    }

    @SuppressWarnings("unchecked")
    private static List<BaseComponent> readComponents(Path file) throws IOException {
        try (InputStream input = new BufferedInputStream(Files.newInputStream(file));
             ObjectInputStream objects = new ObjectInputStream(input)) {
            Object value = objects.readObject();
            if (!(value instanceof List)) throw new IOException("components.ser 不是组件列表");
            List<BaseComponent> result = new ArrayList<BaseComponent>();
            for (Object item : (List<Object>) value) {
                if (!(item instanceof BaseComponent)) throw new IOException("列表中包含未知组件");
                result.add((BaseComponent) item);
            }
            return result;
        } catch (ClassNotFoundException e) {
            throw new IOException("缺少原组件类：" + e.getMessage(), e);
        } catch (RuntimeException e) {
            throw new IOException("旧模板资源路径无效：" + e.getMessage(), e);
        }
    }

    private static int[] readResolution(Path directory) throws IOException {
        Path metadata = directory.resolve("resolution.txt");
        if (Files.isRegularFile(metadata)) {
            try {
                String text = new String(Files.readAllBytes(metadata), StandardCharsets.UTF_8).trim();
                String[] parts = text.split("[,×xX*]");
                if (parts.length >= 2) {
                    return validSize(Integer.parseInt(parts[0].trim()), Integer.parseInt(parts[1].trim()));
                }
            } catch (Exception e) {
                throw new IOException("resolution.txt 无效", e);
            }
        }
        for (String name : new String[]{"total.png", "back.png"}) {
            Path imagePath = directory.resolve(name);
            if (!Files.isRegularFile(imagePath)) continue;
            BufferedImage image = ImageIO.read(imagePath.toFile());
            if (image != null) return validSize(image.getWidth(), image.getHeight());
        }
        throw new IOException("无法从 resolution.txt、total.png 或 back.png 确定分辨率");
    }

    private static int[] validSize(int width, int height) throws IOException {
        if (width < 16 || height < 16 || width > 3840 || height > 2160) {
            throw new IOException("模板分辨率超出 Qt 支持范围：" + width + "x" + height);
        }
        return new int[]{width, height};
    }

    private static Map<String, Object> componentJson(BaseComponent component, int z, Path source) throws IOException {
        Map<String, Object> json = new LinkedHashMap<String, Object>();
        json.put("id", UUID.randomUUID().toString());
        json.put("x", component.getX());
        json.put("y", component.getY());
        json.put("z", z);
        json.put("width", 100);
        json.put("height", 40);

        if (component instanceof TextComponent) {
            TextComponent text = (TextComponent) component;
            json.put("type", "text");
            json.put("content", nullToEmpty(text.getContent()));
            json.put("font", nullToEmpty(text.getFontName()));
            json.put("fontSize", text.getFontSize());
            json.put("alignment", mapped(ALIGNMENTS, text.getAlignment(), "文字对齐"));
            json.put("color", color(text.getFillColor()));
            json.put("stroke", text.isStroke());
            json.put("strokeColor", color(text.getStrokeColor()));
        } else if (component instanceof DataComponent) {
            DataComponent data = (DataComponent) component;
            json.put("type", "data");
            json.put("name", dataKey(data.getName()));
            json.put("unit", data.isUnit());
            json.put("font", nullToEmpty(data.getFontName()));
            json.put("fontSize", data.getFontSize());
            json.put("alignment", mapped(ALIGNMENTS, data.getAlignment(), "数据对齐"));
            json.put("color", color(data.getColor()));
        } else if (component instanceof ImageComponent) {
            ImageComponent image = (ImageComponent) component;
            String resource = safeResource("images", nullToEmpty(image.getImageName()));
            requireResource(source, resource);
            json.put("type", "image");
            json.put("width", image.getWidth());
            json.put("height", image.getHeight());
            json.put("resource", resource);
            json.put("stretch", image.isStretch());
        } else if (component instanceof AnimComponent) {
            AnimComponent animation = (AnimComponent) component;
            List<Object> frames = new ArrayList<Object>();
            if (animation.getPathList() != null) {
                for (String path : animation.getPathList()) {
                    String normalized = nullToEmpty(path).replace('\\', '/');
                    String name = normalized;
                    int marker = normalized.lastIndexOf("/anim/");
                    if (marker >= 0) name = normalized.substring(marker + 6);
                    else name = normalized.substring(normalized.lastIndexOf('/') + 1);
                    String resource = safeResource("anim", name);
                    requireResource(source, resource);
                    frames.add(resource);
                }
            }
            json.put("type", "anim");
            json.put("width", animation.getWidth());
            json.put("height", animation.getHeight());
            json.put("frames", frames);
            json.put("interval", animation.getInterval());
        } else if (component instanceof ShapeComponent) {
            ShapeComponent shape = (ShapeComponent) component;
            json.put("type", "shape");
            json.put("width", shape.getWidth());
            json.put("height", shape.getHeight());
            json.put("shape", mapped(SHAPES, shape.getShapeType(), "形状"));
            json.put("arc", shape.getArc());
            json.put("lineWidth", shape.getLineWidth());
            json.put("color", color(shape.getColor()));
        } else if (component instanceof BarComponent) {
            BarComponent bar = (BarComponent) component;
            json.put("type", "bar");
            json.put("name", dataKey(bar.getName()));
            json.put("width", bar.getWidth());
            json.put("height", bar.getHeight());
            json.put("direction", "垂直".equals(bar.getDirection()) ? "vertical" : "horizontal");
            json.put("style", "样式二".equals(bar.getStyle()) ? "style2" : "style1");
            json.put("arc", bar.getArc());
            json.put("borderWidth", bar.getBorderWidth());
            json.put("color", color(bar.getColor()));
            json.put("borderColor", color(bar.getBorderColor()));
        } else {
            throw new IOException("不支持的组件类：" + component.getClass().getName());
        }
        return json;
    }

    private static String dataKey(String oldName) throws IOException {
        String key = DATA_KEYS.get(oldName);
        if (key == null) throw new IOException("未知数据键：" + oldName);
        return key;
    }

    private static String mapped(Map<String, String> values, String oldValue, String label) throws IOException {
        String value = values.get(oldValue);
        if (value == null) throw new IOException("未知" + label + "：" + oldValue);
        return value;
    }

    private static String safeResource(String directory, String name) throws IOException {
        String normalized = name.replace('\\', '/');
        Path path = Paths.get(normalized).normalize();
        if (normalized.isEmpty() || normalized.startsWith("/") || path.isAbsolute()
                || normalized.matches("^[A-Za-z]:.*") || normalized.equals("..")
                || normalized.startsWith("../") || normalized.contains("/../")) {
            throw new IOException("资源路径越界：" + name);
        }
        return directory + "/" + path.toString().replace('\\', '/');
    }

    private static void requireResource(Path source, String resource) throws IOException {
        Path file = source.resolve(resource).normalize();
        if (!file.startsWith(source) || !Files.isRegularFile(file)) {
            throw new IOException("缺少资源文件：" + resource);
        }
    }

    private static String color(Color value) {
        if (value == null) return "#ffffffff";
        return String.format("#%02x%02x%02x%02x", channel(value.getOpacity()),
                channel(value.getRed()), channel(value.getGreen()), channel(value.getBlue()));
    }

    private static int channel(double value) {
        return (int) Math.round(Math.max(0.0, Math.min(1.0, value)) * 255.0);
    }

    private static String nullToEmpty(String value) { return value == null ? "" : value; }

    private static void copyResources(final Path source, final Path target) throws IOException {
        Files.walkFileTree(source, new SimpleFileVisitor<Path>() {
            @Override
            public FileVisitResult preVisitDirectory(Path directory, BasicFileAttributes attrs) throws IOException {
                if (Files.isSymbolicLink(directory)) throw new IOException("模板不能包含符号链接");
                Path relative = source.relativize(directory);
                Files.createDirectories(target.resolve(relative));
                return FileVisitResult.CONTINUE;
            }

            @Override
            public FileVisitResult visitFile(Path file, BasicFileAttributes attrs) throws IOException {
                if (Files.isSymbolicLink(file) || !Files.isRegularFile(file, LinkOption.NOFOLLOW_LINKS)) {
                    throw new IOException("模板包含非常规文件：" + source.relativize(file));
                }
                String name = file.getFileName().toString();
                if (name.equals("components.ser") || name.equals("template.json")) return FileVisitResult.CONTINUE;
                Path destination = target.resolve(source.relativize(file));
                Files.copy(file, destination, StandardCopyOption.COPY_ATTRIBUTES);
                return FileVisitResult.CONTINUE;
            }
        });
    }

    private static void extractZip(Path zip, Path target) throws IOException {
        Set<String> entries = new HashSet<String>();
        long total = 0;
        int count = 0;
        try (InputStream input = new BufferedInputStream(Files.newInputStream(zip));
             ZipInputStream stream = new ZipInputStream(input, StandardCharsets.UTF_8)) {
            ZipEntry entry;
            byte[] buffer = new byte[8192];
            while ((entry = stream.getNextEntry()) != null) {
                if (++count > MAX_ZIP_ENTRIES) throw new IOException("zip 条目数量超限");
                String name = entry.getName().replace('\\', '/');
                Path relative = Paths.get(name).normalize();
                if (name.isEmpty() || name.startsWith("/") || relative.isAbsolute()
                        || name.matches("^[A-Za-z]:.*") || name.equals("..")
                        || name.startsWith("../") || name.contains("/../")) {
                    throw new IOException("zip 包含越界路径：" + entry.getName());
                }
                if (!entries.add(name)) throw new IOException("zip 包含重复条目：" + name);
                if (entry.isDirectory()) {
                    Files.createDirectories(target.resolve(relative));
                    continue;
                }
                Path file = target.resolve(relative).normalize();
                if (!file.startsWith(target)) throw new IOException("zip 路径越界");
                Files.createDirectories(file.getParent());
                long size = 0;
                try (java.io.OutputStream output = Files.newOutputStream(file, StandardOpenOption.CREATE_NEW)) {
                    int read;
                    while ((read = stream.read(buffer)) >= 0) {
                        size += read;
                        total += read;
                        if (size > MAX_ZIP_FILE_BYTES || total > MAX_ZIP_TOTAL_BYTES) {
                            throw new IOException("zip 解压大小超限");
                        }
                        output.write(buffer, 0, read);
                    }
                }
            }
        }
    }

    private static String toJson(Object value) {
        StringBuilder builder = new StringBuilder();
        appendJson(value, builder);
        return builder.toString();
    }

    private static void appendJson(Object value, StringBuilder builder) {
        if (value == null) {
            builder.append("null");
        } else if (value instanceof String) {
            appendQuoted((String) value, builder);
        } else if (value instanceof Number || value instanceof Boolean) {
            builder.append(value);
        } else if (value instanceof Map) {
            builder.append('{');
            boolean first = true;
            for (Object item : ((Map<?, ?>) value).entrySet()) {
                Map.Entry<?, ?> entry = (Map.Entry<?, ?>) item;
                if (!first) builder.append(',');
                first = false;
                appendQuoted(String.valueOf(entry.getKey()), builder);
                builder.append(':');
                appendJson(entry.getValue(), builder);
            }
            builder.append('}');
        } else if (value instanceof Iterable) {
            builder.append('[');
            boolean first = true;
            for (Object item : (Iterable<?>) value) {
                if (!first) builder.append(',');
                first = false;
                appendJson(item, builder);
            }
            builder.append(']');
        } else {
            throw new IllegalArgumentException("不支持的 JSON 类型：" + value.getClass());
        }
    }

    private static void appendQuoted(String value, StringBuilder builder) {
        builder.append('"');
        for (int i = 0; i < value.length(); ++i) {
            char c = value.charAt(i);
            switch (c) {
                case '"': builder.append("\\\""); break;
                case '\\': builder.append("\\\\"); break;
                case '\b': builder.append("\\b"); break;
                case '\f': builder.append("\\f"); break;
                case '\n': builder.append("\\n"); break;
                case '\r': builder.append("\\r"); break;
                case '\t': builder.append("\\t"); break;
                default:
                    if (c < 0x20) builder.append(String.format("\\u%04x", (int) c));
                    else builder.append(c);
            }
        }
        builder.append('"');
    }

    private static void deleteTree(final Path root) throws IOException {
        if (!Files.exists(root)) return;
        Files.walkFileTree(root, new SimpleFileVisitor<Path>() {
            @Override
            public FileVisitResult visitFile(Path file, BasicFileAttributes attrs) throws IOException {
                Files.deleteIfExists(file);
                return FileVisitResult.CONTINUE;
            }

            @Override
            public FileVisitResult postVisitDirectory(Path directory, IOException error) throws IOException {
                if (error != null) throw error;
                Files.deleteIfExists(directory);
                return FileVisitResult.CONTINUE;
            }
        });
    }
}
