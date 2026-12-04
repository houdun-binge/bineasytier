/**
 * @file FavoriteNodeImportExportService.h
 * @brief 收藏节点的批量导入与导出。
 *
 * 三个入口：本地文件、HTTP(S) 链接、直接导出到文件。网络下载带超时，
 * 超时的判定靠 reply 上的自定义属性而不是错误码 —— 被 abort 的请求
 * 错误码与"服务器主动断开"完全相同，只能自己标记。
 */
#pragma once

#include "FavoriteNodeJsonCodec.h"
#include "sqlite_repository/FavoriteNode.h"

#include <QList>
#include <QObject>
#include <QUrl>

class FavoriteNodeRepository;
class QNetworkAccessManager;
class QNetworkReply;

class FavoriteNodeImportExportService : public QObject {
    Q_OBJECT

public:
    explicit FavoriteNodeImportExportService(FavoriteNodeRepository *repository,
                                             QObject *parent = nullptr);

    /** @brief 调整 URL 导入的超时时间；主要给测试用。 */
    void setImportUrlTimeoutMs(int timeoutMs);

    bool importFromFile(const QUrl &fileUrl);
    void importFromUrl(const QUrl &url);
    bool exportToFile(const QUrl &fileUrl, const QList<FavoriteNode> &nodes);

signals:
    void importCompleted(int importedCount, int skippedCount);
    void exportCompleted();
    void operationFailed(const QString &message);

private:
    /** @brief 把解析结果落到仓库；同一批次内重复的地址只入一条。 */
    bool importParsedNodes(const FavoriteNodeJsonParseResult &parseResult);
    void handleImportUrlReply(QNetworkReply *reply);

    FavoriteNodeRepository *m_repository = nullptr;
    QNetworkAccessManager *m_networkAccessManager = nullptr;
    int m_importUrlTimeoutMs = 15000;
};
