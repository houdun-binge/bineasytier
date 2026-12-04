/**
 * @file CredentialService.cpp
 *
 * 四个对外操作都收敛到 dispatch()：只有请求构造与响应解释不同。
 * 另外把异常捕获从 QException 放宽到 std::exception —— daemon 通信层
 * 抛出的多半是 std::runtime_error 及其派生，只接 QException 会让失败
 * 悄悄变成"没有信号"，界面永远停在"正在签发"。
 */
#include "CredentialService.h"

#include "core/credential/CredentialListModel.h"
#include "daemon_service/DaemonApi.h"

#include <QDateTime>
#include <QFutureWatcher>
#include <QJsonArray>

#include <exception>

namespace {

/** @brief protobuf 的 uint64 在 JSON 里可能是数字，也可能是字符串。 */
qint64 parseExpiryUnix(const QJsonObject &object)
{
    const QJsonValue value = object.value(QStringLiteral("expiry_unix"));
    if (value.isDouble()) {
        return static_cast<qint64>(value.toDouble());
    }
    if (value.isString()) {
        bool ok = false;
        const qint64 parsed = value.toString().toLongLong(&ok);
        return ok ? parsed : 0;
    }
    return 0;
}

/** @brief 所有凭证请求都要带的实例选择器。 */
QJsonObject instancePayload(const QString &instanceName)
{
    return QJsonObject{
        {QStringLiteral("instance"),
         QJsonObject{{QStringLiteral("instance_selector"),
                      QJsonObject{{QStringLiteral("name"), instanceName}}}}}};
}

QJsonArray toJsonArray(const QStringList &values)
{
    QJsonArray array;
    for (const QString &value : values) {
        array.append(value);
    }
    return array;
}

} // namespace

CredentialService::CredentialService(DaemonApi *daemonApi, QObject *parent)
    : QObject(parent)
    , m_daemonApi(daemonApi)
    , m_credentialListModel(new CredentialListModel(this))
{
}

CredentialOperation CredentialService::operation() const
{
    return m_operation;
}

bool CredentialService::busy() const
{
    return credentialOperationIsBusy(m_operation);
}

CredentialListModel *CredentialService::credentialListModel() const
{
    return m_credentialListModel;
}

void CredentialService::setOperation(CredentialOperation op)
{
    if (m_operation == op) {
        return;
    }
    m_operation = op;
    emit operationChanged();
}

void CredentialService::dispatch(CredentialOperation op,
                                 const QString &unavailableMessage,
                                 const Caller &call,
                                 const ResponseHandler &onResponse,
                                 const FailureHandler &onFailure)
{
    // 有操作在跑时静默忽略：UI 已按 busy 禁用入口，这里只作最后一道防线
    if (m_operation != CredentialOperation::Idle) {
        return;
    }
    if (!m_daemonApi) {
        onFailure(unavailableMessage);
        return;
    }

    setOperation(op);

    auto *watcher = new QFutureWatcher<QJsonObject>(this);
    connect(watcher, &QFutureWatcher<QJsonObject>::finished, this,
            [this, watcher, onResponse, onFailure]() {
                watcher->deleteLater();
                // 先复位状态再分发结果：回调里可能立刻发起下一个操作
                setOperation(CredentialOperation::Idle);
                try {
                    onResponse(watcher->result());
                } catch (const std::exception &error) {
                    onFailure(QString::fromUtf8(error.what()));
                } catch (...) {
                    onFailure(QStringLiteral("daemon 返回了无法识别的响应"));
                }
            });
    watcher->setFuture(call(m_daemonApi));
}

void CredentialService::generateCredential(const GenerateRequest &request)
{
    // protobuf JSON 使用 snake_case 字段名，与 daemon 侧保持一致
    QJsonObject payload = instancePayload(request.instanceName);
    payload.insert(QStringLiteral("groups"), toJsonArray(request.groups));
    payload.insert(QStringLiteral("allow_relay"), request.allowRelay);
    payload.insert(QStringLiteral("allowed_proxy_cidrs"), toJsonArray(request.allowedProxyCidrs));
    payload.insert(QStringLiteral("ttl_seconds"), request.ttlSeconds);
    if (!request.credentialId.isEmpty()) {
        payload.insert(QStringLiteral("credential_id"), request.credentialId);
    }
    payload.insert(QStringLiteral("reusable"), request.reusable);

    dispatch(
        CredentialOperation::Generate, QStringLiteral("daemon API 不可用"),
        [payload](DaemonApi *api) { return api->generateCredential(payload); },
        [this, request](const QJsonObject &object) {
            qint64 expiry = parseExpiryUnix(object);
            // 部分 daemon 版本不回 expiry_unix，用签发时刻 + ttl 兜底，
            // 否则界面会把这个凭证显示成"永不过期"
            if (expiry <= 0 && request.ttlSeconds > 0) {
                expiry = QDateTime::currentSecsSinceEpoch() + request.ttlSeconds;
            }
            emit generateSucceeded(object.value(QStringLiteral("credential_id")).toString(),
                                   object.value(QStringLiteral("credential_secret")).toString(),
                                   expiry);
        },
        [this](const QString &message) { emit generateFailed(message); });
}

void CredentialService::listCredentials(const QString &instanceName)
{
    const QJsonObject payload = instancePayload(instanceName);

    dispatch(
        CredentialOperation::List, QStringLiteral("daemon API 不可用"),
        [payload](DaemonApi *api) { return api->listCredentials(payload); },
        [this](const QJsonObject &object) {
            QVariantList items;
            const QJsonArray credentials = object.value(QStringLiteral("credentials")).toArray();
            items.reserve(credentials.size());
            for (const QJsonValue &value : credentials) {
                items.append(value.toObject().toVariantMap());
            }
            m_credentialListModel->setFromVariantList(items);
            emit listSucceeded();
        },
        [this](const QString &message) { emit listFailed(message); });
}

void CredentialService::upsertCredential(const UpsertRequest &request)
{
    QJsonObject payload = instancePayload(request.instanceName);
    payload.insert(QStringLiteral("credential_id"), request.credentialId);
    payload.insert(QStringLiteral("credential_secret"), request.credentialSecret);
    payload.insert(QStringLiteral("groups"), toJsonArray(request.groups));
    payload.insert(QStringLiteral("allow_relay"), request.allowRelay);
    payload.insert(QStringLiteral("allowed_proxy_cidrs"), toJsonArray(request.allowedProxyCidrs));
    payload.insert(QStringLiteral("expiry_unix"), request.expiryUnix);
    payload.insert(QStringLiteral("reusable"), request.reusable);

    dispatch(
        CredentialOperation::Upsert, QStringLiteral("daemon API 不可用"),
        [payload](DaemonApi *api) { return api->upsertCredential(payload); },
        [this](const QJsonObject &object) {
            emit upsertSucceeded(object.value(QStringLiteral("changed")).toBool());
        },
        [this](const QString &message) { emit upsertFailed(message); });
}

void CredentialService::revokeCredential(const QString &instanceName, const QString &credentialId)
{
    QJsonObject payload = instancePayload(instanceName);
    payload.insert(QStringLiteral("credential_id"), credentialId);

    dispatch(
        CredentialOperation::Revoke, QStringLiteral("daemon API 不可用"),
        [payload](DaemonApi *api) { return api->revokeCredential(payload); },
        [this](const QJsonObject &object) {
            emit revokedSucceeded(object.value(QStringLiteral("success")).toBool());
        },
        [this](const QString &message) { emit revokedFailed(message); });
}
