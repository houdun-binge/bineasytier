/**
 * @file FavoriteNodeImportExportService.cpp
 *
 * 导入循环不先 existsByUri 再 add：add() 内部用 INSERT OR IGNORE，
 * 已经把「地址已存在」表达成插入 0 行。原写法是每条节点两次查询，
 * 导入一份几百条的节点表就是几百次多余往返。
 */
#include "FavoriteNodeImportExportService.h"

#include "sqlite_repository/FavoriteNodeRepository.h"

#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QScopeGuard>
#include <QSet>
#include <QTimer>

namespace {

/** @brief 标记「这次 abort 是超时导致」，避免与服务器主动断开的错误混淆。 */
constexpr char kTimedOutProperty[] = "bineasytierImportTimedOut";

/** @brief 导入地址只接受带主机名的 http/https。 */
bool isHttpUrl(const QUrl &url)
{
    const QString scheme = url.scheme().toLower();
    return url.isValid() && (scheme == QStringLiteral("http") || scheme == QStringLiteral("https"));
}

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
    if (timeoutMs > 0)
        m_importUrlTimeoutMs = timeoutMs;
}

bool FavoriteNodeImportExportService::importFromFile(const QUrl &fileUrl)
{
    return importParsedNodes(FavoriteNodeJsonCodec::loadNodes(fileUrl));
}

void FavoriteNodeImportExportService::importFromUrl(const QUrl &url)
{
    if (!isHttpUrl(url)) {
        emit operationFailed(QStringLiteral("仅支持 http/https 节点导入地址"));
        return;
    }

    QNetworkRequest request(url);
    request.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("BinEasyTier"));

    QNetworkReply *reply = m_networkAccessManager->get(request);

    // 定时器以 reply 为 context：请求先结束则自动取消，不必手工管理生命周期
    QTimer::singleShot(m_importUrlTimeoutMs, reply, [reply]() {
        reply->setProperty(kTimedOutProperty, true);
        if (reply->isRunning())
            reply->abort();
    });

    connect(reply, &QNetworkReply::finished, this, [this, reply]() { handleImportUrlReply(reply); });
}

bool FavoriteNodeImportExportService::exportToFile(const QUrl &fileUrl,
                                                   const QList<FavoriteNode> &nodes)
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
    const auto fail = [this](const QString &message) {
        emit operationFailed(message);
        return false;
    };

    if (!m_repository)
        return fail(QStringLiteral("收藏节点仓库不可用"));
    if (!parseResult.error.isEmpty())
        return fail(parseResult.error);

    int imported = 0;
    int skipped = parseResult.skippedCount;

    // 同一份文件里也可能有重复地址，先在内存里挡掉，省得反复打库；
    // 落库结果是「新增 1 条」或「已有/写入失败」，后者一律按跳过计
    QSet<QString> seen;
    for (const FavoriteNode &node : parseResult.nodes) {
        const bool firstInBatch = !seen.contains(node.uri);
        seen.insert(node.uri);

        if (firstInBatch && m_repository->add(node.name, node.uri, node.publicKey).has_value())
            ++imported;
        else
            ++skipped;
    }

    if (imported == 0)
        return fail(QStringLiteral("没有可导入的节点"));

    emit importCompleted(imported, skipped);
    return true;
}

void FavoriteNodeImportExportService::handleImportUrlReply(QNetworkReply *reply)
{
    // 四条出口共用一次回收：漏掉任何一条都会泄漏 reply
    const auto release = qScopeGuard([reply]() { reply->deleteLater(); });

    if (reply->property(kTimedOutProperty).toBool()) {
        emit operationFailed(QStringLiteral("节点导入失败：请求超时"));
        return;
    }

    // 状态码缺失（非 HTTP 传输失败）时由下面的 error() 分支负责报错
    if (const QVariant statusValue = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute);
        statusValue.isValid()) {
        const int status = statusValue.toInt();
        if (status < 200 || status >= 300) {
            emit operationFailed(QStringLiteral("节点导入失败：HTTP 状态码 %1").arg(status));
            return;
        }
    }

    if (reply->error() != QNetworkReply::NoError) {
        emit operationFailed(QStringLiteral("节点导入失败：%1").arg(reply->errorString()));
        return;
    }

    importParsedNodes(FavoriteNodeJsonCodec::parseNodes(reply->readAll()));
}
