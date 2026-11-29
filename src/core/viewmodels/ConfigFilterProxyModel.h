/**
 * @file ConfigFilterProxyModel.h
 * @brief 配置列表的过滤代理模型（关键字 / 运行状态 / 特征标签三维过滤）
 *
 * 作为 ConfigListModel 与总览页 GridView 之间的中间层，只影响使用方，
 * 不改变源模型的顺序与内容。三个过滤维度互相 AND：
 *   - searchText：匹配显示名、实例名、虚拟 IP、主机名（大小写不敏感）
 *   - stateFilter：all / running / stopped
 *   - tagFilter：单个特征标签键名（与 ConfigListModel::TagsRole 的稳定键名一致）
 *
 * 标签键名保持英文稳定标识（private / kcp…），显示文案由 QML 侧 tagLabel() 映射，
 * 避免把翻译结果写进过滤条件。
 */
#pragma once

#include <QSortFilterProxyModel>
#include <QVariantList>

class ConfigFilterProxyModel : public QSortFilterProxyModel {
    Q_OBJECT
    /// 关键字搜索文本（去空白后匹配）
    Q_PROPERTY(QString searchText READ searchText WRITE setSearchText NOTIFY searchTextChanged FINAL)
    /// 运行状态过滤：all / running / stopped
    Q_PROPERTY(QString stateFilter READ stateFilter WRITE setStateFilter NOTIFY stateFilterChanged FINAL)
    /// 特征标签过滤键名，空字符串表示不限
    Q_PROPERTY(QString tagFilter READ tagFilter WRITE setTagFilter NOTIFY tagFilterChanged FINAL)
    /// 过滤后的条目数（QAbstractItemModel 不向 QML 暴露 rowCount）
    Q_PROPERTY(int count READ count NOTIFY countChanged FINAL)
    /// 是否存在任一过滤条件（供界面区分「无配置」与「无匹配」两种空态）
    Q_PROPERTY(bool hasActiveFilter READ hasActiveFilter NOTIFY filtersChanged FINAL)
    /// 当前配置集合中实际出现的标签分面：[{ key, count }, ...]，按数量降序
    Q_PROPERTY(QVariantList tagFacets READ tagFacets NOTIFY tagFacetsChanged FINAL)

public:
    explicit ConfigFilterProxyModel(QObject *parent = nullptr);

    /// 接管源模型并重新连接其数据变化信号
    void setSourceModel(QAbstractItemModel *sourceModel) override;

    QString searchText() const { return m_searchText; }
    void setSearchText(const QString &text);

    QString stateFilter() const { return m_stateFilter; }
    void setStateFilter(const QString &filter);

    QString tagFilter() const { return m_tagFilter; }
    void setTagFilter(const QString &tag);

    int count() const;

    bool hasActiveFilter() const;

    QVariantList tagFacets() const { return m_tagFacets; }

    /// 一次性清空三个过滤条件
    Q_INVOKABLE void clearFilters();

signals:
    void searchTextChanged();
    void stateFilterChanged();
    void tagFilterChanged();
    void countChanged();
    void filtersChanged();
    void tagFacetsChanged();

protected:
    bool filterAcceptsRow(int sourceRow, const QModelIndex &sourceParent) const override;

private:
    /// 重新聚合标签分面；内容未变时不发信号，避免心跳刷新引起界面抖动
    void rebuildTagFacets();
    /// 过滤条件变更的统一出口：刷新过滤结果并通知 filtersChanged
    void applyFilterChange();

    QString m_searchText;
    QString m_stateFilter = QStringLiteral("all");
    QString m_tagFilter;
    QVariantList m_tagFacets;
};
