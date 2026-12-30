#include "TemplateMarketDialog.h"

#include <QComboBox>
#include <QDir>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPushButton>
#include <QRegularExpression>
#include <QSet>
#include <QSignalBlocker>
#include <QTableWidget>
#include <QUrlQuery>
#include <QVBoxLayout>

#include <algorithm>

#include "../app/AppSettings.h"
#include "../core/HardwareSnapshot.h"
#include "../core/ScreenRenderer.h"
#include "../core/TemplateDocument.h"
#include "../services/ZipArchive.h"
#include "ScreenPreview.h"

TemplateMarketDialog::TemplateMarketDialog(AppSettings *settings, QWidget *parent)
    : QDialog(parent), m_settings(settings),
      m_network(new QNetworkAccessManager(this)), m_previewRequestId(0)
{
    setWindowTitle(QStringLiteral("模板中心"));
    resize(1040, 600);
    QVBoxLayout *layout = new QVBoxLayout(this);
    QFormLayout *serverForm = new QFormLayout();
    QHBoxLayout *serverRow = new QHBoxLayout();
    m_server = new QLineEdit(m_settings->value(QStringLiteral("forumServerUrl"),
        QStringLiteral("https://pcbneo.com/cleverMonitor")).toString(), this);
    QPushButton *refreshButton = new QPushButton(QStringLiteral("获取列表"), this);
    serverRow->addWidget(m_server, 1);
    serverRow->addWidget(refreshButton);
    serverForm->addRow(QStringLiteral("模板服务器"), serverRow);
    layout->addLayout(serverForm);

    QHBoxLayout *filterRow = new QHBoxLayout();
    m_search = new QLineEdit(this);
    m_search->setPlaceholderText(QStringLiteral("输入模板名称或作者关键词"));
    m_search->setClearButtonEnabled(true);
    m_resolutionFilter = new QComboBox(this);
    m_resolutionFilter->addItem(QStringLiteral("全部分辨率"), QString());
    m_resolutionFilter->setMinimumWidth(140);
    filterRow->addWidget(new QLabel(QStringLiteral("关键词"), this));
    filterRow->addWidget(m_search, 1);
    filterRow->addWidget(new QLabel(QStringLiteral("分辨率"), this));
    filterRow->addWidget(m_resolutionFilter);
    layout->addLayout(filterRow);

    m_table = new QTableWidget(this);
    m_table->setColumnCount(3);
    m_table->setHorizontalHeaderLabels(QStringList() << QStringLiteral("名称")
        << QStringLiteral("作者") << QStringLiteral("分辨率"));
    m_table->horizontalHeader()->setStretchLastSection(true);
    m_table->verticalHeader()->hide();
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    QHBoxLayout *contentLayout = new QHBoxLayout();
    contentLayout->addWidget(m_table, 1);
    QGroupBox *previewBox = new QGroupBox(QStringLiteral("模板预览"), this);
    QVBoxLayout *previewLayout = new QVBoxLayout(previewBox);
    m_preview = new ScreenPreview(previewBox);
    m_previewStatus = new QLabel(QStringLiteral("点击左侧模板即可预览"), previewBox);
    m_previewStatus->setAlignment(Qt::AlignCenter);
    m_previewStatus->setWordWrap(true);
    previewLayout->addWidget(m_preview, 1);
    previewLayout->addWidget(m_previewStatus);
    contentLayout->addWidget(previewBox, 1);
    layout->addLayout(contentLayout, 1);

    QHBoxLayout *buttons = new QHBoxLayout();
    m_downloadButton = new QPushButton(QStringLiteral("下载并导入"), this);
    m_uploadButton = new QPushButton(QStringLiteral("上传本地模板"), this);
    QPushButton *closeButton = new QPushButton(QStringLiteral("关闭"), this);
    buttons->addWidget(m_downloadButton);
    buttons->addWidget(m_uploadButton);
    buttons->addStretch();
    buttons->addWidget(closeButton);
    layout->addLayout(buttons);
    m_status = new QLabel(this);
    m_status->setWordWrap(true);
    layout->addWidget(m_status);

    connect(refreshButton, &QPushButton::clicked, this, &TemplateMarketDialog::refreshList);
    connect(m_downloadButton, &QPushButton::clicked, this, &TemplateMarketDialog::downloadSelected);
    connect(m_uploadButton, &QPushButton::clicked, this, &TemplateMarketDialog::uploadTemplate);
    connect(closeButton, &QPushButton::clicked, this, &QDialog::accept);
    connect(m_server, &QLineEdit::editingFinished, this, [this]() {
        m_settings->setValue(QStringLiteral("forumServerUrl"), baseUrl());
        m_settings->save();
    });
    connect(m_table, &QTableWidget::itemSelectionChanged,
            this, &TemplateMarketDialog::loadPreview);
    connect(m_table, &QTableWidget::itemDoubleClicked, this, [this](QTableWidgetItem *) {
        downloadSelected();
    });
    connect(m_search, &QLineEdit::textChanged, this, [this](const QString &) { applyFilters(); });
    connect(m_resolutionFilter, static_cast<void (QComboBox::*)(int)>(&QComboBox::currentIndexChanged),
            this, [this](int) { applyFilters(); });
}

QString TemplateMarketDialog::baseUrl() const
{
    QString url = m_server->text().trimmed();
    while (url.endsWith(QLatin1Char('/'))) url.chop(1);
    return url;
}

void TemplateMarketDialog::setStatus(const QString &text)
{
    m_status->setText(text);
}

void TemplateMarketDialog::refreshList()
{
    ++m_previewRequestId;
    m_table->setRowCount(0);
    m_preview->setImage(QImage());
    m_previewStatus->setText(QStringLiteral("点击左侧模板即可预览"));
    setStatus(QStringLiteral("正在获取模板列表..."));
    QNetworkRequest listRequest(QUrl(baseUrl() + QStringLiteral("/api/templates")));
    listRequest.setAttribute(QNetworkRequest::FollowRedirectsAttribute, true);
    QNetworkReply *reply = m_network->get(listRequest);
    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        reply->deleteLater();
        const QByteArray data = reply->readAll();
        if (reply->error() != QNetworkReply::NoError) {
            setStatus(QStringLiteral("获取列表失败：%1").arg(reply->errorString()));
            return;
        }
        QJsonParseError parseError;
        const QJsonDocument document = QJsonDocument::fromJson(data, &parseError);
        if (parseError.error != QJsonParseError::NoError) {
            setStatus(QStringLiteral("列表数据不是有效 JSON"));
            return;
        }
        QJsonArray items = document.isArray() ? document.array() : QJsonArray();
        if (document.isObject()) {
            const QJsonObject object = document.object();
            items = object.value(QStringLiteral("data")).toArray(object.value(QStringLiteral("templates")).toArray());
        }
        m_table->setRowCount(items.size());
        QStringList resolutions;
        for (int i = 0; i < items.size(); ++i) {
            const QJsonObject item = items.at(i).toObject();
            const QJsonValue idValue = item.value(QStringLiteral("id"));
            const QString id = idValue.isString() ? idValue.toString()
                : QString::number(idValue.toDouble(), 'f', 0);
            const QString resolution = item.value(QStringLiteral("resolution")).toString().trimmed();
            QTableWidgetItem *name = new QTableWidgetItem(item.value(QStringLiteral("name")).toString());
            name->setData(Qt::UserRole, id);
            m_table->setItem(i, 0, name);
            m_table->setItem(i, 1, new QTableWidgetItem(item.value(QStringLiteral("author")).toString()));
            m_table->setItem(i, 2, new QTableWidgetItem(resolution));
            if (!resolution.isEmpty() && !resolutions.contains(resolution))
                resolutions.append(resolution);
        }
        rebuildResolutionFilter(resolutions);
        applyFilters();
    });
}

void TemplateMarketDialog::rebuildResolutionFilter(const QStringList &resolutions)
{
    const QString previous = m_resolutionFilter->currentData().toString();
    QStringList sorted = resolutions;
    std::sort(sorted.begin(), sorted.end(), [](const QString &left, const QString &right) {
        const QRegularExpression pattern(QStringLiteral("(\\d+)\\D+(\\d+)"));
        const QRegularExpressionMatch leftMatch = pattern.match(left);
        const QRegularExpressionMatch rightMatch = pattern.match(right);
        const int leftWidth = leftMatch.hasMatch() ? leftMatch.captured(1).toInt() : 0;
        const int rightWidth = rightMatch.hasMatch() ? rightMatch.captured(1).toInt() : 0;
        if (leftWidth != rightWidth) return leftWidth < rightWidth;
        const int leftHeight = leftMatch.hasMatch() ? leftMatch.captured(2).toInt() : 0;
        const int rightHeight = rightMatch.hasMatch() ? rightMatch.captured(2).toInt() : 0;
        if (leftHeight != rightHeight) return leftHeight < rightHeight;
        return left < right;
    });

    const QSignalBlocker blocker(m_resolutionFilter);
    m_resolutionFilter->clear();
    m_resolutionFilter->addItem(QStringLiteral("全部分辨率"), QString());
    for (int i = 0; i < sorted.size(); ++i)
        m_resolutionFilter->addItem(sorted.at(i), sorted.at(i));
    const int index = m_resolutionFilter->findData(previous);
    m_resolutionFilter->setCurrentIndex(index >= 0 ? index : 0);
}

void TemplateMarketDialog::applyFilters()
{
    const QString keyword = m_search->text().trimmed();
    const QString resolution = m_resolutionFilter->currentData().toString();
    int visible = 0;
    for (int row = 0; row < m_table->rowCount(); ++row) {
        bool match = true;
        if (!keyword.isEmpty()) {
            match = false;
            for (int column = 0; column < 3 && !match; ++column) {
                const QTableWidgetItem *cell = m_table->item(row, column);
                if (cell && cell->text().contains(keyword, Qt::CaseInsensitive)) match = true;
            }
        }
        if (match && !resolution.isEmpty()) {
            const QTableWidgetItem *cell = m_table->item(row, 2);
            match = cell && cell->text() == resolution;
        }
        m_table->setRowHidden(row, !match);
        if (match) ++visible;
    }
    if (m_table->currentRow() >= 0 && m_table->isRowHidden(m_table->currentRow()))
        m_table->setCurrentCell(-1, -1);

    const int total = m_table->rowCount();
    if (visible == total)
        setStatus(QStringLiteral("共 %1 套模板").arg(total));
    else
        setStatus(QStringLiteral("共 %1 套模板，筛选后 %2 套").arg(total).arg(visible));
}

void TemplateMarketDialog::loadPreview()
{
    const int row = m_table->currentRow();
    const quint64 requestId = ++m_previewRequestId;
    m_preview->setImage(QImage());
    if (row < 0 || !m_table->item(row, 0)) {
        m_previewStatus->setText(QStringLiteral("点击左侧模板即可预览"));
        return;
    }

    const QString id = m_table->item(row, 0)->data(Qt::UserRole).toString();
    const QString name = m_table->item(row, 0)->text();
    m_previewStatus->setText(QStringLiteral("正在加载预览..."));
    QNetworkRequest previewRequest(QUrl(
        baseUrl() + QStringLiteral("/api/templates/") + id + QStringLiteral("/preview")));
    previewRequest.setAttribute(QNetworkRequest::FollowRedirectsAttribute, true);
    QNetworkReply *reply = m_network->get(previewRequest);
    connect(reply, &QNetworkReply::finished, this, [this, reply, requestId, name]() {
        reply->deleteLater();
        if (requestId != m_previewRequestId) return;
        const QByteArray data = reply->readAll();
        if (reply->error() != QNetworkReply::NoError) {
            const int statusCode = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
            m_previewStatus->setText(statusCode == 404
                ? QStringLiteral("该模板没有预览图")
                : QStringLiteral("预览加载失败：%1").arg(reply->errorString()));
            return;
        }
        const QImage image = QImage::fromData(data, "PNG");
        if (image.isNull()) {
            m_previewStatus->setText(QStringLiteral("预览图数据无效"));
            return;
        }
        m_preview->setImage(image);
        m_previewStatus->setText(QStringLiteral("已加载：%1").arg(name));
    });
}

void TemplateMarketDialog::downloadSelected()
{
    const int row = m_table->currentRow();
    if (row < 0 || !m_table->item(row, 0)) {
        setStatus(QStringLiteral("请先选择要下载的模板"));
        return;
    }
    const QString id = m_table->item(row, 0)->data(Qt::UserRole).toString();
    QString name = m_table->item(row, 0)->text().trimmed();
    name.remove(QRegularExpression(QStringLiteral("[\\\\/:*?\"<>|]")));
    if (name.isEmpty()) name = QStringLiteral("template_%1").arg(id);
    const QString destination = m_settings->templatesRoot() + QLatin1Char('/') + name;
    if (QDir(destination).exists() &&
        QMessageBox::question(this, QStringLiteral("下载模板"),
            QStringLiteral("模板“%1”已存在，是否覆盖其中的文件？").arg(name)) != QMessageBox::Yes)
        return;

    m_downloadButton->setEnabled(false);
    setStatus(QStringLiteral("正在下载模板..."));
    QNetworkRequest downloadRequest(QUrl(
        baseUrl() + QStringLiteral("/api/templates/") + id + QStringLiteral("/download")));
    downloadRequest.setAttribute(QNetworkRequest::FollowRedirectsAttribute, true);
    QNetworkReply *reply = m_network->get(downloadRequest);
    connect(reply, &QNetworkReply::finished, this, [this, reply, destination, name]() {
        reply->deleteLater();
        m_downloadButton->setEnabled(true);
        const QByteArray data = reply->readAll();
        if (reply->error() != QNetworkReply::NoError) {
            setStatus(QStringLiteral("下载失败：%1").arg(reply->errorString()));
            return;
        }
        QString error;
        if (!ZipArchive::extractSafely(data, destination, &error)) {
            setStatus(QStringLiteral("导入失败：%1").arg(error));
            return;
        }
        setStatus(QStringLiteral("已导入模板“%1”，可在副屏配置中打开。").arg(name));
    });
}

void TemplateMarketDialog::uploadTemplate()
{
    QDir root(m_settings->templatesRoot());
    const QSize screenSize = m_settings->screenSize();
    const QStringList allDirectories = root.entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name);
    QStringList directories;
    foreach (const QString &directory, allDirectories) {
        if (TemplateDocument::readSize(root.absoluteFilePath(directory)) == screenSize)
            directories.append(directory);
    }
    if (directories.isEmpty()) {
        setStatus(QStringLiteral("本地没有与当前副屏分辨率 %1×%2 匹配的模板")
            .arg(screenSize.width()).arg(screenSize.height()));
        return;
    }
    bool ok = false;
    const QString name = QInputDialog::getItem(this, QStringLiteral("上传模板"),
        QStringLiteral("选择要上传的模板（%1×%2）").arg(screenSize.width()).arg(screenSize.height()),
        directories, 0, false, &ok);
    if (!ok || name.isEmpty()) return;
    const QString author = QInputDialog::getText(this, QStringLiteral("上传模板"),
        QStringLiteral("作者"), QLineEdit::Normal, QStringLiteral("匿名"), &ok);
    if (!ok) return;
    const QString resolution = QStringLiteral("%1x%2")
        .arg(screenSize.width()).arg(screenSize.height());

    const QString templateDirectory = root.absoluteFilePath(name);
    QString error;
    TemplateDocument document;
    if (!document.load(templateDirectory, &error)) {
        setStatus(QStringLiteral("预览生成失败：%1").arg(error));
        return;
    }
    const QImage preview = ScreenRenderer::render(document, HardwareSnapshot::mock(), true);
    if (preview.isNull() || !preview.save(QDir(templateDirectory).absoluteFilePath(QStringLiteral("preview.png")))) {
        setStatus(QStringLiteral("预览图保存失败"));
        return;
    }

    QByteArray zipData;
    if (!ZipArchive::compressDirectory(templateDirectory, &zipData, &error)) {
        setStatus(QStringLiteral("打包失败：%1").arg(error));
        return;
    }

    m_uploadButton->setEnabled(false);
    setStatus(QStringLiteral("正在上传模板（%1 KB）...").arg(zipData.size() / 1024));
    QUrl url(baseUrl() + QStringLiteral("/api/templates/upload"));
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("name"), name);
    query.addQueryItem(QStringLiteral("author"), author);
    query.addQueryItem(QStringLiteral("resolution"), resolution);
    url.setQuery(query);
    QNetworkRequest request(url);
    request.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/octet-stream"));
    QNetworkReply *reply = m_network->post(request, zipData);
    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        reply->deleteLater();
        m_uploadButton->setEnabled(true);
        if (reply->error() != QNetworkReply::NoError) {
            setStatus(QStringLiteral("上传失败：%1").arg(reply->errorString()));
            return;
        }
        setStatus(QStringLiteral("上传完成"));
        refreshList();
    });
}
