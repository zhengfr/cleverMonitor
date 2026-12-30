#include "ZipArchive.h"

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QStringList>

#include "miniz.h"

namespace {
const quint64 kMaxEntryBytes = 64 * 1024 * 1024;
const quint64 kMaxTotalBytes = 256 * 1024 * 1024;

bool fail(QString *error, const QString &message)
{
    if (error) *error = message;
    return false;
}

QString entryName(const mz_zip_archive_file_stat &stat)
{
    return QString::fromUtf8(stat.m_filename);
}
}

bool ZipArchive::isSafeEntryName(const QString &name)
{
    if (name.isEmpty() || name.length() > 255) return false;
    if (name.startsWith(QLatin1Char('/')) || name.startsWith(QLatin1Char('\\'))) return false;
    if (name.contains(QLatin1Char('\\')) || name.contains(QLatin1Char(':'))) return false;
    if (name.contains(QChar(0))) return false;
    const QStringList parts = name.split(QLatin1Char('/'), QString::SkipEmptyParts);
    if (parts.isEmpty()) return false;
    for (int i = 0; i < parts.size(); ++i) {
        if (parts.at(i) == QStringLiteral("..") || parts.at(i) == QStringLiteral(".")) return false;
    }
    return true;
}

bool ZipArchive::compressDirectory(const QString &directory, QByteArray *zipData, QString *error)
{
    QDir root(directory);
    if (!root.exists()) return fail(error, QStringLiteral("模板目录不存在：%1").arg(directory));

    mz_zip_archive zip;
    memset(&zip, 0, sizeof(zip));
    if (!mz_zip_writer_init_heap(&zip, 0, 0))
        return fail(error, QStringLiteral("初始化 ZIP 写入器失败"));

    QDirIterator it(directory, QDir::Files | QDir::NoSymLinks, QDirIterator::Subdirectories);
    int fileCount = 0;
    while (it.hasNext()) {
        it.next();
        const QString entry = root.relativeFilePath(it.filePath());
        if (!isSafeEntryName(entry)) {
            mz_zip_writer_end(&zip);
            return fail(error, QStringLiteral("包含不安全的文件名：%1").arg(entry));
        }
        QFile file(it.filePath());
        if (!file.open(QIODevice::ReadOnly)) {
            mz_zip_writer_end(&zip);
            return fail(error, QStringLiteral("无法读取文件：%1").arg(it.filePath()));
        }
        const QByteArray content = file.readAll();
        if (!mz_zip_writer_add_mem(&zip, entry.toUtf8().constData(),
                                   content.constData(), content.size(), MZ_BEST_COMPRESSION)) {
            mz_zip_writer_end(&zip);
            return fail(error, QStringLiteral("写入 ZIP 条目失败：%1").arg(entry));
        }
        ++fileCount;
    }
    if (fileCount == 0) {
        mz_zip_writer_end(&zip);
        return fail(error, QStringLiteral("模板目录为空"));
    }

    void *buffer = 0;
    size_t size = 0;
    if (!mz_zip_writer_finalize_heap_archive(&zip, &buffer, &size)) {
        mz_zip_writer_end(&zip);
        return fail(error, QStringLiteral("生成 ZIP 数据失败"));
    }
    *zipData = QByteArray(static_cast<const char *>(buffer), static_cast<int>(size));
    mz_zip_writer_end(&zip);
    return true;
}

bool ZipArchive::extractSafely(const QByteArray &zipData, const QString &destination, QString *error)
{
    mz_zip_archive zip;
    memset(&zip, 0, sizeof(zip));
    if (!mz_zip_reader_init_mem(&zip, zipData.constData(), zipData.size(), 0))
        return fail(error, QStringLiteral("不是有效的 ZIP 文件"));

    const mz_uint count = mz_zip_reader_get_num_files(&zip);
    if (count == 0 || count > 512) {
        mz_zip_reader_end(&zip);
        return fail(error, QStringLiteral("ZIP 条目数量异常：%1").arg(count));
    }

    quint64 totalBytes = 0;
    for (mz_uint i = 0; i < count; ++i) {
        mz_zip_archive_file_stat stat;
        if (!mz_zip_reader_file_stat(&zip, i, &stat)) {
            mz_zip_reader_end(&zip);
            return fail(error, QStringLiteral("读取 ZIP 条目信息失败"));
        }
        const QString name = entryName(stat);
        if (!isSafeEntryName(name)) {
            mz_zip_reader_end(&zip);
            return fail(error, QStringLiteral("ZIP 包含不安全的条目：%1").arg(name));
        }
        // Unix 外部属性高位为文件模式，0xA000 表示符号链接。
        if (((stat.m_external_attr >> 16) & 0xF000) == 0xA000) {
            mz_zip_reader_end(&zip);
            return fail(error, QStringLiteral("ZIP 包含符号链接：%1").arg(name));
        }
        if (stat.m_uncomp_size > kMaxEntryBytes) {
            mz_zip_reader_end(&zip);
            return fail(error, QStringLiteral("ZIP 条目过大：%1").arg(name));
        }
        totalBytes += stat.m_uncomp_size;
        if (totalBytes > kMaxTotalBytes) {
            mz_zip_reader_end(&zip);
            return fail(error, QStringLiteral("ZIP 解压后总大小超过限制"));
        }
    }

    QDir dest(destination);
    if (!dest.exists() && !dest.mkpath(QStringLiteral("."))) {
        mz_zip_reader_end(&zip);
        return fail(error, QStringLiteral("无法创建目录：%1").arg(destination));
    }
    const QString rootPath = QDir::cleanPath(dest.absolutePath());

    for (mz_uint i = 0; i < count; ++i) {
        if (mz_zip_reader_is_file_a_directory(&zip, i)) continue;
        mz_zip_archive_file_stat stat;
        if (!mz_zip_reader_file_stat(&zip, i, &stat)) continue;
        size_t size = 0;
        void *buffer = mz_zip_reader_extract_to_heap(&zip, i, &size, 0);
        if (!buffer) {
            mz_zip_reader_end(&zip);
            return fail(error, QStringLiteral("解压条目失败：%1").arg(entryName(stat)));
        }
        const QString target = rootPath + QLatin1Char('/') + entryName(stat);
        if (!QDir::cleanPath(target).startsWith(rootPath + QLatin1Char('/'))) {
            mz_free(buffer);
            mz_zip_reader_end(&zip);
            return fail(error, QStringLiteral("条目路径超出目标目录"));
        }
        if (!QDir().mkpath(QFileInfo(target).absolutePath())) {
            mz_free(buffer);
            mz_zip_reader_end(&zip);
            return fail(error, QStringLiteral("无法创建目录：%1").arg(QFileInfo(target).absolutePath()));
        }
        QFile file(target);
        const bool written = file.open(QIODevice::WriteOnly) &&
            file.write(static_cast<const char *>(buffer), static_cast<qint64>(size)) == static_cast<qint64>(size);
        mz_free(buffer);
        if (!written) {
            mz_zip_reader_end(&zip);
            return fail(error, QStringLiteral("写入文件失败：%1").arg(target));
        }
    }
    mz_zip_reader_end(&zip);
    return true;
}
