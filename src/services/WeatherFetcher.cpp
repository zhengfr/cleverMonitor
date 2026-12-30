#include "WeatherFetcher.h"

#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QUrl>

WeatherFetcher::WeatherFetcher(QObject *parent)
    : QObject(parent),
      m_network(new QNetworkAccessManager(this)),
      m_reply(nullptr)
{
}

void WeatherFetcher::fetch(const QString &provider, const QString &key, const QString &location)
{
    if (m_reply) {
        m_reply->abort();
        m_reply->deleteLater();
        m_reply = nullptr;
    }
    m_provider = provider;
    m_key = key;
    m_location = location.trimmed();

    if (provider == QStringLiteral("caiyun")) {
        // 流程：用户输入城市名（如 "福州"）→ 内置城市表查经纬度 → 再请求天气
        // 兼容用户直接输入 "经度,纬度" 格式
        QString loc = m_location;
        loc.replace(QLatin1Char('，'), QLatin1Char(','));
        const QStringList parts = loc.split(QLatin1Char(','), QString::SkipEmptyParts);

        QString lon, lat;
        if (parts.size() >= 2) {
            // 直接是经纬度，跳过查表
            lon = parts.at(0).trimmed();
            lat = parts.at(1).trimmed();
        } else {
            // 城市名：查内置表
            const QGeoCoord coord = lookupCityCoord(m_location);
            if (coord.lon.isEmpty()) {
                emit failed(QStringLiteral("未找到城市 '%1'。请输入 '经度,纬度'（如 119.30,26.07），或使用内置表支持的城市").arg(m_location));
                return;
            }
            lon = coord.lon;
            lat = coord.lat;
        }

        const QString url = QStringLiteral("https://api.caiyunapp.com/v2.6/%1/%2,%3/realtime")
                                .arg(key, lon, lat);
        QNetworkRequest req((QUrl(url)));
        req.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("CleverMonitor/2.0"));
        m_reply = m_network->get(req);
        connect(m_reply, &QNetworkReply::finished, this, &WeatherFetcher::onReplyFinished);
    } else if (provider == QStringLiteral("qweather")) {
        // 和风天气：城市定位暂未实现（用户输入城市名），占位返回
        emit failed(QStringLiteral("和风天气接口暂未实现自动请求，请使用彩云天气"));
    } else {
        emit failed(QStringLiteral("未知天气接口: %1").arg(provider));
    }
}

WeatherFetcher::QGeoCoord WeatherFetcher::lookupCityCoord(const QString &city) const
{
    // 常用中国城市经纬度表（WGS-84，精度到 0.01 度）
    // 格式: "城市名" -> (经度, 纬度)
    static const QHash<QString, QPair<QString, QString>> table = {
        // 直辖市
        {QStringLiteral("北京"),      {QStringLiteral("116.41"), QStringLiteral("39.90")}},
        {QStringLiteral("上海"),      {QStringLiteral("121.47"), QStringLiteral("31.23")}},
        {QStringLiteral("天津"),      {QStringLiteral("117.20"), QStringLiteral("39.13")}},
        {QStringLiteral("重庆"),      {QStringLiteral("106.55"), QStringLiteral("29.56")}},
        // 华北
        {QStringLiteral("石家庄"),    {QStringLiteral("114.51"), QStringLiteral("38.04")}},
        {QStringLiteral("唐山"),      {QStringLiteral("118.18"), QStringLiteral("39.63")}},
        {QStringLiteral("秦皇岛"),    {QStringLiteral("119.60"), QStringLiteral("39.94")}},
        {QStringLiteral("保定"),      {QStringLiteral("115.47"), QStringLiteral("38.87")}},
        {QStringLiteral("张家口"),    {QStringLiteral("114.88"), QStringLiteral("40.82")}},
        {QStringLiteral("承德"),      {QStringLiteral("117.94"), QStringLiteral("40.99")}},
        {QStringLiteral("廊坊"),      {QStringLiteral("116.68"), QStringLiteral("39.54")}},
        {QStringLiteral("太原"),      {QStringLiteral("112.55"), QStringLiteral("37.87")}},
        {QStringLiteral("大同"),      {QStringLiteral("113.30"), QStringLiteral("40.08")}},
        {QStringLiteral("呼和浩特"),  {QStringLiteral("111.65"), QStringLiteral("40.83")}},
        // 东北
        {QStringLiteral("沈阳"),      {QStringLiteral("123.43"), QStringLiteral("41.80")}},
        {QStringLiteral("大连"),      {QStringLiteral("121.62"), QStringLiteral("38.92")}},
        {QStringLiteral("鞍山"),      {QStringLiteral("122.99"), QStringLiteral("41.11")}},
        {QStringLiteral("长春"),      {QStringLiteral("125.32"), QStringLiteral("43.82")}},
        {QStringLiteral("吉林"),      {QStringLiteral("126.55"), QStringLiteral("43.84")}},
        {QStringLiteral("哈尔滨"),    {QStringLiteral("126.63"), QStringLiteral("45.75")}},
        {QStringLiteral("齐齐哈尔"),  {QStringLiteral("123.95"), QStringLiteral("47.35")}},
        // 华东
        {QStringLiteral("南京"),      {QStringLiteral("118.78"), QStringLiteral("32.06")}},
        {QStringLiteral("苏州"),      {QStringLiteral("120.59"), QStringLiteral("31.30")}},
        {QStringLiteral("无锡"),      {QStringLiteral("120.31"), QStringLiteral("31.57")}},
        {QStringLiteral("常州"),      {QStringLiteral("119.97"), QStringLiteral("31.78")}},
        {QStringLiteral("南通"),      {QStringLiteral("120.86"), QStringLiteral("32.01")}},
        {QStringLiteral("徐州"),      {QStringLiteral("117.18"), QStringLiteral("34.27")}},
        {QStringLiteral("扬州"),      {QStringLiteral("119.42"), QStringLiteral("32.39")}},
        {QStringLiteral("连云港"),    {QStringLiteral("119.22"), QStringLiteral("34.60")}},
        {QStringLiteral("杭州"),      {QStringLiteral("120.16"), QStringLiteral("30.29")}},
        {QStringLiteral("宁波"),      {QStringLiteral("121.55"), QStringLiteral("29.87")}},
        {QStringLiteral("温州"),      {QStringLiteral("120.69"), QStringLiteral("28.00")}},
        {QStringLiteral("绍兴"),      {QStringLiteral("120.58"), QStringLiteral("30.03")}},
        {QStringLiteral("嘉兴"),      {QStringLiteral("120.76"), QStringLiteral("30.75")}},
        {QStringLiteral("金华"),      {QStringLiteral("119.65"), QStringLiteral("29.08")}},
        {QStringLiteral("合肥"),      {QStringLiteral("117.28"), QStringLiteral("31.86")}},
        {QStringLiteral("芜湖"),      {QStringLiteral("118.38"), QStringLiteral("31.33")}},
        {QStringLiteral("蚌埠"),      {QStringLiteral("117.36"), QStringLiteral("32.92")}},
        {QStringLiteral("福州"),      {QStringLiteral("119.30"), QStringLiteral("26.08")}},
        {QStringLiteral("厦门"),      {QStringLiteral("118.09"), QStringLiteral("24.48")}},
        {QStringLiteral("泉州"),      {QStringLiteral("118.58"), QStringLiteral("24.93")}},
        {QStringLiteral("漳州"),      {QStringLiteral("117.66"), QStringLiteral("24.51")}},
        {QStringLiteral("莆田"),      {QStringLiteral("119.00"), QStringLiteral("25.43")}},
        {QStringLiteral("南昌"),      {QStringLiteral("115.86"), QStringLiteral("28.68")}},
        {QStringLiteral("九江"),      {QStringLiteral("116.00"), QStringLiteral("29.70")}},
        {QStringLiteral("赣州"),      {QStringLiteral("114.93"), QStringLiteral("25.83")}},
        {QStringLiteral("济南"),      {QStringLiteral("117.00"), QStringLiteral("36.65")}},
        {QStringLiteral("青岛"),      {QStringLiteral("120.38"), QStringLiteral("36.07")}},
        {QStringLiteral("烟台"),      {QStringLiteral("121.39"), QStringLiteral("37.54")}},
        {QStringLiteral("潍坊"),      {QStringLiteral("119.16"), QStringLiteral("36.71")}},
        {QStringLiteral("淄博"),      {QStringLiteral("118.05"), QStringLiteral("36.81")}},
        {QStringLiteral("威海"),      {QStringLiteral("122.12"), QStringLiteral("37.51")}},
        {QStringLiteral("临沂"),      {QStringLiteral("118.35"), QStringLiteral("35.05")}},
        // 华中
        {QStringLiteral("郑州"),      {QStringLiteral("113.63"), QStringLiteral("34.75")}},
        {QStringLiteral("洛阳"),      {QStringLiteral("112.45"), QStringLiteral("34.62")}},
        {QStringLiteral("开封"),      {QStringLiteral("114.35"), QStringLiteral("34.80")}},
        {QStringLiteral("新乡"),      {QStringLiteral("113.92"), QStringLiteral("35.30")}},
        {QStringLiteral("武汉"),      {QStringLiteral("114.31"), QStringLiteral("30.52")}},
        {QStringLiteral("宜昌"),      {QStringLiteral("111.29"), QStringLiteral("30.69")}},
        {QStringLiteral("襄阳"),      {QStringLiteral("112.14"), QStringLiteral("32.04")}},
        {QStringLiteral("荆州"),      {QStringLiteral("112.24"), QStringLiteral("30.33")}},
        {QStringLiteral("长沙"),      {QStringLiteral("112.94"), QStringLiteral("28.23")}},
        {QStringLiteral("株洲"),      {QStringLiteral("113.15"), QStringLiteral("27.83")}},
        {QStringLiteral("湘潭"),      {QStringLiteral("112.94"), QStringLiteral("27.83")}},
        {QStringLiteral("岳阳"),      {QStringLiteral("113.13"), QStringLiteral("29.37")}},
        {QStringLiteral("衡阳"),      {QStringLiteral("112.61"), QStringLiteral("26.90")}},
        // 华南
        {QStringLiteral("广州"),      {QStringLiteral("113.26"), QStringLiteral("23.13")}},
        {QStringLiteral("深圳"),      {QStringLiteral("114.06"), QStringLiteral("22.55")}},
        {QStringLiteral("珠海"),      {QStringLiteral("113.58"), QStringLiteral("22.27")}},
        {QStringLiteral("佛山"),      {QStringLiteral("113.12"), QStringLiteral("23.02")}},
        {QStringLiteral("东莞"),      {QStringLiteral("113.75"), QStringLiteral("23.02")}},
        {QStringLiteral("中山"),      {QStringLiteral("113.38"), QStringLiteral("22.52")}},
        {QStringLiteral("惠州"),      {QStringLiteral("114.42"), QStringLiteral("23.11")}},
        {QStringLiteral("汕头"),      {QStringLiteral("116.68"), QStringLiteral("23.35")}},
        {QStringLiteral("南宁"),      {QStringLiteral("108.37"), QStringLiteral("22.82")}},
        {QStringLiteral("桂林"),      {QStringLiteral("110.29"), QStringLiteral("25.27")}},
        {QStringLiteral("柳州"),      {QStringLiteral("109.41"), QStringLiteral("24.31")}},
        {QStringLiteral("北海"),      {QStringLiteral("109.12"), QStringLiteral("21.48")}},
        {QStringLiteral("海口"),      {QStringLiteral("110.32"), QStringLiteral("20.03")}},
        {QStringLiteral("三亚"),      {QStringLiteral("109.51"), QStringLiteral("18.25")}},
        // 西南
        {QStringLiteral("成都"),      {QStringLiteral("104.07"), QStringLiteral("30.57")}},
        {QStringLiteral("绵阳"),      {QStringLiteral("104.68"), QStringLiteral("31.47")}},
        {QStringLiteral("自贡"),      {QStringLiteral("104.78"), QStringLiteral("29.34")}},
        {QStringLiteral("乐山"),      {QStringLiteral("103.77"), QStringLiteral("29.55")}},
        {QStringLiteral("贵阳"),      {QStringLiteral("106.63"), QStringLiteral("26.65")}},
        {QStringLiteral("遵义"),      {QStringLiteral("106.93"), QStringLiteral("27.73")}},
        {QStringLiteral("昆明"),      {QStringLiteral("102.83"), QStringLiteral("24.88")}},
        {QStringLiteral("大理"),      {QStringLiteral("100.23"), QStringLiteral("25.59")}},
        {QStringLiteral("丽江"),      {QStringLiteral("100.23"), QStringLiteral("26.86")}},
        {QStringLiteral("景洪"),      {QStringLiteral("100.80"), QStringLiteral("22.00")}},
        {QStringLiteral("拉萨"),      {QStringLiteral("91.11"),  QStringLiteral("29.97")}},
        // 西北
        {QStringLiteral("西安"),      {QStringLiteral("108.94"), QStringLiteral("34.34")}},
        {QStringLiteral("咸阳"),      {QStringLiteral("108.71"), QStringLiteral("34.33")}},
        {QStringLiteral("宝鸡"),      {QStringLiteral("107.14"), QStringLiteral("34.37")}},
        {QStringLiteral("延安"),      {QStringLiteral("109.49"), QStringLiteral("36.59")}},
        {QStringLiteral("兰州"),      {QStringLiteral("103.83"), QStringLiteral("36.06")}},
        {QStringLiteral("天水"),      {QStringLiteral("105.72"), QStringLiteral("34.58")}},
        {QStringLiteral("西宁"),      {QStringLiteral("101.78"), QStringLiteral("36.62")}},
        {QStringLiteral("银川"),      {QStringLiteral("106.23"), QStringLiteral("38.49")}},
        {QStringLiteral("乌鲁木齐"),  {QStringLiteral("87.62"),  QStringLiteral("43.83")}},
        {QStringLiteral("喀什"),      {QStringLiteral("75.99"),  QStringLiteral("39.47")}},
    };

    // 兼容：去掉"市"字
    QString key = city.trimmed();
    if (key.endsWith(QStringLiteral("市")))
        key.chop(1);

    // 精确匹配
    auto it = table.constFind(key);
    if (it != table.constEnd())
        return QGeoCoord{it.value().first, it.value().second};

    // 包含匹配（如 "福州市" / "福建福州"）
    for (auto i = table.constBegin(); i != table.constEnd(); ++i) {
        if (key.contains(i.key()))
            return QGeoCoord{i.value().first, i.value().second};
    }

    return QGeoCoord{QString(), QString()};
}

void WeatherFetcher::onReplyFinished()
{
    if (!m_reply) return;
    const QByteArray data = m_reply->readAll();
    const QNetworkReply::NetworkError err = m_reply->error();
    const QString errorStr = m_reply->errorString();
    const int httpStatus = m_reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    m_reply->deleteLater();
    m_reply = nullptr;

    // 网络层错误（非 ContentNotFound 等业务错误）
    if (err != QNetworkReply::NoError) {
        emit failed(QStringLiteral("网络错误(%1): %2").arg(httpStatus).arg(errorStr));
        return;
    }

    // 空内容检查
    if (data.isEmpty()) {
        emit failed(QStringLiteral("服务器返回空内容 (HTTP %1)").arg(httpStatus));
        return;
    }

    if (m_provider == QStringLiteral("caiyun")) {
        parseCaiyun(data);
    } else if (m_provider == QStringLiteral("qweather")) {
        parseQweather(data);
    }
}

void WeatherFetcher::parseCaiyun(const QByteArray &data)
{
    QJsonParseError parseErr;
    const QJsonDocument doc = QJsonDocument::fromJson(data, &parseErr);
    if (parseErr.error != QJsonParseError::NoError) {
        // 把实际返回内容的前 200 字符显示出来，方便排查
        emit failed(QStringLiteral("JSON 解析失败: %1 (返回前200字符: %2)")
                    .arg(parseErr.errorString())
                    .arg(QString::fromUtf8(data.left(200))));
        return;
    }

    const QJsonObject root = doc.object();
    // 状态判断
    const QString status = root.value(QStringLiteral("status")).toString();
    if (status != QStringLiteral("ok")) {
        emit failed(QStringLiteral("彩云天气返回状态异常: %1").arg(status));
        return;
    }

    const QJsonObject result = root.value(QStringLiteral("result")).toObject();
    const QJsonObject realtime = result.value(QStringLiteral("realtime")).toObject();

    // 彩云天气 v2.6 实际结构：realtime.temperature / realtime.skycon
    // 不是 realtime.weather.temperature
    const double temperature = realtime.value(QStringLiteral("temperature")).toDouble(-999);
    const QString skycon = realtime.value(QStringLiteral("skycon")).toString();
    // 彩云天气 realtime.humidity 是 0-1 小数（0.55 = 55%）
    const double humidity = realtime.value(QStringLiteral("humidity")).toDouble(-1);

    if (temperature < -900) {
        emit failed(QStringLiteral("温度字段缺失 (realtime 字段: %1)")
                    .arg(QString::fromUtf8(data.left(300))));
        return;
    }

    // skycon 中文映射
    QString skyconCn = skycon;
    if (skycon == QStringLiteral("CLEAR_DAY")) skyconCn = QStringLiteral("晴");
    else if (skycon == QStringLiteral("CLEAR_NIGHT")) skyconCn = QStringLiteral("晴夜");
    else if (skycon == QStringLiteral("PARTLY_CLOUDY_DAY")) skyconCn = QStringLiteral("多云");
    else if (skycon == QStringLiteral("PARTLY_CLOUDY_NIGHT")) skyconCn = QStringLiteral("多云夜");
    else if (skycon == QStringLiteral("CLOUDY")) skyconCn = QStringLiteral("阴");
    else if (skycon == QStringLiteral("LIGHT_HAZE")) skyconCn = QStringLiteral("轻度霾");
    else if (skycon == QStringLiteral("MODERATE_HAZE")) skyconCn = QStringLiteral("中度霾");
    else if (skycon == QStringLiteral("HEAVY_HAZE")) skyconCn = QStringLiteral("重度霾");
    else if (skycon == QStringLiteral("LIGHT_RAIN")) skyconCn = QStringLiteral("小雨");
    else if (skycon == QStringLiteral("MODERATE_RAIN")) skyconCn = QStringLiteral("中雨");
    else if (skycon == QStringLiteral("HEAVY_RAIN")) skyconCn = QStringLiteral("大雨");
    else if (skycon == QStringLiteral("STORM_RAIN")) skyconCn = QStringLiteral("暴雨");
    else if (skycon == QStringLiteral("FOG")) skyconCn = QStringLiteral("雾");
    else if (skycon == QStringLiteral("LIGHT_SNOW")) skyconCn = QStringLiteral("小雪");
    else if (skycon == QStringLiteral("MODERATE_SNOW")) skyconCn = QStringLiteral("中雪");
    else if (skycon == QStringLiteral("HEAVY_SNOW")) skyconCn = QStringLiteral("大雪");
    else if (skycon == QStringLiteral("STORM_SNOW")) skyconCn = QStringLiteral("暴雪");

    emit succeeded(temperature, skyconCn, humidity, QString::fromUtf8(data));
}

void WeatherFetcher::parseQweather(const QByteArray &)
{
    // 占位
    emit failed(QStringLiteral("和风天气解析暂未实现"));
}
