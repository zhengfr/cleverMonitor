package com.shsoft.util;

import javafx.scene.text.Font;

/** 转换期兼容桩，避免原组件的 readObject 启动完整上位机。 */
public final class FileUtil {
    private FileUtil() {}

    public static String getImagePath(String templateName, String imageName) {
        return "__clever_monitor_converter_missing_image__";
    }

    public static String getAnimPath(String templateName, String imageName) {
        return "__clever_monitor_converter_missing_animation__";
    }

    public static Font getFont(String fontName, int fontSize) {
        return Font.font(fontSize);
    }
}
