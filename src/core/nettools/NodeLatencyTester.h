/**
 * @file NodeLatencyTester.h
 * @brief 收藏节点 TCP 连通性测试服务
 *
 * 对 tcp://host:port 形式的节点地址发起 TCP 连接拨测，测量建连耗时。
 * udp/quic 之类 UDP 协议无法用 TCP 建连反映连通性，直接返回不支持。
 * 多个节点可并发测试，结果经 testFinished 逐个通知 QML。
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

    /// 该地址能否拨测（TCP 类协议且主机非空）
    Q_INVOKABLE bool isTestable(const QString &uri) const;
    /// 发起单个节点连通性测试（异步，结果经 testFinished 通知）
    Q_INVOKABLE void testNode(const QString &uri);
    /// 取消所有进行中的测试（不逐个发 testFinished）
    Q_INVOKABLE void cancelAll();

    bool testing() const;

    /// 调整建连超时；主要给测试用，避免为了验超时等三秒
    void setConnectTimeoutMs(int timeoutMs);

signals:
    /// 单个测试开始
    void testStarted(const QString &uri);
    /// 单个测试结束：ok=true 时 latencyMs 为建连耗时，ok=false 时 message 为原因
    void testFinished(const QString &uri, bool ok, int latencyMs, const QString &message);
    /// 是否有测试进行中发生变化
    void testingChanged();

private:
    /// 地址解析结果：可拨测、协议不支持、地址无效
    struct Target {
        enum class Status { Testable, UdpProtocol, Invalid };

        Status status = Status::Invalid;
        QString host;
        quint16 port = 0;
    };

    /// 一次进行中的拨测
    struct Session {
        QTcpSocket *socket = nullptr;
        QElapsedTimer timer;
    };

    /// 剥协议前缀并拆 host:port；协议族判定也在这里做，调用方不再各写一遍
    static Target parseTarget(const QString &uri);

    /// 结算一次拨测：ok 时 message 被替换为「连通」
    void finish(const QString &uri, bool ok, const QString &message);

    /// 仅在 testing() 相对 wasTesting 翻转时发信号
    void syncTesting(bool wasTesting);

    /// uri → 会话。以 URI 为键，重复请求与结算都是一次查找
    QHash<QString, Session> m_sessions;
    int m_connectTimeoutMs = 3000;
};
