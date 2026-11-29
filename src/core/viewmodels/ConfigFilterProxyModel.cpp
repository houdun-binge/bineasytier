/**
 * @file ConfigFilterProxyModel.cpp
 * @brief 配置列表过滤代理实现
 */
#include "ConfigFilterProxyModel.h"

#include "ConfigListModel.h"

#include <QHash>
#include <QPair>
#include <QStringList>
#include <QVariantMap>

#include <algorithm>

namespace {
const QString kStateAll = QStringLiteral("all");
const QString kStateRunning = QStringLiteral("running");
const QString kStateStopped = QStringLiteral("stopped");
} // namespace

ConfigFilterProxyModel::ConfigFilterProxyModel(QObject *parent)
    : QSortFilterProxyModel(parent)
{
    // 不做二次排序，保持源模型的原始顺序
    setDynamicSortFilter(true);
    setSortCaseSensitivity(Qt::CaseInsensitive);

    // 过滤结果条目数变化时通知 count（自身信号，与源模型无关，构造时连一次即可）
    connect(this, &QAbstractItemModel::rowsInserted, this, [this]() { emit countChanged(); });
    connect(this, &QAbstractItemModel::rowsRemoved, this, [this]() { emit countChanged(); });
    connect(this, &QAbstractItemModel::modelReset, this, [this]() { emit countChanged(); });
}

void ConfigFilterProxyModel::setSourceModel(QAbstractItemModel *sourceModel)
{
    if (this->sourceModel() == sourceModel)
        return;

    if (this->sourceModel()) {
        this->sourceModel()->disconnect(this);
    }

    QSortFilterProxyModel::setSourceModel(sourceModel);

    if (sourceModel) {
        // 配置增删或整体重载后，标签分面与数量都要重算
        connect(sourceModel, &QAbstractItemModel::modelReset,
                this, &ConfigFilterProxyModel::rebuildTagFacets);
        connect(sourceModel, &QAbstractItemModel::rowsInserted,
                this, &ConfigFilterProxyModel::rebuildTagFacets);
        connect(sourceModel, &QAbstractItemModel::rowsRemoved,
                this, &ConfigFilterProxyModel::rebuildTagFacets);
        // 配置内容变更（含运行状态心跳）也要刷新；rebuildTagFacets 内部做了等值判断
        connect(sourceModel, &QAbstractItemModel::dataChanged,
                this, &ConfigFilterProxyModel::rebuildTagFacets);
    }

    // 过滤结果的增删都要通知 count
    rebuildTagFacets();
    emit countChanged();
}

void ConfigFilterProxyModel::setSearchText(const QString &text)
{
    const QString normalized = text.trimmed();
    if (m_searchText == normalized)
        return;
    m_searchText = normalized;
    emit searchTextChanged();
    applyFilterChange();
}

void ConfigFilterProxyModel::setStateFilter(const QString &filter)
{
    const QString normalized = filter.isEmpty() ? kStateAll : filter;
    if (m_stateFilter == normalized)
        return;
    m_stateFilter = normalized;
    emit stateFilterChanged();
    applyFilterChange();
}

void ConfigFilterProxyModel::setTagFilter(const QString &tag)
{
    if (m_tagFilter == tag)
        return;
    m_tagFilter = tag;
    emit tagFilterChanged();
    applyFilterChange();
}

int ConfigFilterProxyModel::count() const
{
    return rowCount();
}

bool ConfigFilterProxyModel::hasActiveFilter() const
{
    return !m_searchText.isEmpty()
           || m_stateFilter != kStateAll
           || !m_tagFilter.isEmpty();
}

void ConfigFilterProxyModel::clearFilters()
{
    bool changed = false;

    if (!m_searchText.isEmpty()) {
        m_searchText.clear();
        emit searchTextChanged();
        changed = true;
    }
    if (m_stateFilter != kStateAll) {
        m_stateFilter = kStateAll;
        emit stateFilterChanged();
        changed = true;
    }
    if (!m_tagFilter.isEmpty()) {
        m_tagFilter.clear();
        emit tagFilterChanged();
        changed = true;
    }

    if (changed)
        applyFilterChange();
}

void ConfigFilterProxyModel::applyFilterChange()
{
    invalidateFilter();
    emit filtersChanged();
    emit countChanged();
}

bool ConfigFilterProxyModel::filterAcceptsRow(int sourceRow, const QModelIndex &sourceParent) const
{
    QAbstractItemModel *src = sourceModel();
    if (!src)
        return false;

    const QModelIndex index = src->index(sourceRow, 0, sourceParent);
    if (!index.isValid())
        return false;

    // ---- 运行状态 ----
    if (m_stateFilter != kStateAll) {
        const bool running = index.data(ConfigListModel::RunningRole).toBool();
        if (m_stateFilter == kStateRunning && !running)
            return false;
        if (m_stateFilter == kStateStopped && running)
            return false;
    }

    // ---- 特征标签 ----
    if (!m_tagFilter.isEmpty()) {
        const QStringList tags = index.data(ConfigListModel::TagsRole).toStringList();
        if (!tags.contains(m_tagFilter))
            return false;
    }

    // ---- 关键字 ----
    if (!m_searchText.isEmpty()) {
        // 显示名与实例名优先，其次虚拟 IP 与主机名：用户常拿 IP 反查配置
        const QStringList fields = {
            index.data(ConfigListModel::DisplayNameRole).toString(),
            index.data(ConfigListModel::InstanceNameRole).toString(),
            index.data(ConfigListModel::VirtualIpRole).toString(),
            index.data(ConfigListModel::HostnameRole).toString(),
        };

        bool matched = false;
        for (const QString &field : fields) {
            if (!field.isEmpty() && field.contains(m_searchText, Qt::CaseInsensitive)) {
                matched = true;
                break;
            }
        }
        if (!matched)
            return false;
    }

    return true;
}

void ConfigFilterProxyModel::rebuildTagFacets()
{
    QAbstractItemModel *src = sourceModel();
    if (!src) {
        if (!m_tagFacets.isEmpty()) {
            m_tagFacets.clear();
            emit tagFacetsChanged();
        }
        return;
    }

    QHash<QString, int> counter;
    const int rows = src->rowCount();
    for (int row = 0; row < rows; ++row) {
        const QModelIndex index = src->index(row, 0);
        const QStringList tags = index.data(ConfigListModel::TagsRole).toStringList();
        for (const QString &tag : tags) {
            if (!tag.isEmpty())
                counter[tag] += 1;
        }
    }

    // 按数量降序，数量相同时按键名，保证两次重建顺序稳定（否则等值判断永远不成立）
    QList<QPair<QString, int>> ordered;
    ordered.reserve(counter.size());
    for (auto it = counter.cbegin(); it != counter.cend(); ++it)
        ordered.append({it.key(), it.value()});

    std::sort(ordered.begin(), ordered.end(),
              [](const QPair<QString, int> &a, const QPair<QString, int> &b) {
                  if (a.second != b.second)
                      return a.second > b.second;
                  return a.first < b.first;
              });

    QVariantList facets;
    facets.reserve(ordered.size());
    for (const auto &entry : ordered) {
        QVariantMap item;
        item.insert(QStringLiteral("key"), entry.first);
        item.insert(QStringLiteral("count"), entry.second);
        facets.append(item);
    }

    // 选中的标签已经不再存在时自动取消，否则会留下一个永远为空的筛选条件
    if (!m_tagFilter.isEmpty() && !counter.contains(m_tagFilter)) {
        m_tagFilter.clear();
        emit tagFilterChanged();
        invalidateFilter();
        emit filtersChanged();
        emit countChanged();
    }

    if (facets == m_tagFacets)
        return;

    m_tagFacets = facets;
    emit tagFacetsChanged();
}
