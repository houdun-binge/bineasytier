/**
 * @file ImportNodesViewModel.h
 * @brief 导入节点列表 ViewModel
 *
 * 把用户收藏的节点整理成「可勾选列表」供导入对话框使用：勾选状态在模型内维护，
 * 导入时由 selectedNodes() 取回选中项。BinEasyTier 不内置任何第三方公共节点，
 * 因此数据源只有收藏节点这一路。
 */
#pragma once

#include <QAbstractListModel>
#include <QPointer>
#include <QVariantList>

#include "core/runtime/ItemListModel.h"

class FavoriteNodeViewModel;

/// 一个可导入的节点条目
struct ImportNodeItem {
    QString name;         ///< 节点名称
    QString uri;          ///< 节点地址
    QString publicKey;    ///< 可选公钥
    bool checked = false; ///< 是否已勾选
    QString section;      ///< 分组标签（当前只有"收藏节点"一组）

    /// 逐字段相等：列表骨架据此判断重载前后是否真的是同一批数据
    bool operator==(const ImportNodeItem &) const = default;
};

/**
 * @brief 导入节点列表 ViewModel，支持多选勾选与分组标签
 */
class ImportNodesViewModel : public bineasytier::runtime::ItemListModel<ImportNodeItem> {
    Q_OBJECT
    /// 当前可选节点总数
    Q_PROPERTY(int count READ count NOTIFY countChanged FINAL)

public:
    /// QML 可访问的数据角色枚举
    enum Roles {
        NameRole = Qt::UserRole + 1, ///< 节点显示名称
        UriRole,                      ///< 节点连接 URI
        PublicKeyRole,                ///< 节点公钥
        CheckedRole,                  ///< 是否已勾选（多选状态）
        SectionRole                   ///< 分组标签（"收藏节点" / "公共节点"）
    };
    Q_ENUM(Roles)

    /**
     * @brief 构造导入节点 ViewModel
     * @param favoriteNodes 收藏节点 ViewModel（唯一数据源，非所有权）
     * @param parent 父 QObject
     */
    explicit ImportNodesViewModel(FavoriteNodeViewModel *favoriteNodes,
                                  QObject *parent = nullptr);

    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    bool setData(const QModelIndex &index, const QVariant &value, int role) override;
    Qt::ItemFlags flags(const QModelIndex &index) const override;
    QHash<int, QByteArray> roleNames() const override;

    /// 从收藏节点重建可选列表（勾选状态会归零）
    Q_INVOKABLE void reload();
    /// 设置指定行的勾选状态
    Q_INVOKABLE void setChecked(int row, bool checked);
    /// 当前所有已勾选节点的 {uri, publicKey} 列表
    Q_INVOKABLE QVariantList selectedNodes() const;

signals:
    /// 节点数量变化时发射
    void countChanged();

private:
    void itemsReplaced(int previousCount) override;

    QPointer<FavoriteNodeViewModel> m_favoriteNodes; ///< 收藏节点数据源
};
