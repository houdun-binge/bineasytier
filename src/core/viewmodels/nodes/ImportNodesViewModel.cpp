/**
 * @file ImportNodesViewModel.cpp
 * @brief ImportNodesViewModel 实现
 */
#include "ImportNodesViewModel.h"

#include "core/viewmodels/FavoriteNodeViewModel.h"

namespace {
/// 当前唯一的数据来源。保留分组字段是为了列表仍按「分区」渲染，未来加数据源时不必改 QML。
const QString kFavoriteSection = QStringLiteral("收藏节点");
}  // namespace

ImportNodesViewModel::ImportNodesViewModel(FavoriteNodeViewModel *favoriteNodes, QObject *parent)
    : ItemListModel<ImportNodeItem>(parent)
    , m_favoriteNodes(favoriteNodes)
{
}

QVariant ImportNodesViewModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= items().size())
        return {};

    const ImportNodeItem &item = items().at(index.row());
    switch (role) {
    case NameRole:
    case Qt::DisplayRole:
        return item.name;
    case UriRole:
        return item.uri;
    case PublicKeyRole:
        return item.publicKey;
    case CheckedRole:
        return item.checked;
    case SectionRole:
        return item.section;
    default:
        return {};
    }
}

bool ImportNodesViewModel::setData(const QModelIndex &index, const QVariant &value, int role)
{
    // 本模型只有勾选状态可写，其余角色来自仓库，改不动
    if (!index.isValid() || role != CheckedRole)
        return false;

    const int row = index.row();
    if (row < 0 || row >= items().size())
        return false;

    const bool checked = value.toBool();
    if (items().at(row).checked == checked)
        return true;  // 值未变：视为成功但不惊动视图

    mutateRow(row, [checked](ImportNodeItem &item) { item.checked = checked; });
    return true;
}

Qt::ItemFlags ImportNodesViewModel::flags(const QModelIndex &index) const
{
    Qt::ItemFlags itemFlags = QAbstractListModel::flags(index);
    // 可编辑标志是 QML CheckBox 能回写勾选状态的前提
    if (index.isValid())
        itemFlags |= Qt::ItemIsEditable;
    return itemFlags;
}

QHash<int, QByteArray> ImportNodesViewModel::roleNames() const
{
    return {
        {NameRole, "name"},
        {UriRole, "uri"},
        {PublicKeyRole, "publicKey"},
        {CheckedRole, "checked"},
        {SectionRole, "section"},
    };
}

void ImportNodesViewModel::reload()
{
    QList<ImportNodeItem> rebuilt;
    if (m_favoriteNodes) {
        const QList<FavoriteNode> favorites = m_favoriteNodes->nodes();
        rebuilt.reserve(favorites.size());
        for (const FavoriteNode &node : favorites) {
            if (node.uri.isEmpty())
                continue;  // 没有地址的条目导不进来
            rebuilt.append(ImportNodeItem{node.name, node.uri, node.publicKey, false, kFavoriteSection});
        }
    }

    // 公共节点数据源已移除：不内置任何第三方公益节点，仅保留用户收藏
    replaceAll(std::move(rebuilt));
}

void ImportNodesViewModel::setChecked(int row, bool checked)
{
    setData(index(row, 0), checked, CheckedRole);
}

QVariantList ImportNodesViewModel::selectedNodes() const
{
    QVariantList selected;
    for (const ImportNodeItem &item : items()) {
        if (!item.checked)
            continue;
        selected.append(QVariantMap{
            {QStringLiteral("uri"), item.uri},
            {QStringLiteral("publicKey"), item.publicKey},
        });
    }
    return selected;
}

void ImportNodesViewModel::itemsReplaced(int previousCount)
{
    if (previousCount != count())
        emit countChanged();
}
