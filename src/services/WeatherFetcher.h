#ifndef WEATHERFETCHER_H
#define WEATHERFETCHER_H

#include <QObject>
#include <QString>

class QNetworkAccessManager;
class QNetworkReply;

class WeatherFetcher : public QObject
{
    Q_OBJECT
public:
    explicit WeatherFetcher(QObject *parent = nullptr);

    // provider: "qweather" or "caiyun"
    // key: 和风天气 Key 或 彩云天气 Token
    // location: 和风天气用城市名 / 彩云天气用城市名（自动查表）或 "经度,纬度"
    void fetch(const QString &provider, const QString &key, const QString &location);

    struct QGeoCoord {
        QString lon;
        QString lat;
    };

signals:
    // 成功：temperature(°C), skycon(中文描述), humidity(0-1 小数)
    void succeeded(double temperature, const QString &skycon, double humidity, const QString &rawJson);
    // 失败：错误消息
    void failed(const QString &error);

private slots:
    void onReplyFinished();

private:
    QNetworkAccessManager *m_network;
    QNetworkReply *m_reply;
    QString m_provider;
    QString m_key;
    QString m_location;

    // 内置中国城市经纬度表（WGS-84）
    QGeoCoord lookupCityCoord(const QString &city) const;

    void parseCaiyun(const QByteArray &data);
    void parseQweather(const QByteArray &data);
};

#endif // WEATHERFETCHER_H
