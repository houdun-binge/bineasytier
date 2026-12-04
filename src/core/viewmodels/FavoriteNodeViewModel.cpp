/**
 * @file FavoriteNodeViewModel.cpp
 * @brief FavoriteNodeViewModel 实现
 *
 * CRUD 的统一顺序是：先校验输入 → 再写仓库 → 最后改模型。仓库是唯一事实来源，
 * 模型只跟着走：新增插头、更新就地改写、删除移除对应行，都不做整表重载。
 */
#include "FavoriteNodeViewModel.h"

#include "core/favorite/FavoriteNodeImportExportService.h"
#include "sqlite_repository/FavoriteNodeRepository.h"

#include <QUrl>

#include <optional>

FavoriteNodeViewModel::FavoriteNodeViewModel(FavoriteNodeRepository *repository,
                                             FavoriteNodeImportExportService *importExportService,
                                             QObject *parent)
    : ItemListModel<FavoriteNode>(parent)
    , m_repo(repository)
    , m_importExportService(importExportService)
{
    wireImportExportService();
    loadNodes();
}

// ==================== 字段映射 ====================

QVariant FavoriteNodeViewModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= items().size())
        return {};

    const FavoriteNode &node = items().at(index.row());
    switch (role) {
    case IdRole:
        return node.id;
    case NameRole:
    case Qt::DisplayRole:
        return node.name;
    case UriRole:
        return node.uri;
    case PublicKeyRole:
        return node.publicKey;
    default:
        return {};
    }
}

QHash<int, QByteArray> FavoriteNodeViewModel::roleNames() const
{
    return {
        {IdRole, "nodeId"},
        {NameRole, "nodeName"},
        {UriRole, "nodeUri"},
        {PublicKeyRole, "nodePublicKey"},
    };
}

// ==================== 列表维护 ====================

void FavoriteNodeViewModel::loadNodes()
{
    if (!m_repo)
        return;
    replaceAll(m_repo->loadAll());
}

void FavoriteNodeViewModel::itemsReplaced(int previousCount)
{
    if (previousCount != count())
        emit countChanged();
}

// ==================== CRUD ====================

bool FavoriteNodeViewModel::addNode(const QString &name, const QString &uri, const QString &publicKey)
{
    if (!m_repo)
        return failWith(QStringLiteral("收藏节点仓库不可用"));

    const QString invalid = validateInput(name, uri);
    if (!invalid.isEmpty())
        return failWith(invalid);

    if (m_repo->existsByUri(uri.trimmed()))
        return failWith(QStringLiteral("节点地址已存在"));

    const std::optional<FavoriteNode> created = m_repo->add(name, uri, publicKey);
    if (!created.has_value())
        return failWith(QStringLiteral("添加节点失败"));

    // 与 loadAll 的"最新在前"排序一致：新行插在头部
    prependItem(created.value());
    return true;
}

bool FavoriteNodeViewModel::updateNode(qint64 id, const QString &name, const QString &uri,
                                       const QString &publicKey)
{
    if (!m_repo)
        return failWith(QStringLiteral("收藏节点仓库不可用"));

    const QString invalid = validateInput(name, uri);
    if (!invalid.isEmpty())
        return failWith(invalid);

    if (!m_repo->update(id, name, uri, publicKey))
        return failWith(QStringLiteral("更新节点失败"));

    const int row = rowOfId(id);
    if (row < 0)
        return false;  // 仓库已更新但模型里没有该行：如实报告失败，等下一次重载

    mutateRow(row, [&](FavoriteNode &node) {
        node.name = name.trimmed();
        node.uri = uri.trimmed();
        node.publicKey = publicKey.trimmed();
    });
    return true;
}

bool FavoriteNodeViewModel::removeNode(qint64 id)
{
    if (!m_repo)
        return failWith(QStringLiteral("收藏节点仓库不可用"));

    const int row = rowOfId(id);
    if (row < 0)
        return false;

    if (!m_repo->remove(id))
        return failWith(QStringLiteral("删除节点失败"));

    removeRowAt(row);
    return true;
}

bool FavoriteNodeViewModel::clearAll()
{
    if (!m_repo)
        return failWith(QStringLiteral("收藏节点仓库不可用"));

    if (!m_repo->clear())
        return failWith(QStringLiteral("清空节点列表失败"));

    replaceAll({});
    return true;
}

// ==================== 导入导出 ====================

bool FavoriteNodeViewModel::importNodesFromFile(const QString &fileUrl)
{
    if (!m_importExportService)
        return failWith(QStringLiteral("收藏节点导入导出服务不可用"));
    return m_importExportService->importFromFile(QUrl(fileUrl));
}

void FavoriteNodeViewModel::importNodesFromUrl(const QString &url)
{
    if (!m_importExportService) {
        failWith(QStringLiteral("收藏节点导入导出服务不可用"));
        return;
    }
    m_importExportService->importFromUrl(QUrl(url.trimmed()));
}

bool FavoriteNodeViewModel::exportNodesToFile(const QString &fileUrl)
{
    if (!m_importExportService)
        return failWith(QStringLiteral("收藏节点导入导出服务不可用"));
    return m_importExportService->exportToFile(QUrl(fileUrl), items());
}

// ==================== 查询 ====================

bool FavoriteNodeViewModel::uriExists(const QString &uri, qint64 excludeId)
{
    return m_repo && m_repo->existsByUri(uri.trimmed(), excludeId);
}

QString FavoriteNodeViewModel::uriAt(int row) const
{
    if (row < 0 || row >= items().size())
        return {};
    return items().at(row).uri;
}

// ==================== 内部辅助 ====================

bool FavoriteNodeViewModel::failWith(const QString &message)
{
    emit errorOccurred(message);
    return false;
}

QString FavoriteNodeViewModel::validateInput(const QString &name, const QString &uri) const
{
    if (name.trimmed().isEmpty() || uri.trimmed().isEmpty())
        return QStringLiteral("节点名称和地址不能为空");
    return {};
}

int FavoriteNodeViewModel::rowOfId(qint64 id) const
{
    for (int row = 0; row < items().size(); ++row) {
        if (items().at(row).id == id)
            return row;
    }
    return -1;
}

void FavoriteNodeViewModel::wireImportExportService()
{
    if (!m_importExportService)
        return;

    connect(m_importExportService, &FavoriteNodeImportExportService::operationFailed,
            this, &FavoriteNodeViewModel::errorOccurred);
    // 批量导入会一次写入多行：仓库是权威，重载一次比逐条插入更省事也更快
    connect(m_importExportService, &FavoriteNodeImportExportService::importCompleted,
            this, [this](int importedCount, int skippedCount) {
                loadNodes();
                emit importCompleted(importedCount, skippedCount);
            });
    connect(m_importExportService, &FavoriteNodeImportExportService::exportCompleted,
            this, &FavoriteNodeViewModel::exportCompleted);
}
