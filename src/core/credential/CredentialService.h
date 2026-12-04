/**
 * @file CredentialService.h
 * @brief 安全模式临时凭证（credential）的签发与管理。
 *
 * 临时凭证解决的是"给别人一台设备临时入网"的问题：不用把网络密钥交出去，
 * 只需签发一个带有效期与 ACL 约束的凭证，到期或撤销即失效。
 *
 * 所有操作都经 daemon 的 credential RPC 完成，本类只负责：
 * 拼 protobuf JSON 请求体、串行化调用、把响应翻译成 Qt 信号。
 *
 * 串行化策略：同一时刻只允许一个操作在跑。UI 通过 busy 属性统一禁用按钮，
 * 既避免重复点击打出两次 RPC，也避免两个响应交错修改同一个列表模型。
 */
#pragma once

#include <QFuture>
#include <QJsonObject>
#include <QMetaType>
#include <QObject>
#include <QString>
#include <QStringList>

#include <functional>

class DaemonApi;
class CredentialListModel;

/** @brief 当前正在进行的凭证操作。 */
enum class CredentialOperation {
    Idle = 0,
    Generate,
    List,
    Upsert,
    Revoke,
};

constexpr bool credentialOperationIsBusy(CredentialOperation op)
{
    return op != CredentialOperation::Idle;
}

/** @brief 操作的中文名，用于"正在签发…"这类进度提示。 */
inline QString credentialOperationLabel(CredentialOperation op)
{
    switch (op) {
    case CredentialOperation::Generate:
        return QStringLiteral("正在签发凭证");
    case CredentialOperation::List:
        return QStringLiteral("正在读取凭证");
    case CredentialOperation::Upsert:
        return QStringLiteral("正在保存凭证");
    case CredentialOperation::Revoke:
        return QStringLiteral("正在撤销凭证");
    case CredentialOperation::Idle:
        break;
    }
    return QString();
}

Q_DECLARE_METATYPE(CredentialOperation)

class CredentialService : public QObject {
    Q_OBJECT

    Q_PROPERTY(bool busy READ busy NOTIFY operationChanged FINAL)
    Q_PROPERTY(CredentialOperation operation READ operation NOTIFY operationChanged FINAL)

public:
    /** @brief 签发请求。ttlSeconds 必须大于 0，否则 daemon 会拒绝。 */
    struct GenerateRequest {
        QString instanceName;          ///< 在哪个实例上签发
        int ttlSeconds = 0;            ///< 有效期
        QStringList groups;            ///< ACL 组
        bool allowRelay = false;       ///< 是否允许作为中继
        QStringList allowedProxyCidrs; ///< 允许代理的网段
        QString credentialId;          ///< 自定义 ID；留空由 daemon 生成
        bool reusable = true;          ///< 是否允许多节点共用
    };

    /** @brief 新增/更新请求。credentialSecret 必填，列表接口不会返回它。 */
    struct UpsertRequest {
        QString instanceName;
        QString credentialId;
        QString credentialSecret;      ///< 32 字节 X25519 私钥的 Base64
        QStringList groups;
        bool allowRelay = false;
        QStringList allowedProxyCidrs;
        qint64 expiryUnix = 0;         ///< 到期时间（Unix 秒）
        bool reusable = true;
    };

    explicit CredentialService(DaemonApi *daemonApi, QObject *parent = nullptr);

    CredentialOperation operation() const;
    bool busy() const;

    /** @brief 当前实例的凭证列表模型（归本服务所有）。 */
    CredentialListModel *credentialListModel() const;

    void generateCredential(const GenerateRequest &request);
    void listCredentials(const QString &instanceName);
    void upsertCredential(const UpsertRequest &request);
    void revokeCredential(const QString &instanceName, const QString &credentialId);

signals:
    void operationChanged();

    void generateSucceeded(const QString &credentialId,
                           const QString &credentialSecret,
                           qint64 expiryUnix);
    void generateFailed(const QString &message);

    void listSucceeded();
    void listFailed(const QString &message);

    void upsertSucceeded(bool changed);
    void upsertFailed(const QString &message);

    void revokedSucceeded(bool success);
    void revokedFailed(const QString &message);

private:
    using Caller = std::function<QFuture<QJsonObject>(DaemonApi *)>;
    using ResponseHandler = std::function<void(const QJsonObject &)>;
    using FailureHandler = std::function<void(const QString &)>;

    /**
     * @brief 四个操作的公共执行骨架。
     *
     * 抽出来的原因很实际：四个方法的流程一模一样（判忙 → 判 api → 置状态
     * → 发请求 → 收结果 → 复位状态 → 分发信号），任何一处改动都要改四遍。
     * 只有"请求怎么拼"和"响应怎么解释"不同，这两段由调用方以 lambda 传入。
     */
    void dispatch(CredentialOperation op,
                  const QString &unavailableMessage,
                  const Caller &call,
                  const ResponseHandler &onResponse,
                  const FailureHandler &onFailure);

    void setOperation(CredentialOperation op);

    DaemonApi *m_daemonApi = nullptr;
    CredentialOperation m_operation = CredentialOperation::Idle;
    CredentialListModel *m_credentialListModel = nullptr;
};
