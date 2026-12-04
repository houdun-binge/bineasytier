/**
 * @file CredentialListModel.cpp
 *
 * protobuf 的 uint64 在 JSON 里可能是数字也可能是字符串，两种都要认；
 * 其余字段都是可选，缺失时用默认值而不是空指针语义。
 */
#include "CredentialListModel.h"

#include <QVariantMap>

namespace {

qint64 expiryFromVariant(const QVariant &value)
{
    switch (value.metaType().id()) {
    case QMetaType::Int:
    case QMetaType::LongLong:
    case QMetaType::Double:
        return value.toLongLong();
    case QMetaType::QString: {
        bool ok = false;
        const qint64 parsed = value.toString().toLongLong(&ok);
        return ok ? parsed : 0;
    }
    default:
        return 0;
    }
}

QStringList stringListFrom(const QVariantMap &map, const QString &key)
{
    QStringList out;
    const QVariantList values = map.value(key).toList();
    out.reserve(values.size());
    for (const QVariant &value : values) {
        out.append(value.toString());
    }
    return out;
}

} // namespace

CredentialListModel::CredentialListModel(QObject *parent)
    : QAbstractListModel(parent)
{
}

int CredentialListModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : static_cast<int>(m_items.size());
}

QVariant CredentialListModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_items.size()) {
        return {};
    }

    const CredentialItem &item = m_items.at(index.row());
    switch (role) {
    case CredentialIdRole:
        return item.credentialId;
    case GroupsRole:
        return item.groups;
    case AllowRelayRole:
        return item.allowRelay;
    case ExpiryUnixRole:
        return item.expiryUnix;
    case AllowedProxyCidrsRole:
        return item.allowedProxyCidrs;
    case ReusableRole:
        return item.reusable;
    case PublicKeyFingerprintRole:
        return item.publicKeyFingerprint;
    default:
        return {};
    }
}

QHash<int, QByteArray> CredentialListModel::roleNames() const
{
    return {
        {CredentialIdRole, "credentialId"},
        {GroupsRole, "groups"},
        {AllowRelayRole, "allowRelay"},
        {ExpiryUnixRole, "expiryUnix"},
        {AllowedProxyCidrsRole, "allowedProxyCidrs"},
        {ReusableRole, "reusable"},
        {PublicKeyFingerprintRole, "publicKeyFingerprint"},
    };
}

int CredentialListModel::count() const
{
    return static_cast<int>(m_items.size());
}

void CredentialListModel::setItems(const QList<CredentialItem> &items)
{
    const int previous = static_cast<int>(m_items.size());
    beginResetModel();
    m_items = items;
    endResetModel();
    if (previous != m_items.size()) {
        emit countChanged();
    }
}

void CredentialListModel::setFromVariantList(const QVariantList &items)
{
    QList<CredentialItem> converted;
    converted.reserve(items.size());

    for (const QVariant &value : items) {
        const QVariantMap map = value.toMap();

        CredentialItem item;
        item.credentialId = map.value(QStringLiteral("credential_id")).toString();
        item.groups = stringListFrom(map, QStringLiteral("groups"));
        item.allowRelay = map.value(QStringLiteral("allow_relay")).toBool();
        item.expiryUnix = expiryFromVariant(map.value(QStringLiteral("expiry_unix")));
        item.allowedProxyCidrs = stringListFrom(map, QStringLiteral("allowed_proxy_cidrs"));
        // reusable 缺省为 true：daemon 未回该字段时按协议默认值处理
        item.reusable = map.value(QStringLiteral("reusable"), true).toBool();
        item.publicKeyFingerprint = map.value(QStringLiteral("public_key_fingerprint")).toString();
        converted.append(item);
    }

    setItems(converted);
}
