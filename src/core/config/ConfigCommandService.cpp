/**
 * @file ConfigCommandService.cpp
 */
#include "ConfigCommandService.h"

#include "sqlite_repository/NetworkConfigRepository.h"

#include <QSet>

ConfigCommandService::ConfigCommandService(NetworkConfigRepository *repository, QObject *parent)
    : QObject(parent)
    , m_repository(repository)
{
}

std::optional<NetworkConf> ConfigCommandService::load(const QString &instanceName) const
{
    // 仓库负责字段级反序列化，这里不重复判断字段是否齐全
    if (!m_repository) {
        return std::nullopt;
    }
    return m_repository->load(instanceName);
}

QList<NetworkConf> ConfigCommandService::loadAll() const
{
    return m_repository ? m_repository->loadAll() : QList<NetworkConf>{};
}

bool ConfigCommandService::save(const NetworkConf &conf) const
{
    return m_repository && m_repository->save(conf);
}

ConfigOperationResult ConfigCommandService::createNewConfig()
{
    if (!m_repository) {
        return ConfigOperationResult::fail(QStringLiteral("配置仓库不可用，无法新建配置"));
    }

    const QString instanceName = m_repository->generateUniqueInstanceName();
    NetworkConf conf(instanceName);
    conf.displayName = generateDisplayName();

    if (!m_repository->save(conf)) {
        return ConfigOperationResult::fail(QStringLiteral("新建配置写入失败"));
    }
    return ConfigOperationResult::ok(instanceName);
}

ConfigOperationResult ConfigCommandService::deleteConfig(const QString &instanceName)
{
    if (!m_repository) {
        return ConfigOperationResult::fail(QStringLiteral("配置仓库不可用，无法删除配置"));
    }
    if (!m_repository->remove(instanceName)) {
        return ConfigOperationResult::fail(QStringLiteral("删除配置失败: %1").arg(instanceName));
    }
    return ConfigOperationResult::ok(instanceName);
}

ConfigOperationResult ConfigCommandService::renameConfig(const QString &instanceName,
                                                         const QString &newDisplayName)
{
    const QString trimmed = newDisplayName.trimmed();
    if (trimmed.isEmpty()) {
        return ConfigOperationResult::fail(QStringLiteral("配置名称不能为空"));
    }
    if (!m_repository) {
        return ConfigOperationResult::fail(QStringLiteral("配置仓库不可用，无法重命名"));
    }

    const auto loaded = m_repository->load(instanceName);
    if (!loaded.has_value()) {
        return ConfigOperationResult::fail(QStringLiteral("配置不存在: %1").arg(instanceName));
    }

    NetworkConf conf = loaded.value();
    conf.displayName = trimmed;
    if (!m_repository->save(conf)) {
        return ConfigOperationResult::fail(QStringLiteral("重命名失败: %1").arg(instanceName));
    }
    return ConfigOperationResult::ok(instanceName);
}

QString ConfigCommandService::generateDisplayName() const
{
    // 先把已用名字收进集合再一次查空位：原实现是"每试一个编号就全表扫一遍"，
    // 配置一多就是平方级；而且没有上界，理论上会一直转下去。
    QSet<QString> taken;
    const QList<NetworkConf> configs = loadAll();
    taken.reserve(configs.size());
    for (const NetworkConf &conf : configs) {
        taken.insert(conf.displayName);
    }

    int counter = 1;
    QString candidate;
    do {
        candidate = QStringLiteral("新配置 %1").arg(counter++);
    } while (taken.contains(candidate));
    return candidate;
}
