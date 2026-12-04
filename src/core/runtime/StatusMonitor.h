/**
 * @file StatusMonitor.h
 * @brief 运行中实例状态的异步解码入口
 *
 * daemon 的 collect_network_infos 结果里每个实例都是一段 Base64 载荷，解码与
 * 结构化解析都有成本。本类只负责「丢到后台线程解析，再把结果送回本线程」，
 * 解析逻辑本身在 InstanceInfoDecoder 里，是纯函数。
 */
#pragma once

#include <QJsonObject>
#include <QObject>
#include <QVariantList>

/** @brief 把 daemon 网络信息载荷异步解析为节点列表与事件日志 */
class StatusMonitor : public QObject {
    Q_OBJECT

public:
    explicit StatusMonitor(QObject *parent = nullptr);

    /**
     * @brief 处理一次 collect_network_infos 的响应
     * @param result daemon 返回的完整结果对象，内部 instances 数组逐项解析
     */
    void processNetworkInfos(const QJsonObject &result);

signals:
    /**
     * @brief 单个实例解析完成
     * @param instName 实例名
     * @param nodeInfos 节点信息（元素为 QVariantMap）
     * @param logEntries 事件日志（元素为 {rawTimestamp, timestamp, message}）
     */
    void instanceInfoParsed(const QString &instName,
                            const QVariantList &nodeInfos,
                            const QVariantList &logEntries);

private:
    /// 提交一次后台解码；结果通过排队方式回到本对象所在线程
    void decodeAsync(const QString &instName, const QString &base64Payload);
};
