/**
 * @file NodeLatencyTester.h
 * @brief 收藏节点 TCP 连通性测试服务（BinEasyTier 新增功能）
 *
 * 对 tcp://host:port 形式的节点地址发起 TCP 连接拨测，测量建连耗时（延迟）。
 * udp/quic 等 UDP 类协议无法用 TCP 拨测，直接返回不支持提示。
 * 支持多个节点并发测试，结果经 testFinished 信号逐个通知 QML。
 */
#pragma once

#include <QElapsedTimer>
#include <QHash>
#include <QObject>
#include <QString>

class QTcpSocket;

/**
 * @brief 节点连通性测试服务，注册为 QML 单例 NodeLatencyTester
 */
class NodeLatencyTester : public QObject {
    Q_OBJECT
    /// 是否存在进行中的测试
    Q_PROPERTY(bool testing READ testing NOTIFY testingChanged FINAL)

public:
    explicit NodeLatencyTester(QObject *parent = nullptr);
    ~NodeLatencyTester() override;

    /// 解析 URI 是否可测（TCP 类协议且有端口）
    Q_INVOKABLE bool isTestable(const QString &uri) const;
    /// 发起单个节点连通性测试（异步，结果经 testFinished 通知）
    Q_INVOKABLE void testNode(const QString &uri);
    /// 取消所有进行中的测试
    Q_INVOKABLE void cancelAll();

    bool testing() const;

signals:
    /// 单个测试开始
    void testStarted(const QString &uri);
    /// 单个测试结束：ok=true 时 latencyMs 为建连耗时，ok=false 时 message 为原因
    void testFinished(const QString &uri, bool ok, int latencyMs, const QString &message);
    /// 是否有测试进行中发生变化
    void testingChanged();

private:
    /// 一次进行中的拨测上下文
    struct PendingTest {
        QString uri;          ///< 原始 URI（信号回传用）
        QString host;         ///< 解析出的主机
        quint16 port = 0;     ///< 解析出的端口
        QElapsedTimer timer;  ///< 计时器
    };

    void finish(QTcpSocket *socket, bool ok, const QString &message);

    QHash<QTcpSocket *, PendingTest> m_pending; ///< socket → 测试上下文
};
