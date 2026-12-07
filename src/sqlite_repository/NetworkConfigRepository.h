/**
 * @file NetworkConfigRepository.h
 * @brief 网络配置的持久化仓库。
 *
 * 存储采用两层结构：
 * - `network_configs`：一行一个配置，存主键、显示名与时间戳；
 * - `network_config_fields`：一行一个字段，值是 JSON。
 *
 * 为什么不把整个配置塞进一个 JSON blob：字段级存储让"改一个字段"只写一行，
 * 也让以后按字段做迁移或对比成为可能；代价是读一个配置要取几十行，
 * 因此 loadAll() 刻意做成批量查询而不是逐条加载。
 *
 * 仓库不持有连接的所有权，只保存 QSqlDatabase 的值拷贝（隐式共享）。
 */
#pragma once

#include "config/NetworkConf.h"

#include <QList>
#include <QObject>
#include <QSqlDatabase>

#include <optional>

class NetworkConfigRepository : public QObject {
    Q_OBJECT
public:
    explicit NetworkConfigRepository(QSqlDatabase db, QObject *parent = nullptr);

    /** @brief 保存完整配置：元数据与全部字段在同一事务内写入。 */
    bool save(const NetworkConf &config);

    /** @brief 只写一个字段（供增量保存使用）。 */
    bool saveField(const QString &instanceName, const QString &fieldName, const QVariant &value);

    /** @brief 读取单个配置；不存在返回 nullopt。 */
    std::optional<NetworkConf> load(const QString &instanceName) const;

    /** @brief 读取全部配置，按更新时间降序。 */
    QList<NetworkConf> loadAll() const;

    /** @brief 删除配置及其字段（字段行由外键级联删除）。 */
    bool remove(const QString &instanceName);

    bool exists(const QString &instanceName) const;

    /** @brief 生成 `BinEasytier-<uuid>` 形式的实例名，保证与现有配置不冲突。 */
    QString generateUniqueInstanceName() const;

    /** @brief 清空配置、字段与运行时缓存三张表。 */
    bool clearAll();

private:
    QSqlDatabase m_db;
};
