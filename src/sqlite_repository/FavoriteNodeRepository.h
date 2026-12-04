/**
 * @file FavoriteNodeRepository.h
 * @brief 收藏节点的持久化（favorite_nodes 表）。
 *
 * uri 列有 UNIQUE 约束，"同一节点不能收藏两次"由数据库保证，
 * 仓储只负责把这个约束翻译成可读的返回值。
 */
#pragma once

#include "FavoriteNode.h"

#include <QList>
#include <QObject>
#include <QSqlDatabase>

#include <optional>

class FavoriteNodeRepository : public QObject {
    Q_OBJECT
public:
    explicit FavoriteNodeRepository(QSqlDatabase db, QObject *parent = nullptr);

    /** @brief 全部收藏，按收藏时间倒序。 */
    QList<FavoriteNode> loadAll() const;

    /**
     * @brief 新增收藏。
     * @return 成功返回带 id 与时间戳的节点；名称/地址为空或地址已存在返回 nullopt
     */
    std::optional<FavoriteNode> add(const QString &name, const QString &uri,
                                    const QString &publicKey = {});

    /**
     * @brief 更新收藏。
     * @return 仅当确实改动了行才为 true —— 地址与他人冲突或 id 不存在都为 false
     */
    bool update(qint64 id, const QString &name, const QString &uri, const QString &publicKey);

    /** @brief 删除；id 不存在也算成功（幂等）。 */
    bool remove(qint64 id);

    bool clear();

    /** @brief 地址是否已被收藏；excludeId 用于编辑时排除自身。 */
    bool existsByUri(const QString &uri, qint64 excludeId = -1) const;

private:
    QSqlDatabase m_db;
};
