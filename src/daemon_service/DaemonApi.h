/**
 * @file DaemonApi.h
 * @brief daemon JSON-RPC 接口的语义化封装
 *
 * 调用方只说「做什么」，不再拼方法名与参数结构。需要经 daemon 内嵌 RPC 桥
 * （call_json_rpc）转发的调用（当前为安全模式临时凭证），其服务名、方法名与
 * Base64 信封编解码全部限制在本类实现内，不对外暴露通用 JSON-RPC 入口。
 */
#pragma once

#include <QFuture>
#include <QJsonObject>
#include <QObject>
#include <QString>

class DaemonClient;

/** @brief daemon 接口封装；不持有 DaemonClient 所有权 */
class DaemonApi : public QObject {
    Q_OBJECT

public:
    /**
     * @param client 已初始化的客户端，生命周期由外部管理
     */
    explicit DaemonApi(DaemonClient *client, QObject *parent = nullptr);

    QFuture<QJsonObject> parseConfig(const QJsonObject &payload);
    QFuture<QJsonObject> runNetworkInstance(const QJsonObject &payload);
    QFuture<QJsonObject> deleteNetworkInstance(const QString &instanceName);
    QFuture<QJsonObject> listInstances();
    QFuture<QJsonObject> collectNetworkInfos(int maxLength);

    QFuture<QJsonObject> setAutoReconnect(bool enabled);
    QFuture<QJsonObject> getAutoReconnect();

    /// 签发安全模式临时凭证（protobuf JSON 请求体）
    QFuture<QJsonObject> generateCredential(const QJsonObject &payload);
    /// 查询实例已签发的临时凭证
    QFuture<QJsonObject> listCredentials(const QJsonObject &payload);
    /// 新增或更新临时凭证
    QFuture<QJsonObject> upsertCredential(const QJsonObject &payload);
    /// 撤销临时凭证
    QFuture<QJsonObject> revokeCredential(const QJsonObject &payload);

private:
    /// 凭证管理服务的 RPC 服务名，四个方法共用
    static const QString &credentialServiceName();

    /// 凭证系方法的唯一实现：拼服务名 + 方法名后交给 callBridge
    QFuture<QJsonObject> callCredential(const QString &method, const QJsonObject &payload);

    /**
     * @brief 经 call_json_rpc 桥接调用内嵌 RPC 服务
     * @param serviceName RPC 服务名
     * @param methodName RPC 方法名（snake_case）
     * @param payloadJson protobuf JSON 请求体
     * @return 异步结果；请求与响应载荷均按 Base64 信封传输
     */
    QFuture<QJsonObject> callBridge(const QString &serviceName,
                                    const QString &methodName,
                                    const QJsonObject &payloadJson);

    DaemonClient *m_client = nullptr;
};
