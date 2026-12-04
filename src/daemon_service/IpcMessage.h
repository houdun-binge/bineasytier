/**
 * @file IpcMessage.h
 * @brief daemon IPC 的消息封装（JSON-RPC 风格）
 *
 * 线上格式共四类，靠字段组合区分，没有独立的类型字段：
 * @code
 *   请求   { "id": N, "method": "...", "params":  {...} }
 *   成功   { "id": N, "method": "...", "result":  {...} }
 *   失败   { "id": N, "method": "...", "error":   { "message": "..." } }
 *   通知   { "id": 0, "method": "...", "params":  {...} }   // id 固定为 0
 * @endcode
 *
 * 因为 id=0 被保留给主动推送，请求 ID 必须从 1 开始分配。
 */
#pragma once

#include <QByteArray>
#include <QJsonObject>
#include <QString>

/** @brief 一条 IPC 消息；纯值类型，可安全拷贝 */
struct IpcMessage {
    int id = 0;           ///< 请求/响应 ID；通知为 0
    QString method;       ///< 方法名
    QJsonObject params;   ///< 请求参数或通知载荷
    QJsonObject result;   ///< 成功响应数据
    QString errorMessage; ///< 失败响应文本，仅 isError 为真时有效
    bool isError = false; ///< 是否失败响应
    bool parseOk = true;  ///< 来源字节是否为合法信封；非法帧为 false，调用方应丢弃

    /// 构造请求消息
    static IpcMessage request(int id, const QString &method, const QJsonObject &params);
    /// 构造成功响应消息
    static IpcMessage response(int id, const QString &method, const QJsonObject &result);
    /// 构造失败响应消息
    static IpcMessage error(int id, const QString &method, const QString &message);

    /// 解析帧载荷；非法 JSON 返回 parseOk=false 的消息而非抛出
    static IpcMessage fromJson(const QByteArray &json);

    /// 序列化为紧凑 JSON 帧载荷
    QByteArray toJson() const;

private:
    /// 构造一条「解析失败」的消息，字段保持默认值
    static IpcMessage malformed();
};
