#include <QtTest>
#include <QTemporaryDir>

#include "ZipArchive.h"
#include "miniz.h"

class ZipTest : public QObject
{
    Q_OBJECT
private slots:
    void roundTripPreservesResources();
    void entryNameValidation();
    void rejectsTraversalEntry();
    void rejectsInvalidZip();
};

static QByteArray makeZip(const QStringList &names)
{
    mz_zip_archive zip;
    memset(&zip, 0, sizeof(zip));
    if (!mz_zip_writer_init_heap(&zip, 0, 0)) return QByteArray();
    foreach (const QString &name, names) {
        const QByteArray content = QByteArray("data:") + name.toUtf8();
        if (!mz_zip_writer_add_mem(&zip, name.toUtf8().constData(),
                                   content.constData(), content.size(), MZ_BEST_COMPRESSION)) {
            mz_zip_writer_end(&zip);
            return QByteArray();
        }
    }
    void *buffer = 0;
    size_t size = 0;
    if (!mz_zip_writer_finalize_heap_archive(&zip, &buffer, &size)) {
        mz_zip_writer_end(&zip);
        return QByteArray();
    }
    const QByteArray result(static_cast<const char *>(buffer), static_cast<int>(size));
    mz_zip_writer_end(&zip);
    return result;
}

static void writeFile(const QString &path, const QByteArray &content)
{
    QVERIFY(QDir().mkpath(QFileInfo(path).absolutePath()));
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    QCOMPARE(file.write(content), static_cast<qint64>(content.size()));
}

void ZipTest::roundTripPreservesResources()
{
    QTemporaryDir source;
    QTemporaryDir destination;
    QVERIFY(source.isValid());
    QVERIFY(destination.isValid());
    writeFile(source.path() + QStringLiteral("/template.json"), QByteArray("{}"));
    writeFile(source.path() + QStringLiteral("/images/icon.png"), QByteArray("PNGDATA"));
    writeFile(source.path() + QStringLiteral("/anim/frame1.rgb"), QByteArray("FRAME1"));
    writeFile(source.path() + QStringLiteral("/fonts/custom.bin"), QByteArray("FONT"));

    QByteArray zip;
    QString error;
    QVERIFY2(ZipArchive::compressDirectory(source.path(), &zip, &error), qPrintable(error));
    QVERIFY(!zip.isEmpty());
    QVERIFY2(ZipArchive::extractSafely(zip, destination.path(), &error), qPrintable(error));

    const QStringList expected = QStringList() << QStringLiteral("template.json")
        << QStringLiteral("images/icon.png") << QStringLiteral("anim/frame1.rgb") << QStringLiteral("fonts/custom.bin");
    foreach (const QString &name, expected) {
        QFile extracted(destination.path() + QLatin1Char('/') + name);
        QVERIFY2(extracted.exists(), qPrintable(name));
        QFile original(source.path() + QLatin1Char('/') + name);
        QVERIFY(extracted.open(QIODevice::ReadOnly));
        QVERIFY(original.open(QIODevice::ReadOnly));
        QCOMPARE(extracted.readAll(), original.readAll());
    }
}

void ZipTest::entryNameValidation()
{
    QVERIFY(ZipArchive::isSafeEntryName(QStringLiteral("template.json")));
    QVERIFY(ZipArchive::isSafeEntryName(QStringLiteral("images/icon.png")));
    QVERIFY(!ZipArchive::isSafeEntryName(QStringLiteral("../evil.txt")));
    QVERIFY(!ZipArchive::isSafeEntryName(QStringLiteral("images/../../evil.txt")));
    QVERIFY(!ZipArchive::isSafeEntryName(QStringLiteral("/absolute.txt")));
    QVERIFY(!ZipArchive::isSafeEntryName(QStringLiteral("C:/drive.txt")));
    QVERIFY(!ZipArchive::isSafeEntryName(QStringLiteral("images\\backslash.png")));
    QVERIFY(!ZipArchive::isSafeEntryName(QString()));
}

void ZipTest::rejectsTraversalEntry()
{
    QTemporaryDir destination;
    QVERIFY(destination.isValid());
    const QByteArray zip = makeZip(QStringList() << QStringLiteral("../evil.txt"));
    QVERIFY(!zip.isEmpty());
    QString error;
    QVERIFY(!ZipArchive::extractSafely(zip, destination.path(), &error));
    QVERIFY(!error.isEmpty());
    QVERIFY(!QFile::exists(destination.path() + QStringLiteral("/../evil.txt")));
}

void ZipTest::rejectsInvalidZip()
{
    QTemporaryDir destination;
    QVERIFY(destination.isValid());
    QString error;
    QVERIFY(!ZipArchive::extractSafely(QByteArray("this is not a zip"), destination.path(), &error));
    QVERIFY(!error.isEmpty());
}

QTEST_GUILESS_MAIN(ZipTest)
#include "tst_zip.moc"
