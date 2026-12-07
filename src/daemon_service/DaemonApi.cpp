/**
 * @file DaemonApi.cpp
 * @brief daemon JSON-RPC 接口的语义化封装实现
 */
#include "daemon_service/DaemonApi.h"

#include "daemon_service/DaemonClient.h"
#include "daemon_service/DaemonError.h"

#include <QByteArray>
#include <QFutureWatcher>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QPromise>

#include <memory>
#include <utility>

namespace {

// 线上方法名与字段名集中定义，避免多处字面量拼写不一致
constexpr char kMethodParseConfig[] = "parse_config";
constexpr char kMethodRunInstance[] = "run_network_instance";
constexpr char kMethodDeleteInstance[] = "delete_network_instance";
constexpr char kMethodListInstances[] = "list_instances";
constexpr char kMethodCollectInfos[] = "collect_network_infos";
constexpr char kMethodSetAutoReconnect[] = "set_auto_reconnect";
constexpr char kMethodGetAutoReconnect[] = "get_auto_reconnect";
constexpr char kMethodCallJsonRpc[] = "call_json_rpc";

constexpr char kFieldInstNames[] = "inst_names";
constexpr char kFieldMaxLength[] = "max_length";
constexpr char kFieldEnabled[] = "enabled";
constexpr char kFieldServiceName[] = "service_name";
constexpr char kFieldMethodName[] = "method_name";
constexpr char kFieldDomainName[] = "domain_name";
constexpr char kFieldPayload[] = "payload";
constexpr char kFieldResponse[] = "response";

/// 请求体的 Base64 编码（daemon 约定 payload 字段按 Base64 传输）
QString toBase64Payload(const QJsonObject &payload)
{
    return QString::fromLatin1(QJsonDocument(payload).toJson(QJsonDocument::Compact).toBase64());
}

/// 把响应信封里的 Base64 字段还原成 JSON 对象
QJsonObject decodeEnvelope(const QJsonObject &envelope)
{
    const QByteArray raw =
        QByteArray::fromBase64(envelope.value(QLatin1String(kFieldResponse)).toString().toLatin1());

    QJsonParseError parseError{};
    const QJsonDocument document = QJsonDocument::fromJson(raw, &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject())
        throw bineasytier::daemon::Error(QStringLiteral("解析 daemon 响应失败"));

    return document.object();
}

} // namespace

DaemonApi::DaemonApi(DaemonClient *client, QObject *parent)
    : QObject(parent)
    , m_client(client)
{
}

QFuture<QJsonObject> DaemonApi::parseConfig(const QJsonObject &payload)
{
    return m_client->call(QLatin1String(kMethodParseConfig), payload);
}

QFuture<QJsonObject> DaemonApi::runNetworkInstance(const QJsonObject &payload)
{
    return m_client->call(QLatin1String(kMethodRunInstance), payload);
}

QFuture<QJsonObject> DaemonApi::deleteNetworkInstance(const QString &instanceName)
{
    // daemon 侧接受批量名称，这里把单个实例包成单元素数组
    return m_client->call(QLatin1String(kMethodDeleteInstance),
                          QJsonObject{{QLatin1String(kFieldInstNames), QJsonArray{instanceName}}});
}

QFuture<QJsonObject> DaemonApi::listInstances()
{
    return m_client->call(QLatin1String(kMethodListInstances), QJsonObject{});
}

QFuture<QJsonObject> DaemonApi::collectNetworkInfos(int maxLength)
{
    return m_client->call(QLatin1String(kMethodCollectInfos),
                          QJsonObject{{QLatin1String(kFieldMaxLength), maxLength}});
}

QFuture<QJsonObject> DaemonApi::setAutoReconnect(bool enabled)
{
    return m_client->call(QLatin1String(kMethodSetAutoReconnect),
                          QJsonObject{{QLatin1String(kFieldEnabled), enabled}});
}

QFuture<QJsonObject> DaemonApi::getAutoReconnect()
{
    return m_client->call(QLatin1String(kMethodGetAutoReconnect), QJsonObject{});
}

const QString &DaemonApi::credentialServiceName()
{
    static const QString name = QStringLiteral("api.instance.CredentialManageRpcService");
    return name;
}

QFuture<QJsonObject> DaemonApi::generateCredential(const QJsonObject &payload)
{
    return callCredential(QStringLiteral("generate_credential"), payload);
}

QFuture<QJsonObject> DaemonApi::listCredentials(const QJsonObject &payload)
{
    return callCredential(QStringLiteral("list_credentials"), payload);
}

QFuture<QJsonObject> DaemonApi::upsertCredential(const QJsonObject &payload)
{
    return callCredential(QStringLiteral("upsert_credential"), payload);
}

QFuture<QJsonObject> DaemonApi::revokeCredential(const QJsonObject &payload)
{
    return callCredential(QStringLiteral("revoke_credential"), payload);
}

QFuture<QJsonObject> DaemonApi::callCredential(const QString &method, const QJsonObject &payload)
{
    return callBridge(credentialServiceName(), method, payload);
}

QFuture<QJsonObject> DaemonApi::callBridge(const QString &serviceName,
                                           const QString &methodName,
                                           const QJsonObject &payloadJson)
{
    // 凭证管理服务不使用服务注册域，domain_name 固定为空串
    const QJsonObject bridgeParams{
        {QLatin1String(kFieldServiceName), serviceName},
        {QLatin1String(kFieldMethodName), methodName},
        {QLatin1String(kFieldDomainName), QString()},
        {QLatin1String(kFieldPayload), toBase64Payload(payloadJson)},
    };

    auto promise = std::make_shared<QPromise<QJsonObject>>();
    promise->start();
    const QFuture<QJsonObject> future = promise->future();

    auto *watcher = new QFutureWatcher<QJsonObject>(this);
    connect(watcher, &QFutureWatcher<QJsonObject>::finished, this, [watcher, promise]() {
        watcher->deleteLater();

        // daemon 报错、超时、信封解码失败都收敛成同一条异常通道
        try {
            promise->addResult(decodeEnvelope(watcher->result()));
        } catch (const std::exception &e) {
            promise->setException(bineasytier::daemon::Error(QString::fromUtf8(e.what())));
        } catch (...) {
            promise->setException(bineasytier::daemon::Error(QStringLiteral("daemon 调用失败")));
        }
        promise->finish();
    });

    watcher->setFuture(m_client->call(QLatin1String(kMethodCallJsonRpc), bridgeParams));
    return future;
}
