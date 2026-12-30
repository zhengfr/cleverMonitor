#ifndef UPDATECHECKER_H
#define UPDATECHECKER_H

#include <QObject>
#include <QString>

class QNetworkAccessManager;
class QNetworkReply;

/**
 * 从论坛服务器查询最新软件版本。
 */
class UpdateChecker : public QObject
{
    Q_OBJECT
public:
    explicit UpdateChecker(QObject *parent = 0);

    void check(const QString &serverUrl, const QString &currentVersion);

    /** 比较版本号：left 小于 right 返回 -1，相等返回 0，大于返回 1。 */
    static int compareVersions(const QString &left, const QString &right);

signals:
    void finished(bool ok, const QString &version, const QString &downloadUrl,
                  const QString &notes, const QString &error);

private:
    QNetworkAccessManager *m_network;
    QNetworkReply *m_reply;
};

#endif
