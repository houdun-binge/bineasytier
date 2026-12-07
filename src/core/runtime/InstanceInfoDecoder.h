/**
 * @file InstanceInfoDecoder.h
 * @brief daemon 运行信息的纯解码层
 *
 * collect_network_infos 返回的是「Base64 包裹的 JSON」，其中节点表与事件流都是
 * protobuf-to-JSON 的原始结构。这里的函数只做「字节 → 展示数据」的转换，
 * 不持有任何状态、不碰 Qt 对象，因此可以在任意线程上跑，也可以直接断言。
 */
#pragma once

#include <QJsonObject>
#include <QJsonValue>
#include <QString>
#include <QVariantList>

namespace bineasytier::runtime {

/// 一次实例载荷的解码结果
struct DecodedInstance {
    bool valid = false;   ///< base64 与 JSON 都合法时为真
    QVariantList nodes;   ///< 节点信息列表
    QVariantList logs;    ///< 事件日志列表（时间升序）
};

/**
 * @brief 解码 collect_network_infos 中单个实例的 value 字段
 * @param base64Payload daemon 返回的 Base64 字符串
 * @return 解码结果；载荷非法时 valid 为 false 且列表为空
 */
DecodedInstance decodeInstancePayload(const QString &base64Payload);

/// 从已解析的实例 JSON 中提取节点信息（本机节点在首位）
QVariantList decodeNodes(const QJsonObject &json);

/// 从已解析的实例 JSON 中提取事件日志（按时间升序）
QVariantList decodeEvents(const QJsonObject &json);

/**
 * @brief 把单个事件渲染为中文描述
 * @param type 事件类型（事件对象的唯一键）
 * @param data 事件数据
 * @return 描述文本；未识别的类型回落为「类型: 原始数据」
 */
QString describeEvent(const QString &type, const QJsonValue &data);

/// ISO 时间戳（2026-04-05T08:52:59）→ 展示用 04-05 08:52:59
QString formatEventTime(const QString &isoTimestamp);

/// 32 位地址整数 → 点分十进制 IPv4
QString ipv4Text(quint32 address);

} // namespace bineasytier::runtime
