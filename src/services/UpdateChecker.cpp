#include "UpdateChecker.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QUrl>
#include <QUrlQuery>
#include <QVector>

namespace {
QVector<int> versionParts(const QString &version)
{
    QVector<int> parts;
    const QStringList segments = version.trimmed().split(QLatin1Char('.'));
    for (int i = 0; i < segments.size(); ++i) {
        int value = 0;
        bool hasDigit = false;
        const QString &segment = segments.at(i);
        for (int j = 0; j < segment.size(); ++j) {
            const QChar ch = segment.at(j);
            if (!ch.isDigit()) break;
            value = value * 10 + ch.digitValue();
            hasDigit = true;
        }
        parts.append(hasDigit ? value : 0);
    }
    return parts;
}
}

UpdateChecker::UpdateChecker(QObject *parent)
    : QObject(parent), m_network(new QNetworkAccessManager(this)), m_reply(0)
{
}

void UpdateChecker::check(const QString &serverUrl, const QString &currentVersion)
{
    if (m_reply) return;

    QString base = serverUrl.trimmed();
    while (base.endsWith(QLatin1Char('/'))) base.chop(1);
    if (base.isEmpty()) {
        emit finished(false, QString(), QString(), QString(),
                      QStringLiteral("未配置更新服务器地址"));
        return;
    }

    QUrl url(base + QStringLiteral("/api/version/latest"));
    if (!url.isValid()) {
        emit finished(false, QString(), QString(), QString(),
                      QStringLiteral("更新服务器地址无效"));
        return;
    }
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("current"), currentVersion);
    url.setQuery(query);

    QNetworkRequest request(url);
    request.setHeader(QNetworkRequest::UserAgentHeader,
                      QStringLiteral("CleverMonitor/%1").arg(currentVersion));
    // 旧地址（http://117.72.111.193/clever-monitor）现在会 301 到新地址，
    // 这里显式跟随跳转，避免老配置直接拿到 301 空响应。
    request.setAttribute(QNetworkRequest::FollowRedirectsAttribute, true);
    m_reply = m_network->get(request);
    QNetworkReply *reply = m_reply;
    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        reply->deleteLater();
        if (m_reply == reply) m_reply = 0;
        if (reply->error() != QNetworkReply::NoError) {
            emit finished(false, QString(), QString(), QString(), reply->errorString());
            return;
        }

        QJsonParseError parseError;
        const QJsonDocument document = QJsonDocument::fromJson(reply->readAll(), &parseError);
        if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
            emit finished(false, QString(), QString(), QString(),
                          QStringLiteral("更新服务器返回的数据格式不正确"));
            return;
        }

        const QJsonObject object = document.object();
        const QString version = object.value(QStringLiteral("version")).toString().trimmed();
        if (version.isEmpty()) {
            emit finished(false, QString(), QString(), QString(),
                          QStringLiteral("更新服务器未返回版本号"));
            return;
        }
        emit finished(true, version,
                      object.value(QStringLiteral("downloadUrl")).toString().trimmed(),
                      object.value(QStringLiteral("notes")).toString(),
                      QString());
    });
}

int UpdateChecker::compareVersions(const QString &left, const QString &right)
{
    const QVector<int> a = versionParts(left);
    const QVector<int> b = versionParts(right);
    const int length = qMax(a.size(), b.size());
    for (int i = 0; i < length; ++i) {
        const int x = i < a.size() ? a.at(i) : 0;
        const int y = i < b.size() ? b.at(i) : 0;
        if (x != y) return x < y ? -1 : 1;
    }
    return 0;
}
