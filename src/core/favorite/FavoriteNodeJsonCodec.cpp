/**
 * @file FavoriteNodeJsonCodec.cpp
 *
 * 字段名的三种命名风格（uri / display_name / publicKey）是对外契约的一部分，
 * 只能从这里的常量改：改一处就会让已分发的收藏文件导入后丢公钥或名字。
 */
#include "FavoriteNodeJsonCodec.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>

namespace {

/// 统一的字段名，避免各处手写字符串
constexpr char kUri[] = "uri";
constexpr char kDisplayName[] = "display_name";
constexpr char kPublicKey[] = "publicKey";

/**
 * @brief 从数组元素还原一个节点。
 *
 * 不是对象、或缺 uri 的条目返回 uri 为空的节点 —— 两者都无法连接，
 * 调用方据此统一计入跳过数，不必在循环里分辨是哪种情形。
 */
FavoriteNode nodeFromJson(const QJsonValue &value)
{
    FavoriteNode node;
    if (!value.isObject())
        return node;

    const QJsonObject object = value.toObject();
    node.uri = object.value(QLatin1String(kUri)).toString().trimmed();
    if (node.uri.isEmpty())
        return node;

    node.name = object.value(QLatin1String(kDisplayName)).toString().trimmed();
    if (node.name.isEmpty())
        node.name = FavoriteNodeJsonCodec::defaultDisplayName();
    node.publicKey = object.value(QLatin1String(kPublicKey)).toString().trimmed();
    return node;
}

/// 与 nodeFromJson 对称：缺名字时写回历史占位名，读回后名字不会变空
QJsonObject nodeToJson(const FavoriteNode &node)
{
    QJsonObject object;
    object.insert(QLatin1String(kUri), node.uri);
    object.insert(QLatin1String(kDisplayName),
                  node.name.isEmpty() ? FavoriteNodeJsonCodec::defaultDisplayName() : node.name);
    object.insert(QLatin1String(kPublicKey), node.publicKey);
    return object;
}

} // namespace

QString FavoriteNodeJsonCodec::defaultDisplayName()
{
    return QStringLiteral("UNKNOW");
}

FavoriteNodeJsonParseResult FavoriteNodeJsonCodec::parseNodes(const QByteArray &json)
{
    FavoriteNodeJsonParseResult result;

    QJsonParseError parseError{};
    const QJsonDocument doc = QJsonDocument::fromJson(json, &parseError);
    if (parseError.error != QJsonParseError::NoError) {
        result.error = QStringLiteral("JSON 格式错误: %1").arg(parseError.errorString());
        return result;
    }
    if (!doc.isArray()) {
        // 顶层必须是数组；对象包裹的格式属于另一套接口，这里不做猜测
        result.error = QStringLiteral("节点文件格式错误：顶层必须是数组");
        return result;
    }

    const QJsonArray array = doc.array();
    result.nodes.reserve(array.size());
    for (const QJsonValue &value : array) {
        const FavoriteNode node = nodeFromJson(value);
        if (node.uri.isEmpty()) {
            ++result.skippedCount;
            continue;
        }
        result.nodes.append(node);
    }

    return result;
}

QByteArray FavoriteNodeJsonCodec::toJson(const QList<FavoriteNode> &nodes)
{
    QJsonArray array;
    for (const FavoriteNode &node : nodes)
        array.append(nodeToJson(node));

    // 缩进输出：这个文件用户会打开看，紧凑格式不利于手工编辑
    return QJsonDocument(array).toJson(QJsonDocument::Indented);
}

FavoriteNodeJsonParseResult FavoriteNodeJsonCodec::loadNodes(const QUrl &fileUrl)
{
    FavoriteNodeJsonParseResult result;

    const QString path = pathFromUrl(fileUrl);
    if (path.isEmpty()) {
        result.error = QStringLiteral("节点文件路径为空");
        return result;
    }

    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        result.error = QStringLiteral("无法打开节点文件: %1").arg(path);
        return result;
    }

    // 解析错误与读文件错误走同一个出口：调用方拿到的都是「不能导入」+ 原因
    return parseNodes(file.readAll());
}

bool FavoriteNodeJsonCodec::saveNodes(const QUrl &fileUrl, const QList<FavoriteNode> &nodes,
                                      QString *error)
{
    const auto fail = [error](const QString &message) {
        if (error)
            *error = message;
        return false;
    };

    const QString path = pathFromUrl(fileUrl);
    if (path.isEmpty())
        return fail(QStringLiteral("节点文件路径为空"));

    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return fail(QStringLiteral("无法写入节点文件: %1").arg(path));
    // write 返回 -1 表示写失败；短写在此格式下不现实，不做部分写入的重试
    if (file.write(toJson(nodes)) < 0)
        return fail(QStringLiteral("写入节点文件失败: %1").arg(path));
    return true;
}

QString FavoriteNodeJsonCodec::pathFromUrl(const QUrl &fileUrl)
{
    if (fileUrl.isLocalFile())
        return fileUrl.toLocalFile();
    // qrc 资源在 Qt 里用 ":/..." 访问，而不是 qrc:// 形式
    if (fileUrl.scheme() == QStringLiteral("qrc"))
        return QStringLiteral(":") + fileUrl.path();
    // 无 scheme 的路径（测试里常见）原样当作文件路径
    return fileUrl.toString();
}
