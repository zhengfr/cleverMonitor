#ifndef ZIPARCHIVE_H
#define ZIPARCHIVE_H

#include <QByteArray>
#include <QString>

// 基于 miniz 的模板 ZIP 读写；解压前验证全部条目，防止路径穿越与超大解压包。
namespace ZipArchive {

bool compressDirectory(const QString &directory, QByteArray *zipData, QString *error = 0);
bool extractSafely(const QByteArray &zipData, const QString &destination, QString *error = 0);
bool isSafeEntryName(const QString &name);

}

#endif
