/**
 * @file NetworkConfigRepository.cpp
 *
 * 三个关键改动（相对原实现）：
 * 1. save() 用 `INSERT ... ON CONFLICT DO UPDATE` 一次写完元数据，
 *    不再先 SELECT 1 再决定 INSERT/UPDATE —— 三条语句变一条，且天然原子。
 * 2. 字段写入复用一条预编译语句。一个配置有六十余个字段，原来每条都
 *    prepare 一次，等于每次保存都重新编译六十条 SQL。
 * 3. loadAll() 由 N+1 查询改为两次批量查询后在内存里归组。配置一多，
 *    原实现在启动时会串行打出上百条 SQL。
 */
#include "NetworkConfigRepository.h"

#include "SqlSupport.h"
#include "log/LogBus.h"

#include <QDateTime>
#include <QHash>
#include <QJsonDocument>
#include <QJsonObject>
#include <QUuid>

namespace {

qint64 nowSeconds()
{
    return QDateTime::currentDateTimeUtc().toSecsSinceEpoch();
}

/**
 * @brief 字段值的落库编码。
 *
 * 对象直接作为 JSON 存；标量包一层 `{"v": ...}`。这样读回时能区分
 * "字段本身就是个对象"和"字段值恰好长得像对象"，不必靠猜。
 */
QString encodeFieldValue(const QVariant &value)
{
    const QJsonValue json = QJsonValue::fromVariant(value);
    QJsonObject wrapper;
    if (json.isObject()) {
        wrapper = json.toObject();
    } else {
        wrapper.insert(QStringLiteral("v"), json);
    }
    return QString::fromUtf8(QJsonDocument(wrapper).toJson(QJsonDocument::Compact));
}

/** @brief encodeFieldValue 的逆操作。 */
QVariant decodeFieldValue(const QByteArray &raw)
{
    const QJsonDocument doc = QJsonDocument::fromJson(raw);
    if (doc.isNull()) {
        return {};
    }
    const QJsonObject object = doc.object();
    if (object.size() == 1 && object.contains(QStringLiteral("v"))) {
        return object.value(QStringLiteral("v")).toVariant();
    }
    return object.toVariantMap();
}

} // namespace

NetworkConfigRepository::NetworkConfigRepository(QSqlDatabase db, QObject *parent)
    : QObject(parent)
    , m_db(std::move(db))
{
}

bool NetworkConfigRepository::save(const NetworkConf &config)
{
    if (config.instanceName().isEmpty()) {
        bineasytier::log::warning(bineasytier::log::Channel::Storage,
                            QStringLiteral("save 被调用但 instanceName 为空"),
                            QStringLiteral("NetworkConfig"));
        return false;
    }

    bineasytier::sql::Transaction transaction(m_db, "NetworkConfigRepository::save");
    if (!transaction.isActive()) {
        return false;
    }

    const qint64 now = nowSeconds();
    const QString displayName =
        config.displayName.isEmpty() ? config.instanceName() : config.displayName;

    // 元数据：存在则更新显示名与时间，不存在则插入完整行。
    // created_at 在冲突分支里刻意不覆盖，保留首次创建时间。
    bineasytier::sql::Statement meta(
        m_db,
        QStringLiteral(
            "INSERT INTO network_configs (instance_name, display_name, created_at, updated_at) "
            "VALUES (?, ?, ?, ?) "
            "ON CONFLICT(instance_name) DO UPDATE SET "
            "  display_name = excluded.display_name,"
            "  updated_at   = excluded.updated_at"),
        "NetworkConfigRepository::save/meta");
    meta.bind(config.instanceName()).bind(displayName).bind(now).bind(now);
    if (!meta.exec()) {
        return false;
    }

    // 字段：一条语句循环使用，避免重复编译
    bineasytier::sql::Statement field(
        m_db,
        QStringLiteral(
            "INSERT INTO network_config_fields "
            "(instance_name, field_name, field_json, updated_at) VALUES (?, ?, ?, ?) "
            "ON CONFLICT(instance_name, field_name) DO UPDATE SET "
            "  field_json = excluded.field_json,"
            "  updated_at = excluded.updated_at"),
        "NetworkConfigRepository::save/field");

    const QVariantMap fields = config.toFieldMap();
    for (auto it = fields.constBegin(); it != fields.constEnd(); ++it) {
        field.bind(config.instanceName())
            .bind(it.key())
            .bind(encodeFieldValue(it.value()))
            .bind(now);
        if (!field.exec()) {
            return false;
        }
    }

    return transaction.commit();
}

bool NetworkConfigRepository::saveField(const QString &instanceName, const QString &fieldName,
                                        const QVariant &value)
{
    bineasytier::sql::Statement statement(
        m_db,
        QStringLiteral(
            "INSERT INTO network_config_fields "
            "(instance_name, field_name, field_json, updated_at) VALUES (?, ?, ?, ?) "
            "ON CONFLICT(instance_name, field_name) DO UPDATE SET "
            "  field_json = excluded.field_json,"
            "  updated_at = excluded.updated_at"),
        "NetworkConfigRepository::saveField");
    statement.bind(instanceName)
        .bind(fieldName)
        .bind(encodeFieldValue(value))
        .bind(nowSeconds());
    return statement.exec();
}

std::optional<NetworkConf> NetworkConfigRepository::load(const QString &instanceName) const
{
    // 先读元数据：它的存在与否就是"配置是否存在"的判定，省掉一次 SELECT 1
    QString displayName;
    {
        bineasytier::sql::Statement meta(
            m_db,
            QStringLiteral("SELECT display_name FROM network_configs WHERE instance_name = ?"),
            "NetworkConfigRepository::load/meta");
        meta.bind(instanceName);
        if (!meta.exec() || !meta.query().next()) {
            return std::nullopt;
        }
        displayName = meta.query().value(0).toString();
    }

    QVariantMap fields;
    {
        bineasytier::sql::Statement statement(
            m_db,
            QStringLiteral(
                "SELECT field_name, field_json FROM network_config_fields WHERE instance_name = ?"),
            "NetworkConfigRepository::load/fields");
        statement.bind(instanceName);
        if (!statement.exec()) {
            return std::nullopt;
        }
        while (statement.query().next()) {
            fields.insert(statement.query().value(0).toString(),
                          decodeFieldValue(statement.query().value(1).toByteArray()));
        }
    }

    NetworkConf conf = NetworkConf::fromFieldMap(fields, instanceName);
    conf.displayName = displayName;
    conf.markClean();
    return conf;
}

QList<NetworkConf> NetworkConfigRepository::loadAll() const
{
    QList<NetworkConf> result;

    // 第一遍：拿到顺序与显示名（顺序以 updated_at 为准，界面按它排列）
    QList<QPair<QString, QString>> order;
    {
        bineasytier::sql::Statement meta(
            m_db,
            QStringLiteral(
                "SELECT instance_name, display_name FROM network_configs "
                "ORDER BY updated_at DESC"),
            "NetworkConfigRepository::loadAll/meta");
        if (!meta.exec()) {
            return result;
        }
        while (meta.query().next()) {
            order.append({meta.query().value(0).toString(), meta.query().value(1).toString()});
        }
    }
    if (order.isEmpty()) {
        return result;
    }

    // 第二遍：一次取回所有字段，在内存里按实例归组，避免 N+1
    QHash<QString, QVariantMap> fieldsByInstance;
    {
        bineasytier::sql::Statement statement(
            m_db,
            QStringLiteral("SELECT instance_name, field_name, field_json FROM network_config_fields"),
            "NetworkConfigRepository::loadAll/fields");
        if (!statement.exec()) {
            return result;
        }
        while (statement.query().next()) {
            const QString name = statement.query().value(0).toString();
            fieldsByInstance[name].insert(statement.query().value(1).toString(),
                                          decodeFieldValue(statement.query().value(2).toByteArray()));
        }
    }

    result.reserve(order.size());
    for (const auto &[instanceName, displayName] : order) {
        NetworkConf conf = NetworkConf::fromFieldMap(fieldsByInstance.value(instanceName), instanceName);
        conf.displayName = displayName;
        conf.markClean();
        result.append(conf);
    }
    return result;
}

bool NetworkConfigRepository::remove(const QString &instanceName)
{
    bineasytier::sql::Statement statement(
        m_db,
        QStringLiteral("DELETE FROM network_configs WHERE instance_name = ?"),
        "NetworkConfigRepository::remove");
    statement.bind(instanceName);
    return statement.exec();
}

bool NetworkConfigRepository::exists(const QString &instanceName) const
{
    bineasytier::sql::Statement statement(
        m_db,
        QStringLiteral("SELECT 1 FROM network_configs WHERE instance_name = ?"),
        "NetworkConfigRepository::exists");
    statement.bind(instanceName);
    return statement.exec() && statement.query().next();
}

QString NetworkConfigRepository::generateUniqueInstanceName() const
{
    // UUID 撞名的概率可以忽略，但 exists 检查很便宜，留着更稳
    for (int attempt = 0; attempt < 8; ++attempt) {
        const QString candidate =
            QStringLiteral("BinEasytier-") + QUuid::createUuid().toString(QUuid::WithoutBraces);
        if (!exists(candidate)) {
            return candidate;
        }
    }
    // 极端情况下退化为带时间戳的名字，保证一定能返回
    return QStringLiteral("BinEasytier-%1").arg(QDateTime::currentMSecsSinceEpoch());
}

bool NetworkConfigRepository::clearAll()
{
    bineasytier::sql::Transaction transaction(m_db, "NetworkConfigRepository::clearAll");
    if (!transaction.isActive()) {
        return false;
    }

    // 有外键级联，删主表即可；字段表再显式清一次，防止旧库没开外键时留下孤儿行
    if (!bineasytier::sql::exec(m_db, QStringLiteral("DELETE FROM network_configs"),
                          "NetworkConfigRepository::clearAll/configs")) {
        return false;
    }
    if (!bineasytier::sql::exec(m_db, QStringLiteral("DELETE FROM network_config_fields"),
                          "NetworkConfigRepository::clearAll/fields")) {
        return false;
    }
    if (!bineasytier::sql::exec(m_db, QStringLiteral("DELETE FROM runtime_instances"),
                          "NetworkConfigRepository::clearAll/runtime")) {
        return false;
    }

    return transaction.commit();
}
