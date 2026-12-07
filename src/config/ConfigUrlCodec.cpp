/**
 * @file ConfigUrlCodec.cpp
 * @brief 分享链接编解码实现。
 *
 * 相比原实现重做的两点：
 * 1. 映射表从"三个裸全局变量 + bool 标志"收进一个带读写锁的对象。
 *    原实现在设置路径后若另一线程正在编码，会看到被清空一半的表。
 * 2. 解码时按**节名**而不是硬编码的数字判断表结构。数字 ID 只对
 *    当前映射表成立，一旦上游追加字段就没人知道 53 还代不代表 secure_mode。
 */
#include "ConfigUrlCodec.h"

#include "log/LogBus.h"

#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMap>
#include <QSet>
#include <toml.hpp>

#include <mutex>
#include <shared_mutex>

namespace {

// ============================================================
//  字段字典
// ============================================================

/**
 * @brief `field_mapping.json` 的内存形式。
 *
 * 四个容器同时维护，看似冗余，但编码只需要 nameToId、解码只需要
 * idToName、判断布尔只需要 booleanIds。合并成一个 map<name, {id,isBool}>
 * 会让解码多一次反向查找，而解码发生在用户粘贴链接的交互路径上。
 */
struct FieldDictionary
{
    QMap<QString, int> nameToId;
    QMap<int, QString> idToName;
    QSet<int> booleanIds;
    QString sourcePath;
    bool loaded = false;
    int version = 0; ///< 每次重置自增，供外部调试时判断缓存是否换代
};

/** @brief 需要按布尔写出的字段名。取值 0/1 的普通整数不在此列。 */
const QSet<QString> &booleanFieldNames()
{
    static const QSet<QString> names = {
        QStringLiteral("dhcp"),
        QStringLiteral("enable_encryption"),
        QStringLiteral("latency_first"),
        QStringLiteral("private_mode"),
        QStringLiteral("no_tun"),
        QStringLiteral("enable_kcp_proxy"),
        QStringLiteral("disable_kcp_input"),
        QStringLiteral("enable_quic_proxy"),
        QStringLiteral("disable_quic_input"),
        QStringLiteral("disable_relay_kcp"),
        QStringLiteral("disable_relay_quic"),
        QStringLiteral("enable_relay_foreign_network_kcp"),
        QStringLiteral("enable_relay_foreign_network_quic"),
        QStringLiteral("disable_udp_hole_punching"),
        QStringLiteral("disable_tcp_hole_punching"),
        QStringLiteral("disable_upnp"),
        QStringLiteral("need_p2p"),
        QStringLiteral("lazy_p2p"),
        QStringLiteral("p2p_only"),
        QStringLiteral("disable_p2p"),
        QStringLiteral("disable_sym_hole_punching"),
        QStringLiteral("relay_all_peer_rpc"),
        QStringLiteral("bind_device"),
        QStringLiteral("multi_thread"),
        QStringLiteral("use_smoltcp"),
        QStringLiteral("enable_ipv6"),
        QStringLiteral("enable_exit_node"),
        QStringLiteral("proxy_forward_by_system"),
        QStringLiteral("accept_dns"),
        QStringLiteral("enable_foreign_network_whitelist"),
        QStringLiteral("secure_mode_enabled"),
        QStringLiteral("enabled"),
    };
    return names;
}

/** @brief 单例字典；首次使用时从资源或指定路径加载。 */
class DictionaryStore
{
public:
    static DictionaryStore &instance()
    {
        static DictionaryStore store;
        return store;
    }

    /** @brief 确保已加载；加载失败返回 false（结果会被缓存，不反复读盘）。 */
    bool ensureLoaded()
    {
        {
            std::shared_lock lock(m_mutex);
            if (m_loaded) {
                return !m_nameToId.isEmpty();
            }
        }
        std::unique_lock lock(m_mutex);
        if (!m_loaded) {
            loadLocked();
            m_loaded = true;
        }
        return !m_nameToId.isEmpty();
    }

    /** @brief 换表并清空缓存，下次使用时重新加载。 */
    void reset(const QString &path)
    {
        std::unique_lock lock(m_mutex);
        m_path = path;
        m_loaded = false;
        m_nameToId.clear();
        m_idToName.clear();
        m_booleanIds.clear();
        ++m_version;
    }

    int idOf(const QString &name) const
    {
        std::shared_lock lock(m_mutex);
        return m_nameToId.value(name, -1);
    }

    QString nameOf(int id) const
    {
        std::shared_lock lock(m_mutex);
        return m_idToName.value(id, QString());
    }

    bool isBoolean(int id) const
    {
        std::shared_lock lock(m_mutex);
        return m_booleanIds.contains(id);
    }

    bool empty() const
    {
        std::shared_lock lock(m_mutex);
        return m_nameToId.isEmpty();
    }

private:
    DictionaryStore() = default;

    void loadLocked()
    {
        const QString path = m_path.isEmpty() ? QStringLiteral(":/field_mapping.json") : m_path;
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly)) {
            bineasytier::log::warning(bineasytier::log::Channel::Config,
                                QStringLiteral("字段映射表无法打开：%1").arg(path),
                                QStringLiteral("ConfigUrlCodec"));
            return;
        }

        QJsonParseError error{};
        const QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &error);
        file.close();
        if (error.error != QJsonParseError::NoError) {
            bineasytier::log::warning(bineasytier::log::Channel::Config,
                                QStringLiteral("字段映射表解析失败：%1").arg(error.errorString()),
                                QStringLiteral("ConfigUrlCodec"));
            return;
        }

        const QJsonObject mapping = doc.object().value(QStringLiteral("mapping")).toObject();
        for (auto it = mapping.constBegin(); it != mapping.constEnd(); ++it) {
            const int id = it.value().toInt();
            m_nameToId.insert(it.key(), id);
            m_idToName.insert(id, it.key());
        }

        for (const QString &name : booleanFieldNames()) {
            const auto found = m_nameToId.constFind(name);
            if (found != m_nameToId.constEnd()) {
                m_booleanIds.insert(*found);
            }
        }

        if (m_nameToId.isEmpty()) {
            bineasytier::log::warning(bineasytier::log::Channel::Config,
                                QStringLiteral("字段映射表为空：%1").arg(path),
                                QStringLiteral("ConfigUrlCodec"));
        }
    }

    mutable std::shared_mutex m_mutex;
    QMap<QString, int> m_nameToId;
    QMap<int, QString> m_idToName;
    QSet<int> m_booleanIds;
    QString m_path;
    bool m_loaded = false;
    int m_version = 0;
};

// ============================================================
//  TOML → QVariant
// ============================================================

QVariantMap encodeTable(const toml::table &table, const DictionaryStore &dict);

/** @brief 把任意 TOML 节点转成能在 JSON 里表达的值。 */
QVariant encodeNode(const toml::node &node, const DictionaryStore &dict)
{
    // 必须先按节点类型分派再取值。toml11 的 value<bool>() 对整数节点
    // 也会成功（非零即真），直接用会把 mtu=1420 编码成 true→1。
    if (node.is_string()) {
        if (const auto text = node.value<std::string>()) {
            return QString::fromStdString(*text);
        }
        return {};
    }
    if (node.is_boolean()) {
        if (const auto flag = node.value<bool>()) {
            // 链接里用 0/1 而不是 true/false：JSON 布尔在部分粘贴链路里会被改写
            return *flag ? 1 : 0;
        }
        return {};
    }
    if (node.is_integer()) {
        if (const auto number = node.value<int64_t>()) {
            return static_cast<int>(*number);
        }
        return {};
    }
    if (const auto sub = node.as_table()) {
        return encodeTable(*sub, dict);
    }
    if (const auto array = node.as_array()) {
        if (array->empty()) {
            return QVariantList{};
        }
        if (array->front().is_table()) {
            QVariantList list;
            for (const auto &element : *array) {
                if (const auto sub = element.as_table()) {
                    list.append(encodeTable(*sub, dict));
                }
            }
            return list;
        }
        QStringList values;
        for (const auto &element : *array) {
            if (const auto text = element.value<std::string>()) {
                values.append(QString::fromStdString(*text));
            }
        }
        return values;
    }
    return {};
}

QVariantMap encodeTable(const toml::table &table, const DictionaryStore &dict)
{
    QVariantMap result;
    for (const auto &[key, value] : table) {
        const int id = dict.idOf(QString::fromStdString(std::string{key.begin(), key.end()}));
        if (id < 0) {
            // 不在映射表里的字段（daemon 新增的）静默丢弃：写进链接也无法被旧版本读懂
            continue;
        }
        const QVariant encoded = encodeNode(value, dict);
        if (encoded.isValid() && !encoded.isNull()) {
            result.insert(QString::number(id), encoded);
        }
    }
    return result;
}

// ============================================================
//  JSON → TOML 行
// ============================================================

/** @brief 组装一行 `key = value`；类型无法表达时自动跳过。 */
void appendFieldLine(QStringList &lines, int id, const QString &name, const QVariant &value,
                     const DictionaryStore &dict)
{
    const int type = value.userType();

    if (type == QMetaType::QStringList || type == QMetaType::QVariantList) {
        QStringList items;
        if (type == QMetaType::QStringList) {
            items = value.toStringList();
        } else {
            const QVariantList list = value.toList();
            for (const QVariant &element : list) {
                items.append(element.toString());
            }
        }
        QStringList quoted;
        for (const QString &item : items) {
            QString escaped = item;
            escaped.replace(QLatin1Char('\\'), QStringLiteral("\\\\"));
            escaped.replace(QLatin1Char('"'), QStringLiteral("\\\""));
            quoted << QLatin1Char('"') + escaped + QLatin1Char('"');
        }
        lines << QStringLiteral("%1 = [%2]").arg(name, quoted.join(QStringLiteral(", ")));
        return;
    }

    if (type == QMetaType::Int || type == QMetaType::Bool || type == QMetaType::LongLong) {
        const int number = value.toInt();
        if ((number == 0 || number == 1) && dict.isBoolean(id)) {
            lines << QStringLiteral("%1 = %2")
                         .arg(name, number ? QStringLiteral("true") : QStringLiteral("false"));
        } else {
            lines << QStringLiteral("%1 = %2").arg(name).arg(number);
        }
        return;
    }

    if (type == QMetaType::QString) {
        QString escaped = value.toString();
        escaped.replace(QLatin1Char('\\'), QStringLiteral("\\\\"));
        escaped.replace(QLatin1Char('"'), QStringLiteral("\\\""));
        escaped.replace(QLatin1Char('\n'), QStringLiteral("\\n"));
        lines << QStringLiteral("%1 = \"%2\"").arg(name, escaped);
    }
}

/**
 * @brief 判断该字段在 TOML 里是表、表数组还是标量。
 *
 * 用字段名而不是 ID：名字是语义契约，ID 只是当前映射表的内部编号。
 */
enum class FieldShape { Scalar, Table, TableArray };

FieldShape shapeOf(const QString &name)
{
    static const QSet<QString> tables = {
        QStringLiteral("network_identity"),
        QStringLiteral("flags"),
        QStringLiteral("secure_mode"),
    };
    static const QSet<QString> tableArrays = {
        QStringLiteral("peer"),
        QStringLiteral("proxy_network"),
    };

    if (tables.contains(name)) {
        return FieldShape::Table;
    }
    if (tableArrays.contains(name)) {
        return FieldShape::TableArray;
    }
    return FieldShape::Scalar;
}

/** @brief 剥离粘贴时常见的外层引号与内部空白。 */
QString normalizePastedUrl(const QString &raw)
{
    QString clean = raw.trimmed();
    while (clean.startsWith(QLatin1Char('"')) || clean.startsWith(QLatin1Char('\''))) {
        clean = clean.mid(1).trimmed();
    }
    while (clean.endsWith(QLatin1Char('"')) || clean.endsWith(QLatin1Char('\''))) {
        clean = clean.left(clean.size() - 1).trimmed();
    }
    // 聊天工具会把长链接折行，这些换行/空格必须去掉才能解码
    clean.remove(QLatin1Char('\n'));
    clean.remove(QLatin1Char('\r'));
    clean.remove(QLatin1Char(' '));
    return clean;
}

} // namespace

void ConfigUrlCodec::setMappingFilePath(const QString &path)
{
    DictionaryStore::instance().reset(path);
}

ConfigTextResult ConfigUrlCodec::encodeToml(const QString &toml)
{
    DictionaryStore &dict = DictionaryStore::instance();
    if (!dict.ensureLoaded()) {
        return ConfigTextResult::fail(QStringLiteral("字段映射表未加载，无法生成分享链接"));
    }

    toml::table table;
    try {
        table = toml::parse(toml.toStdString());
    } catch (const std::exception &error) {
        return ConfigTextResult::fail(QStringLiteral("TOML 解析失败: %1").arg(QString::fromUtf8(error.what())));
    }

    const QVariantMap data = encodeTable(table, dict);
    if (data.isEmpty()) {
        return ConfigTextResult::fail(QStringLiteral("TOML 中没有可分享的配置字段"));
    }

    QVariantMap wrapper;
    wrapper.insert(QStringLiteral("v"), 1);
    wrapper.insert(QStringLiteral("d"), data);

    const QByteArray json = QJsonDocument::fromVariant(wrapper).toJson(QJsonDocument::Compact);
    return ConfigTextResult::ok(QStringLiteral("bin://")
                                + QString::fromUtf8(json.toBase64(QByteArray::Base64UrlEncoding)));
}

ConfigTextResult ConfigUrlCodec::decodeUrl(const QString &url)
{
    DictionaryStore &dict = DictionaryStore::instance();
    if (!dict.ensureLoaded()) {
        return ConfigTextResult::fail(QStringLiteral("字段映射表未加载，无法解析分享链接"));
    }

    const QString clean = normalizePastedUrl(url);
    const QString lower = clean.toLower();

    if (lower.startsWith(QStringLiteral("easytier://"))) {
        return ConfigTextResult::fail(
            QStringLiteral("这是官方 EasyTier 链接，编码格式与本应用不同；"
                           "请在原工具中导出 TOML 文件后使用文件导入"));
    }
    if (!lower.startsWith(QStringLiteral("bin://")) && !lower.startsWith(QStringLiteral("bineasytier://"))) {
        return ConfigTextResult::fail(QStringLiteral("无效的配置 URL，需要以 bin:// 开头"));
    }

    const QString payload = clean.mid(clean.indexOf(QStringLiteral("://")) + 3);
    if (payload.isEmpty()) {
        return ConfigTextResult::fail(QStringLiteral("URL 载荷为空"));
    }

    const QByteArray decoded = QByteArray::fromBase64(payload.toUtf8(), QByteArray::Base64UrlEncoding);
    if (decoded.isEmpty()) {
        return ConfigTextResult::fail(QStringLiteral("Base64 解码失败，链接可能被截断"));
    }

    QJsonParseError parseError{};
    const QJsonDocument doc = QJsonDocument::fromJson(decoded, &parseError);
    if (parseError.error != QJsonParseError::NoError) {
        return ConfigTextResult::fail(QStringLiteral("JSON 解析失败: %1").arg(parseError.errorString()));
    }

    const QVariantMap wrapper = doc.object().toVariantMap();
    if (wrapper.value(QStringLiteral("v")).toInt() != 1) {
        return ConfigTextResult::fail(QStringLiteral("不支持的链接版本，请升级应用"));
    }

    const QVariantMap data = wrapper.value(QStringLiteral("d")).toMap();
    if (data.isEmpty()) {
        return ConfigTextResult::fail(QStringLiteral("链接中没有配置数据"));
    }

    QStringList rootLines;
    QStringList sectionLines;

    for (auto it = data.constBegin(); it != data.constEnd(); ++it) {
        const int id = it.key().toInt();
        const QString name = dict.nameOf(id);
        if (name.isEmpty()) {
            continue;
        }

        switch (shapeOf(name)) {
        case FieldShape::Table: {
            const QVariantMap sub = it.value().toMap();
            if (sub.isEmpty()) {
                break;
            }
            sectionLines << QString();
            sectionLines << QStringLiteral("[%1]").arg(name);
            for (auto sub_it = sub.constBegin(); sub_it != sub.constEnd(); ++sub_it) {
                const int subId = sub_it.key().toInt();
                const QString subName = dict.nameOf(subId);
                if (!subName.isEmpty()) {
                    appendFieldLine(sectionLines, subId, subName, sub_it.value(), dict);
                }
            }
            break;
        }
        case FieldShape::TableArray: {
            const QVariantList entries = it.value().toList();
            for (const QVariant &entry : entries) {
                const QVariantMap fields = entry.toMap();
                if (fields.isEmpty()) {
                    continue;
                }
                sectionLines << QString();
                sectionLines << QStringLiteral("[[%1]]").arg(name);
                for (auto sub_it = fields.constBegin(); sub_it != fields.constEnd(); ++sub_it) {
                    const int subId = sub_it.key().toInt();
                    const QString subName = dict.nameOf(subId);
                    if (!subName.isEmpty()) {
                        appendFieldLine(sectionLines, subId, subName, sub_it.value(), dict);
                    }
                }
            }
            break;
        }
        case FieldShape::Scalar:
            appendFieldLine(rootLines, id, name, it.value(), dict);
            break;
        }
    }

    const QString toml = (rootLines + sectionLines).join(QLatin1Char('\n')) + QLatin1Char('\n');
    if (toml.trimmed().isEmpty()) {
        return ConfigTextResult::fail(QStringLiteral("解码后配置为空"));
    }
    return ConfigTextResult::ok(toml);
}
