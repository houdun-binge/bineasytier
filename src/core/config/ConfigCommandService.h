/**
 * @file ConfigCommandService.h
 * @brief 配置的增删改命令层。
 *
 * 这一层只做三件事：生成不冲突的名字、把仓库调用包成可展示的结果、
 * 在写库前做必要的空值判断。真正的字段校验与序列化不在这里 ——
 * 前者属于 ConfigValidator，后者属于仓储层，混在一起会让"改一个字段
 * 要动三个文件"。
 */
#pragma once

#include "config/NetworkConf.h"
#include "core/config/ConfigOperationResult.h"

#include <QList>
#include <QObject>

#include <optional>

class NetworkConfigRepository;

class ConfigCommandService : public QObject
{
    Q_OBJECT

public:
    explicit ConfigCommandService(NetworkConfigRepository *repository, QObject *parent = nullptr);

    /** @brief 读取单个配置；不存在返回 nullopt（而非抛异常或返回默认值）。 */
    std::optional<NetworkConf> load(const QString &instanceName) const;

    /** @brief 读取全部配置；仓库不可用时返回空列表。 */
    QList<NetworkConf> loadAll() const;

    /** @brief 直接保存（编辑器每次改字段后的落盘路径）。 */
    bool save(const NetworkConf &conf) const;

    /** @brief 新建配置：分配唯一实例名与"新配置 N"显示名后立即入库。 */
    ConfigOperationResult createNewConfig();

    ConfigOperationResult deleteConfig(const QString &instanceName);

    /**
     * @brief 只改显示名，不触碰其余字段。
     *
     * 走"读-改-写"而不是带字段的 UPDATE，是因为显示名在另一张表里，
     * 而且改名不应该让配置的脏标记变成 true。
     */
    ConfigOperationResult renameConfig(const QString &instanceName, const QString &newDisplayName);

private:
    /** @brief 取最小的未占用编号，生成"新配置 N"。 */
    QString generateDisplayName() const;

    NetworkConfigRepository *m_repository = nullptr;
};
