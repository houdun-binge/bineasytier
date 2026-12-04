/**
 * @file CredentialViewModel.cpp
 * @brief CredentialViewModel 实现（薄壳）
 *
 * 所有属性和操作全部委托 CredentialService；busy/generating/listing/mutating
 * 等派生属性由服务统一状态机（CredentialOperation）推导，本类不重复维护状态。
 * 编辑取钥会话（prepareEdit）在此层编排：复用 generate_credential 取回原密钥
 * 并暂存，提交时留空自动回填，密钥不对外暴露。
 */
#include "CredentialViewModel.h"

#include "core/credential/CredentialService.h"

#include <QLatin1Char>

namespace {

/// 服务当前是否处在某个操作阶段（服务未装配时一律按空闲处理）
bool operationIs(const CredentialService *service, CredentialOperation operation)
{
    return service && service->operation() == operation;
}

}  // namespace

// ==================== 编辑取钥会话 ====================

void CredentialViewModel::EditSecretSession::begin(const QString &credentialId)
{
    *this = EditSecretSession{};
    pendingId = credentialId.trimmed();
}

void CredentialViewModel::EditSecretSession::complete(const QString &credentialId, const QString &value)
{
    secret = value;
    secretForId = credentialId;
    ready = true;
    pendingId.clear();
}

void CredentialViewModel::EditSecretSession::abandon()
{
    pendingId.clear();
    ready = false;
}

QString CredentialViewModel::EditSecretSession::resolve(const QString &credentialId,
                                                        const QString &typed) const
{
    const QString trimmed = typed.trimmed();
    if (!trimmed.isEmpty())
        return trimmed;
    // 留空且已取回同一凭证的原密钥 → 自动回填，用户不必重新粘贴
    return credentialId == secretForId ? secret : QString();
}

// ==================== 构造与转发 ====================

CredentialViewModel::CredentialViewModel(CredentialService *service, QObject *parent)
    : QObject(parent)
    , m_service(service)
{
    if (!m_service)
        return;

    // 服务状态机变化 → 刷新派生属性（fetchingSecret 也依赖 operation）
    connect(m_service, &CredentialService::operationChanged, this, [this]() {
        emit operationChanged();
        emit fetchingSecretChanged();
    });

    connect(m_service, &CredentialService::generateSucceeded,
            this, [this](const QString &id, const QString &secret, qint64 expiry) {
                // 编辑取钥会话命中：暂存原密钥（不对外暴露），再照常把信号转给 QML
                if (m_editSession.pending() && m_editSession.pendingId == id) {
                    m_editSession.complete(id, secret);
                    setEditSecretReady(true);
                    emit fetchingSecretChanged();
                }
                emit generateSucceeded(id, secret, expiry);
            });
    connect(m_service, &CredentialService::generateFailed,
            this, [this](const QString &message) {
                // 编辑取钥失败：复位会话，界面退回手动粘贴密钥
                if (m_editSession.pending()) {
                    m_editSession.abandon();
                    setEditSecretReady(false);
                    emit fetchingSecretChanged();
                }
                emit generateFailed(message);
            });

    // 形状一致的同名信号：一次模板展开替掉六段 connect
    const auto forward = [this](auto from, auto to) { connect(m_service, from, this, to); };
    forward(&CredentialService::listSucceeded, &CredentialViewModel::listSucceeded);
    forward(&CredentialService::listFailed, &CredentialViewModel::listFailed);
    forward(&CredentialService::upsertSucceeded, &CredentialViewModel::upsertSucceeded);
    forward(&CredentialService::upsertFailed, &CredentialViewModel::upsertFailed);
    forward(&CredentialService::revokedSucceeded, &CredentialViewModel::revokedSucceeded);
    forward(&CredentialService::revokedFailed, &CredentialViewModel::revokedFailed);
}

// ==================== 派生属性 ====================

bool CredentialViewModel::busy() const
{
    return m_service && m_service->busy();
}

bool CredentialViewModel::generating() const
{
    return operationIs(m_service, CredentialOperation::Generate);
}

bool CredentialViewModel::listing() const
{
    return operationIs(m_service, CredentialOperation::List);
}

bool CredentialViewModel::mutating() const
{
    return operationIs(m_service, CredentialOperation::Upsert)
           || operationIs(m_service, CredentialOperation::Revoke);
}

bool CredentialViewModel::fetchingSecret() const
{
    return generating() && m_editSession.pending();
}

bool CredentialViewModel::editSecretReady() const
{
    return m_editSession.ready;
}

CredentialListModel *CredentialViewModel::credentialListModel() const
{
    return m_service ? m_service->credentialListModel() : nullptr;
}

// ==================== 操作入口 ====================

void CredentialViewModel::generateCredential(const QString &instanceName,
                                             int ttlSeconds,
                                             const QString &groupsCsv,
                                             bool allowRelay,
                                             const QString &allowedProxyCidrsCsv,
                                             const QString &credentialId,
                                             bool reusable)
{
    if (!m_service)
        return;

    CredentialService::GenerateRequest request;
    request.instanceName = instanceName;
    request.ttlSeconds = ttlSeconds;
    request.groups = splitCsv(groupsCsv);
    request.allowRelay = allowRelay;
    request.allowedProxyCidrs = splitCsv(allowedProxyCidrsCsv);
    request.credentialId = credentialId.trimmed();
    request.reusable = reusable;
    m_service->generateCredential(request);
}

void CredentialViewModel::prepareEdit(const QString &instanceName, const QString &credentialId)
{
    if (!m_service)
        return;

    // 新会话：上一轮的暂存密钥立即作废
    m_editSession.begin(credentialId);
    setEditSecretReady(false);

    if (!m_editSession.pending()) {
        emit fetchingSecretChanged();
        return;
    }
    if (m_service->busy()) {
        m_editSession.abandon();
        emit fetchingSecretChanged();
        emit generateFailed(QStringLiteral("服务忙，请稍后重试"));
        return;
    }

    emit fetchingSecretChanged();

    // 复用 generate_credential：凭证已存在且未过期时，服务端返回原密钥且不改动凭证
    CredentialService::GenerateRequest request;
    request.instanceName = instanceName;
    request.ttlSeconds = 1;
    request.credentialId = m_editSession.pendingId;
    request.reusable = true;
    m_service->generateCredential(request);
}

void CredentialViewModel::listCredentials(const QString &instanceName)
{
    if (m_service)
        m_service->listCredentials(instanceName);
}

void CredentialViewModel::upsertCredential(const QString &instanceName,
                                           const QString &credentialId,
                                           const QString &credentialSecret,
                                           const QString &groupsCsv,
                                           bool allowRelay,
                                           const QString &allowedProxyCidrsCsv,
                                           qint64 expiryUnix,
                                           bool reusable)
{
    if (!m_service)
        return;

    CredentialService::UpsertRequest request;
    request.instanceName = instanceName;
    request.credentialId = credentialId.trimmed();
    // 留空则回填 prepareEdit 取到的原密钥
    request.credentialSecret = m_editSession.resolve(request.credentialId, credentialSecret);
    request.groups = splitCsv(groupsCsv);
    request.allowRelay = allowRelay;
    request.allowedProxyCidrs = splitCsv(allowedProxyCidrsCsv);
    request.expiryUnix = expiryUnix;
    request.reusable = reusable;
    m_service->upsertCredential(request);
}

void CredentialViewModel::revokeCredential(const QString &instanceName,
                                           const QString &credentialId)
{
    if (m_service)
        m_service->revokeCredential(instanceName, credentialId);
}

// ==================== 内部辅助 ====================

void CredentialViewModel::setEditSecretReady(bool v)
{
    if (m_editSession.ready == v)
        return;
    m_editSession.ready = v;
    emit editSecretReadyChanged();
}

QStringList CredentialViewModel::splitCsv(const QString &csv)
{
    QStringList out;
    const QStringList parts = csv.split(QLatin1Char(','), Qt::SkipEmptyParts);
    for (const QString &part : parts) {
        const QString trimmed = part.trimmed();
        if (!trimmed.isEmpty())
            out.append(trimmed);
    }
    return out;
}
