/**
 * @file IpcMessage.cpp
 * @brief daemon IPC 消息的构造与序列化
 */
#include "daemon_service/IpcMessage.h"

#include <QJsonDocument>
#include <QJsonParseError>

namespace {

// 线上字段名集中在此，读写两侧共用，避免拼写漂移
constexpr char kFieldId[] = "id";
constexpr char kFieldMethod[] = "method";
constexpr char kFieldParams[] = "params";
constexpr char kFieldResult[] = "result";
constexpr char kFieldError[] = "error";
constexpr char kFieldErrorMessage[] = "message";

/**
 * @brief 可选数据字段表
 *
 * toJson / fromJson 共用同一张表，新增字段只需在此加一行。
 * skipOnError 用于表达「失败响应不携带 result」这一线上约定。
 */
struct OptionalField {
    const char *key;                    ///< JSON 键名
    QJsonObject IpcMessage::*member;    ///< 对应成员
    bool skipOnError;                   ///< 失败响应时是否跳过该字段
};

constexpr OptionalField kOptionalFields[] = {
    {kFieldParams, &IpcMessage::params, false},
    {kFieldResult, &IpcMessage::result, true},
};

} // namespace

IpcMessage IpcMessage::request(int id, const QString &method, const QJsonObject &params)
{
    IpcMessage message;
    message.id = id;
    message.method = method;
    message.params = params;
    return message;
}

IpcMessage IpcMessage::response(int id, const QString &method, const QJsonObject &result)
{
    IpcMessage message;
    message.id = id;
    message.method = method;
    message.result = result;
    return message;
}

IpcMessage IpcMessage::error(int id, const QString &method, const QString &message)
{
    IpcMessage envelope;
    envelope.id = id;
    envelope.method = method;
    envelope.isError = true;
    envelope.errorMessage = message;
    return envelope;
}

IpcMessage IpcMessage::malformed()
{
    IpcMessage message;
    message.parseOk = false;
    message.isError = true;
    message.errorMessage = QStringLiteral("invalid json");
    return message;
}

IpcMessage IpcMessage::fromJson(const QByteArray &json)
{
    QJsonParseError parseError{};
    const QJsonDocument document = QJsonDocument::fromJson(json, &parseError);

    // 只接受 JSON 对象；数组、标量与语法错误一律判为非法帧
    if (parseError.error != QJsonParseError::NoError || !document.isObject())
        return malformed();

    const QJsonObject envelope = document.object();

    IpcMessage message;
    message.id = envelope.value(QLatin1String(kFieldId)).toInt();
    message.method = envelope.value(QLatin1String(kFieldMethod)).toString();

    for (const auto &field : kOptionalFields) {
        const QJsonValue value = envelope.value(QLatin1String(field.key));
        if (value.isObject())
            message.*(field.member) = value.toObject();
    }

    // error 是嵌套对象：{ "error": { "message": "..." } }
    const QJsonValue errorValue = envelope.value(QLatin1String(kFieldError));
    if (errorValue.isObject()) {
        message.isError = true;
        message.errorMessage = errorValue.toObject().value(QLatin1String(kFieldErrorMessage)).toString();
    }

    return message;
}

QByteArray IpcMessage::toJson() const
{
    QJsonObject envelope;
    envelope[QLatin1String(kFieldId)] = id;
    envelope[QLatin1String(kFieldMethod)] = method;

    for (const auto &field : kOptionalFields) {
        if (field.skipOnError && isError)
            continue;
        const QJsonObject &value = this->*(field.member);
        if (!value.isEmpty())
            envelope[QLatin1String(field.key)] = value;
    }

    if (isError) {
        envelope[QLatin1String(kFieldError)] =
            QJsonObject{{QLatin1String(kFieldErrorMessage), errorMessage}};
    }

    return QJsonDocument(envelope).toJson(QJsonDocument::Compact);
}
