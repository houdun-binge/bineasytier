/**
 * @file FavoriteNodeViewModel.h
 * @brief 收藏节点列表视图模型
 *
 * 管理 favorite_nodes 表（经 FavoriteNodeRepository）的增删改查，作为 QML ListView
 * 的数据源。列表骨架（整表替换 / 增量插入 / 逐行改写 / 数量通知）来自
 * bineasytier::runtime::ItemListModel，本类只写字段映射与 CRUD 语义。
 */
#pragma once
#include <QAbstractListModel>

#include "core/runtime/ItemListModel.h"
#include "sqlite_repository/FavoriteNode.h"

class FavoriteNodeImportExportService;
class FavoriteNodeRepository;

/**
 * @brief 收藏节点列表 ViewModel，封装 FavoriteNodeRepository 的 CRUD 操作，作为 QML ListView 数据源
 */
class FavoriteNodeViewModel : public bineasytier::runtime::ItemListModel<FavoriteNode> {
    Q_OBJECT

    /// 当前收藏节点数量（便于 QML 显示"共 N 个"或控制空状态视图）
    Q_PROPERTY(int count READ count NOTIFY countChanged FINAL)

public:
    /// QML 可访问的数据角色枚举
    enum Roles {
        IdRole = Qt::UserRole + 1, ///< 节点主键 ID
        NameRole,                   ///< 用户自定义的节点名称
        UriRole,                    ///< 节点连接 URI
        PublicKeyRole               ///< 节点公钥
    };
    Q_ENUM(Roles)

    explicit FavoriteNodeViewModel(FavoriteNodeRepository *repository,
                                   FavoriteNodeImportExportService *importExportService,
                                   QObject *parent = nullptr);

    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    // ---- QML 可调用方法 ----

    /// 从数据库重新加载全部收藏节点
    Q_INVOKABLE void loadNodes();

    /// 添加新收藏节点（自动检查 URI 去重）
    Q_INVOKABLE bool addNode(const QString &name, const QString &uri, const QString &publicKey);

    /// 更新指定节点的所有字段
    Q_INVOKABLE bool updateNode(qint64 id, const QString &name, const QString &uri, const QString &publicKey);

    /// 删除指定节点
    Q_INVOKABLE bool removeNode(qint64 id);

    /// 清空全部收藏节点
    Q_INVOKABLE bool clearAll();

    /// 从 JSON 文件批量导入收藏节点
    Q_INVOKABLE bool importNodesFromFile(const QString &fileUrl);

    /// 从 http/https URL 批量导入收藏节点
    Q_INVOKABLE void importNodesFromUrl(const QString &url);

    /// 将当前收藏节点批量导出为 JSON 文件
    Q_INVOKABLE bool exportNodesToFile(const QString &fileUrl);

    /// 检查 URI 是否已存在（编辑时可排除当前节点自身）
    Q_INVOKABLE bool uriExists(const QString &uri, qint64 excludeId);

    /// 获取指定行节点的 URI（行号越界返回空串，供连通性批量测试遍历）
    Q_INVOKABLE QString uriAt(int row) const;

    /// 条目快照：下游（如导入节点列表）需要直接遍历，而不是逐行问 data()
    const QList<FavoriteNode> &nodes() const { return items(); }

signals:
    /// 操作失败时发射，QML 层展示错误提示
    void errorOccurred(const QString &message);
    /// 批量导入完成时发射，由应用装配层转发为系统托盘消息
    void importCompleted(int importedCount, int skippedCount);
    /// 批量导出完成时发射，由应用装配层转发为系统托盘消息
    void exportCompleted();
    /// 节点数量变化时发射（增/删/清空后）
    void countChanged();

private:
    /// 行数变化后回调：模型只暴露数量，内容变化由 insert/remove/dataChanged 自己通知
    void itemsReplaced(int previousCount) override;

    /// 统一失败出口：发出错误信号并返回 false，避免每个分支重复两行
    bool failWith(const QString &message);

    /// 名称与地址都不得为空；通过时返回空串
    QString validateInput(const QString &name, const QString &uri) const;

    /// 按主键定位行号，找不到返回 -1
    int rowOfId(qint64 id) const;

    void wireImportExportService();

    FavoriteNodeRepository *m_repo = nullptr;                         ///< 节点持久化仓库，非所有权
    FavoriteNodeImportExportService *m_importExportService = nullptr;  ///< 批量导入导出服务，非所有权
};
