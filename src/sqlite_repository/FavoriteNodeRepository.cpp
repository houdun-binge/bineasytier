/**
 * @file FavoriteNodeRepository.cpp
 *
 * 相比原实现的两个改动：
 * 1. add() 不再"先 SELECT 查重再 INSERT"（TOCTOU 窗口 + 两次往返），
 *    改用 `INSERT OR IGNORE` 后检查受影响行数，一条语句给出结论。
 * 2. update() 把"URI 是否与他人冲突"并入 UPDATE 的 WHERE 条件，
 *    冲突与"id 不存在"统一表现为"没有行被更新"，调用方只需判断成败。
 */
#include "FavoriteNodeRepository.h"

#include "SqlSupport.h"
#include "log/LogBus.h"

#include <QDateTime>

FavoriteNodeRepository::FavoriteNodeRepository(QSqlDatabase db, QObject *parent)
    : QObject(parent)
    , m_db(std::move(db))
{
}

QList<FavoriteNode> FavoriteNodeRepository::loadAll() const
{
    QList<FavoriteNode> result;

    bineasytier::sql::Statement statement(
        m_db,
        QStringLiteral(
            "SELECT id, name, uri, public_key, created_at FROM favorite_nodes "
            "ORDER BY created_at DESC"),
        "FavoriteNodeRepository::loadAll");
    if (!statement.exec()) {
        return result;
    }

    QSqlQuery &query = statement.query();
    while (query.next()) {
        FavoriteNode node;
        node.id = query.value(0).toLongLong();
        node.name = query.value(1).toString();
        node.uri = query.value(2).toString();
        node.publicKey = query.value(3).toString();
        node.createdAt = query.value(4).toLongLong();
        result.append(node);
    }
    return result;
}

std::optional<FavoriteNode> FavoriteNodeRepository::add(const QString &name, const QString &uri,
                                                        const QString &publicKey)
{
    const QString trimmedName = name.trimmed();
    const QString trimmedUri = uri.trimmed();
    if (trimmedName.isEmpty() || trimmedUri.isEmpty()) {
        bineasytier::log::warning(bineasytier::log::Channel::Storage,
                            QStringLiteral("新增收藏节点被拒绝：名称或地址为空"),
                            QStringLiteral("FavoriteNode"));
        return std::nullopt;
    }

    const qint64 now = QDateTime::currentMSecsSinceEpoch();

    // OR IGNORE 把"URI 已存在"变成"插入 0 行"，不必再来回查一次
    bineasytier::sql::Statement insert(
        m_db,
        QStringLiteral(
            "INSERT OR IGNORE INTO favorite_nodes (name, uri, public_key, created_at) "
            "VALUES (?, ?, ?, ?)"),
        "FavoriteNodeRepository::add");
    insert.bind(trimmedName).bind(trimmedUri).bind(publicKey.trimmed()).bind(now);
    if (!insert.exec()) {
        return std::nullopt;
    }
    if (insert.query().numRowsAffected() == 0) {
        bineasytier::log::info(bineasytier::log::Channel::Storage,
                         QStringLiteral("收藏地址已存在，跳过：%1").arg(trimmedUri),
                         QStringLiteral("FavoriteNode"));
        return std::nullopt;
    }

    FavoriteNode node;
    node.id = insert.query().lastInsertId().toLongLong();
    node.name = trimmedName;
    node.uri = trimmedUri;
    node.publicKey = publicKey.trimmed();
    node.createdAt = now;
    return node;
}

bool FavoriteNodeRepository::update(qint64 id, const QString &name, const QString &uri,
                                    const QString &publicKey)
{
    const QString trimmedUri = uri.trimmed();
    if (id < 0 || name.trimmed().isEmpty() || trimmedUri.isEmpty()) {
        bineasytier::log::warning(bineasytier::log::Channel::Storage,
                            QStringLiteral("更新收藏节点被拒绝：参数不完整"),
                            QStringLiteral("FavoriteNode"));
        return false;
    }

    // 唯一性冲突并入 WHERE：冲突时受影响行数为 0，与 id 不存在是同一结果
    bineasytier::sql::Statement statement(
        m_db,
        QStringLiteral(
            "UPDATE favorite_nodes SET name = ?, uri = ?, public_key = ? "
            "WHERE id = ? AND NOT EXISTS ("
            "  SELECT 1 FROM favorite_nodes WHERE uri = ? AND id != ?"
            ")"),
        "FavoriteNodeRepository::update");
    statement.bind(name.trimmed())
        .bind(trimmedUri)
        .bind(publicKey.trimmed())
        .bind(id)
        .bind(trimmedUri)
        .bind(id);
    if (!statement.exec()) {
        return false;
    }
    if (statement.query().numRowsAffected() == 0) {
        bineasytier::log::info(bineasytier::log::Channel::Storage,
                         QStringLiteral("更新未生效（地址冲突或节点不存在）：id=%1 uri=%2")
                             .arg(id)
                             .arg(trimmedUri),
                         QStringLiteral("FavoriteNode"));
        return false;
    }
    return true;
}

bool FavoriteNodeRepository::remove(qint64 id)
{
    // 删除不存在的 id 视为成功：调用方可能连点两次删除
    bineasytier::sql::Statement statement(
        m_db, QStringLiteral("DELETE FROM favorite_nodes WHERE id = ?"),
        "FavoriteNodeRepository::remove");
    statement.bind(id);
    return statement.exec();
}

bool FavoriteNodeRepository::clear()
{
    return bineasytier::sql::exec(m_db, QStringLiteral("DELETE FROM favorite_nodes"),
                            "FavoriteNodeRepository::clear");
}

bool FavoriteNodeRepository::existsByUri(const QString &uri, qint64 excludeId) const
{
    bineasytier::sql::Statement statement(
        m_db,
        excludeId >= 0
            ? QStringLiteral("SELECT 1 FROM favorite_nodes WHERE uri = ? AND id != ?")
            : QStringLiteral("SELECT 1 FROM favorite_nodes WHERE uri = ?"),
        "FavoriteNodeRepository::existsByUri");
    statement.bind(uri);
    if (excludeId >= 0) {
        statement.bind(excludeId);
    }
    return statement.exec() && statement.query().next();
}
