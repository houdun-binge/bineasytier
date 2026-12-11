/**
 * @file DatabaseConnection.h
 * @brief SQLite 连接与表结构迁移。
 *
 * 一个实例对应一条具名连接，连接名用 UUID 生成，因此同一进程里可以
 * 同时开多个库（测试大量依赖这一点）而不会在 Qt 的连接池里撞名。
 */
#pragma once

#include <QSqlDatabase>
#include <QString>

class DatabaseConnection {
public:
    explicit DatabaseConnection(const QString &dbPath);
    ~DatabaseConnection();

    DatabaseConnection(const DatabaseConnection &) = delete;
    DatabaseConnection &operator=(const DatabaseConnection &) = delete;

    /**
     * @brief 打开连接并把表结构升到当前版本。
     * @return 打开成功、PRAGMA 生效、迁移全部提交时为 true
     *
     * 迁移整体在一个事务里执行：要么全部建好，要么一个都不留。
     * 原实现逐条执行，中途失败会留下半套表，下次启动时又因为
     * IF NOT EXISTS 看起来"正常"，问题被推迟到真正写数据时才暴露。
     */
    bool open();

    /** @brief 取得连接句柄（值语义，隐式共享）。 */
    QSqlDatabase database() const;

    /** @brief 执行建表与索引迁移；open() 内部会调用。 */
    bool runMigrations();

    /** @brief 数据库文件路径。 */
    QString path() const { return m_dbPath; }

    /** @brief 默认数据库路径：AppConfigLocation/bineasytier.db，目录会自动创建。 */
    static QString defaultDatabasePath();

    /**
     * @brief 把上一代品牌遗留的 binet.db 原地接管为 bineasytier.db。
     *
     * 主库与 -wal/-shm 必须整体搬迁：binet 时代同样启用 WAL，只改名主库会把
     * 尚未 checkpoint 的事务留在旧 WAL 里，等于丢掉最近一次写入。
     * 目标库已存在时不动作，返回 false。
     *
     * @param configDir 配置目录；空串表示 AppConfigLocation
     * @return true 表示本次调用完成了接管
     */
    static bool adoptLegacyDatabase(const QString &configDir = QString());

    /** @brief 当前代码期望的表结构版本，写入 SQLite 的 user_version。 */
    static int schemaVersion();

private:
    QString m_dbPath;
    QString m_connectionName;
};
