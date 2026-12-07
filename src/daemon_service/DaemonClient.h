/**
 * @file DaemonClient.h
 * @brief daemon IPC 客户端
 *
 * 通过 QLocalSocket 连接 bineasytier-daemon 的本地 socket，提供 JSON-RPC 风格的
 * 异步请求-响应能力。
 *
 * 状态机：
 * @code
 *   Disconnected --connectToDaemon--> Connecting --socket connected--> Connected
 *   Connected    --socket 断开------> Disconnected --(自动重连)------> Connecting
 * @endcode
 *
 * 失败路径统一经 QFuture 异常通道交付，调用方只需 result() 在一处捕获。
 */
#pragma once

#include "daemon_service/IpcMessage.h"

#include <QByteArray>
#include <QFuture>
#include <QHash>
#include <QJsonObject>
#include <QLocalSocket>
#include <QObject>
#include <QString>
#include <QTimer>

#include <chrono>
#include <memory>

#include <QPromise>

/** @brief 与 bineasytier-daemon 通信的 IPC 客户端 */
class DaemonClient : public QObject {
    Q_OBJECT

    /// 连接状态，供 C++ 侧监听（QML 请用 BackendStatusViewModel）
    Q_PROPERTY(ConnectionState connectionState READ connectionState NOTIFY connectionStateChanged FINAL)

public:
    /// 连接状态
    enum class ConnectionState {
        Disconnected, ///< 未连接或已断开
        Connecting,   ///< 正在建立连接
        Connected,    ///< 已连接，可收发消息
    };
    Q_ENUM(ConnectionState)

    explicit DaemonClient(QObject *parent = nullptr);
    ~DaemonClient() override;

    ConnectionState connectionState() const;

    /// 发起异步连接；结果经 connectionStateChanged 通知
    void connectToDaemon(const QString &socketName = QStringLiteral("bineasytier-daemon.sock"));
    /// 主动断开并停止自动重连；待处理请求会收到异常
    void disconnectFromDaemon();

    /**
     * @brief 发送请求并返回异步结果
     * @param method daemon RPC 方法名
     * @param params 请求参数
     * @return 异步结果；未连接、写失败、超时、daemon 报错都会以 QException 形式抛出
     */
    QFuture<QJsonObject> call(const QString &method, const QJsonObject &params);

    static constexpr int kDefaultRequestTimeoutMs = 30000;
    /// 断线后重连延时
    static constexpr int kReconnectDelayMs = 2000;

    /// 调整单次请求超时；传 0 或负数表示不设超时
    void setRequestTimeout(int ms);

signals:
    void connectionStateChanged(ConnectionState state);
    /// daemon 主动推送的通知（id = 0）
    void notificationReceived(const QString &method, const QJsonObject &params);

private:
    /// 一次在途请求
    struct PendingCall {
        std::shared_ptr<QPromise<QJsonObject>> promise;
        std::chrono::steady_clock::time_point deadline;
    };

    void onReadyRead();
    void onSocketConnected();
    void onSocketError();
    void onDisconnected();

    void setState(ConnectionState state);
    void tryConnect();

    /// 拆解出的单条消息交给请求表或通知信号
    void dispatch(const IpcMessage &message);
    /// 取走并移除一条在途请求；不存在时返回空
    std::shared_ptr<QPromise<QJsonObject>> takePending(int id);
    /// 让所有在途请求以给定原因失败
    void failAllPending(const QString &reason);
    /// 扫描并结算超时请求
    void expireOverdueCalls();

    /// 分配请求 ID；0 保留给通知，故从 1 起
    int nextRequestId();

    ConnectionState m_state = ConnectionState::Disconnected;
    QLocalSocket *m_socket = nullptr;
    QTimer *m_reconnectTimer = nullptr;
    QTimer m_timeoutSweeper; ///< 统一扫描超时，避免每个请求各起一个定时器
    QString m_socketName;
    bool m_manualDisconnect = false;

    QByteArray m_readBuffer;                ///< 接收缓冲区，可能残留半包
    QHash<int, PendingCall> m_pending;      ///< 在途请求表
    int m_nextId = 1;
    int m_requestTimeoutMs = kDefaultRequestTimeoutMs;
};
