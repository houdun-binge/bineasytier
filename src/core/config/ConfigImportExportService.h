/**
 * @file ConfigImportExportService.h
 * @brief 配置文件与分享链接的导入导出。
 *
 * 导入是异步的：需要先让 daemon 校验一遍配置，确认能跑起来才落库。
 * 校验失败时不会留下半成品记录，用户重试即可。
 *
 * 导出是同步的：只读库 + 拼字符串，没有 I/O 等待。
 */
#pragma once

#include "config/ConfigUrlCodec.h"
#include "core/config/ConfigOperationResult.h"

#include <QFuture>
#include <QObject>
#include <QUrl>

class DaemonApi;
class NetworkConfigRepository;

class ConfigImportExportService : public QObject
{
    Q_OBJECT

public:
    explicit ConfigImportExportService(NetworkConfigRepository *repository,
                                       DaemonApi *daemonApi,
                                       QObject *parent = nullptr);

    /** @brief 从 TOML 文件导入；文件名（去扩展名）作为显示名。 */
    QFuture<ConfigOperationResult> importFromFile(const QUrl &fileUrl);

    /** @brief 从 `bin://` 链接导入。 */
    QFuture<ConfigOperationResult> importFromUrl(const QString &url);

    /** @brief 导出为 TOML 文件（不含 instance_name）。 */
    ConfigOperationResult exportToFile(const QString &instanceName, const QUrl &fileUrl);

    /** @brief 导出为 `bin://` 链接。 */
    ConfigTextResult exportToUrl(const QString &instanceName);

private:
    QFuture<ConfigOperationResult> importFromToml(const QString &content, const QString &displayName);
    ConfigTextResult tomlForExport(const QString &instanceName) const;

    /** @brief 把同步结果包成已完成的 future，统一两条路径的返回类型。 */
    QFuture<ConfigOperationResult> finishedResult(const ConfigOperationResult &result) const;

    NetworkConfigRepository *m_repository = nullptr;
    DaemonApi *m_daemonApi = nullptr;
};
