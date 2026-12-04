/**
 * @file FavoriteNodeImportExportService.cpp
 *
 * 导入循环不再先 existsByUri 再 add：add() 内部用 INSERT OR IGNORE
 * 已经把"地址已存在"表达成插入 0 行。原来的写法是每条节点两次查询，
 * 导入一份几百条的节点表就是几百次多余往返。
 */
#include "FavoriteNodeImportExportService.h"

#include "sqlite_repository/FavoriteNodeRepository.h"

#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QSet>
#include <QTimer>

namespace {
/** @brief 标记"这次 abort 是超时导致"，避免与服务器断开的错误混淆。 */
constexpr char kTimedOutProperty[] = "binetImportTimedOut";
} // namespace

FavoriteNodeImportExportService::FavoriteNodeImportExportService(FavoriteNodeRepository *repository,
                                                                 QObject *parent)
    : QObject(parent)
    , m_repository(repository)
    , m_networkAccessManager(new QNetworkAccessManager(this))
{
}

void FavoriteNodeImportExportService::setImportUrlTimeoutMs(int timeoutMs)
{
    if (timeoutMs > 0) {
        m_importUrlTimeoutMs = timeoutMs;
    }
}

bool FavoriteNodeImportExportService::importFromFile(const QUrl &fileUrl)
{
    return importParsedNodes(FavoriteNodeJsonCodec::loadNodes(fileUrl));
}

void FavoriteNodeImportExportService::importFromUrl(const QUrl &url)
{
    const QString scheme = url.scheme().toLower();
    if (!url.isValid() || (scheme != QStringLiteral("http") && scheme != QStringLiteral("https"))) {
        emit operationFailed(QStringLiteral("仅支持 http/https 节点导入地址"));
        return;
    }

    QNetworkRequest request(url);
    request.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("BinEasyTier"));

    QNetworkReply *reply = m_networkAccessManager->get(request);
    auto *timer = new QTimer(reply);
    timer->setSingleShot(true);
    connect(timer, &QTimer::timeout, reply, [reply]() {
        reply->setProperty(kTimedOutProperty, true);
        if (reply->isRunning()) {
            reply->abort();
        }
    });
    timer->start(m_importUrlTimeoutMs);

    connect(reply, &QNetworkReply::finished, this, [this, reply]() { handleImportUrlReply(reply); });
}

bool FavoriteNodeImportExportService::exportToFile(const QUrl &fileUrl, const QList<FavoriteNode> &nodes)
{
    QString error;
    if (!FavoriteNodeJsonCodec::saveNodes(fileUrl, nodes, &error)) {
        emit operationFailed(error);
        return false;
    }
    emit exportCompleted();
    return true;
}

bool FavoriteNodeImportExportService::importParsedNodes(const FavoriteNodeJsonParseResult &parseResult)
{
    if (!m_repository) {
        emit operationFailed(QStringLiteral("收藏节点仓库不可用"));
        return false;
    }
    if (!parseResult.error.isEmpty()) {
        emit operationFailed(parseResult.error);
        return false;
    }

    int imported = 0;
    int skipped = parseResult.skippedCount;

    // 同一份文件里也可能有重复地址，先在内存里挡掉，省得反复打库
    QSet<QString> seen;
    for (const FavoriteNode &node : parseResult.nodes) {
        if (seen.contains(node.uri)) {
            ++skipped;
            continue;
        }
        seen.insert(node.uri);

        if (m_repository->add(node.name, node.uri, node.publicKey).has_value()) {
            ++imported;
        } else {
            // 地址已收藏或写入失败，两种情况都按"跳过"处理
            ++skipped;
        }
    }

    if (imported == 0) {
        emit operationFailed(QStringLiteral("没有可导入的节点"));
        return false;
    }

    emit importCompleted(imported, skipped);
    return true;
}

void FavoriteNodeImportExportService::handleImportUrlReply(QNetworkReply *reply)
{
    const auto release = [reply]() { reply->deleteLater(); };

    if (reply->property(kTimedOutProperty).toBool()) {
        emit operationFailed(QStringLiteral("节点导入失败：请求超时"));
        release();
        return;
    }

    const QVariant statusValue = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute);
    if (statusValue.isValid()) {
        const int status = statusValue.toInt();
        if (status < 200 || status >= 300) {
            emit operationFailed(QStringLiteral("节点导入失败：HTTP 状态码 %1").arg(status));
            release();
            return;
        }
    }

    if (reply->error() != QNetworkReply::NoError) {
        emit operationFailed(QStringLiteral("节点导入失败：%1").arg(reply->errorString()));
        release();
        return;
    }

    importParsedNodes(FavoriteNodeJsonCodec::parseNodes(reply->readAll()));
    release();
}
