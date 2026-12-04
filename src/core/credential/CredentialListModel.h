/**
 * @file CredentialListModel.h
 * @brief 已签发临时凭证的列表模型。
 *
 * 数据来自 CredentialService::listCredentials 的响应，凭证私钥不会出现在
 * 列表里（daemon 的 list 接口只回指纹），因此这个模型可以安全地暴露给 QML。
 */
#pragma once

#include <QAbstractListModel>
#include <QList>
#include <QString>
#include <QStringList>
#include <QVariantList>

/** @brief 列表里的一行凭证。 */
struct CredentialItem {
    QString credentialId;
    QStringList groups;
    bool allowRelay = false;
    qint64 expiryUnix = 0;
    QStringList allowedProxyCidrs;
    bool reusable = true;
    QString publicKeyFingerprint;
};

class CredentialListModel : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY countChanged FINAL)

public:
    enum Roles {
        CredentialIdRole = Qt::UserRole + 1,
        GroupsRole,
        AllowRelayRole,
        ExpiryUnixRole,
        AllowedProxyCidrsRole,
        ReusableRole,
        PublicKeyFingerprintRole,
    };
    Q_ENUM(Roles)

    explicit CredentialListModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    int count() const;

    void setItems(const QList<CredentialItem> &items);

    /** @brief 由服务层直接注入 daemon 响应（每个元素是一个 cred 对象）。 */
    void setFromVariantList(const QVariantList &items);

signals:
    void countChanged();

private:
    QList<CredentialItem> m_items;
};
