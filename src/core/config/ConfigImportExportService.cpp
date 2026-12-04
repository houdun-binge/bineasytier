/**
 * @file ConfigImportExportService.cpp
 *
 * 异步结果用 QPromise 而不是手工 new QFutureInterface：
 * 原实现把 QFutureInterface 指针捕获进 lambda，若窗口在此期间关闭、
 * watcher 被销毁，lambda 永远不执行，那块内存就泄漏了。QPromise 是值语义，
 * 随 lambda 一起析构，未 finish 时会自动收尾。
 */
#include "ConfigImportExportService.h"

#include "config/ConfigPayloadBuilder.h"
#include "config/ConfigValidator.h"
#include "config/NetworkConfToml.h"
#include "daemon_service/DaemonApi.h"
#include "sqlite_repository/NetworkConfigRepository.h"

#include <QFile>
#include <QFileInfo>
#include <QFutureWatcher>
#include <QJsonObject>
#include <QPromise>

ConfigImportExportService::ConfigImportExportService(NetworkConfigRepository *repository,
                                                     DaemonApi *daemonApi,
                                                     QObject *parent)
    : QObject(parent)
    , m_repository(repository)
    , m_daemonApi(daemonApi)
{
}

QFuture<ConfigOperationResult> ConfigImportExportService::importFromFile(const QUrl &fileUrl)
{
    const QString path = fileUrl.toLocalFile();

    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return finishedResult(ConfigOperationResult::fail(QStringLiteral("无法打开文件: %1").arg(path)));
    }
    const QString content = QString::fromUtf8(file.readAll());
    file.close();

    // 用文件名做默认显示名，比统一叫"导入的配置"更好辨认
    return importFromToml(content, QFileInfo(path).baseName());
}

QFuture<ConfigOperationResult> ConfigImportExportService::importFromUrl(const QString &url)
{
    const ConfigTextResult decoded = ConfigUrlCodec::decodeUrl(url);
    if (!decoded.success) {
        return finishedResult(ConfigOperationResult::fail(decoded.error));
    }
    return importFromToml(decoded.value, QStringLiteral("URL 导入配置"));
}

ConfigOperationResult ConfigImportExportService::exportToFile(const QString &instanceName,
                                                              const QUrl &fileUrl)
{
    const ConfigTextResult toml = tomlForExport(instanceName);
    if (!toml.success) {
        return ConfigOperationResult::fail(toml.error);
    }

    const QString path = fileUrl.toLocalFile();
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        return ConfigOperationResult::fail(QStringLiteral("无法写入文件: %1").arg(path));
    }
    file.write(toml.value.toUtf8());
    file.close();
    return ConfigOperationResult::ok(instanceName);
}

ConfigTextResult ConfigImportExportService::exportToUrl(const QString &instanceName)
{
    const ConfigTextResult toml = tomlForExport(instanceName);
    if (!toml.success) {
        return toml;
    }
    return ConfigUrlCodec::encodeToml(toml.value);
}

QFuture<ConfigOperationResult> ConfigImportExportService::importFromToml(const QString &content,
                                                                         const QString &displayName)
{
    if (!m_repository) {
        return finishedResult(ConfigOperationResult::fail(QStringLiteral("配置仓库不可用")));
    }

    // 先单独做语法检查：解析失败与字段不合法要给用户不同的提示
    QString syntaxError;
    if (!NetworkConfToml::checkSyntax(content, &syntaxError)) {
        return finishedResult(
            ConfigOperationResult::fail(QStringLiteral("TOML 格式错误: %1").arg(syntaxError)));
    }

    if (!m_daemonApi) {
        return finishedResult(ConfigOperationResult::fail(QStringLiteral("daemon 配置校验不可用")));
    }

    // instance_name 由仓库分配，避免与现有配置重名
    const QString instanceName = m_repository->generateUniqueInstanceName();
    NetworkConf conf = NetworkConfToml::fromToml(content, instanceName);
    conf.displayName = displayName;

    const QStringList errors = ConfigValidator::validate(conf);
    if (!errors.isEmpty()) {
        return finishedResult(ConfigOperationResult::fail(errors.join(QStringLiteral("\n"))));
    }

    QPromise<ConfigOperationResult> promise;
    promise.start();
    const QFuture<ConfigOperationResult> future = promise.future();

    auto *watcher = new QFutureWatcher<QJsonObject>(this);
    connect(watcher, &QFutureWatcher<QJsonObject>::finished, this,
            [this, conf, watcher, promise = std::move(promise)]() mutable {
                watcher->deleteLater();

                // daemon 拒绝时 future 里存的是异常，取结果时才会抛出
                bool accepted = true;
                try {
                    watcher->result();
                } catch (...) {
                    accepted = false;
                }

                if (!accepted) {
                    promise.addResult(ConfigOperationResult::fail(
                        QStringLiteral("daemon 拒绝了该配置，请检查地址、协议与网段设置")));
                } else if (!m_repository || !m_repository->save(conf)) {
                    promise.addResult(ConfigOperationResult::fail(QStringLiteral("导入配置保存失败")));
                } else {
                    promise.addResult(ConfigOperationResult::ok(conf.instanceName()));
                }
                promise.finish();
            });

    watcher->setFuture(m_daemonApi->parseConfig(ConfigPayloadBuilder::daemonConfigPayload(conf)));
    return future;
}

ConfigTextResult ConfigImportExportService::tomlForExport(const QString &instanceName) const
{
    if (!m_repository) {
        return ConfigTextResult::fail(QStringLiteral("配置仓库不可用"));
    }

    const auto loaded = m_repository->load(instanceName);
    if (!loaded.has_value()) {
        return ConfigTextResult::fail(QStringLiteral("配置不存在: %1").arg(instanceName));
    }

    // 导出不带 instance_name：导入方一定会分配新名字，带上只会误导使用者。
    // 运行时载荷（ConfigPayloadBuilder）则相反，daemon 要靠它区分实例。
    return ConfigTextResult::ok(NetworkConfToml::toToml(loaded.value()));
}

QFuture<ConfigOperationResult> ConfigImportExportService::finishedResult(
    const ConfigOperationResult &result) const
{
    QPromise<ConfigOperationResult> promise;
    promise.start();
    promise.addResult(result);
    promise.finish();
    return promise.future();
}
