/**
 * @file DaemonClient.cpp
 * @brief daemon IPC 客户端实现
 */
#include "daemon_service/DaemonClient.h"

#include "daemon_service/DaemonError.h"
#include "daemon_service/FrameProtocol.h"

#include <QCoreApplication>

#include <algorithm>

namespace {

/// 已启动且已结束的 QPromise，转成 QFuture 供调用方取用
QFuture<QJsonObject> finishedWithError(const QString &reason)
{
    auto promise = std::make_shared<QPromise<QJsonObject>>();
    promise->start();
    promise->setException(bineasytier::daemon::Error(reason));
    promise->finish();
    return promise->future();
}

/// 超时扫描周期：请求超时的四分之一，限制在 50~500ms 之间，
/// 既保证及时结算，也不会让空闲期的定时器开销变高。
int sweepInterval(int requestTimeoutMs)
{
    return std::clamp(requestTimeoutMs / 4, 50, 500);
}

} // namespace

DaemonClient::DaemonClient(QObject *parent)
    : QObject(parent)
    , m_socket(new QLocalSocket(this))
    , m_reconnectTimer(new QTimer(this))
{
    // 重连定时器：单次触发，到点后重新尝试连接
    m_reconnectTimer->setSingleShot(true);
    m_reconnectTimer->setInterval(kReconnectDelayMs);

    m_timeoutSweeper.setInterval(sweepInterval(kDefaultRequestTimeoutMs));
    connect(&m_timeoutSweeper, &QTimer::timeout, this, &DaemonClient::expireOverdueCalls);

    connect(m_reconnectTimer, &QTimer::timeout, this, &DaemonClient::tryConnect);
    connect(m_socket, &QLocalSocket::connected, this, &DaemonClient::onSocketConnected);
    connect(m_socket, &QLocalSocket::errorOccurred, this, &DaemonClient::onSocketError);
    connect(m_socket, &QLocalSocket::readyRead, this, &DaemonClient::onReadyRead);
    connect(m_socket, &QLocalSocket::disconnected, this, &DaemonClient::onDisconnected);
}

DaemonClient::~DaemonClient()
{
    // 停止全部定时器，避免析构过程中回调进入已失效的成员
    m_reconnectTimer->stop();
    m_timeoutSweeper.stop();
}

DaemonClient::ConnectionState DaemonClient::connectionState() const
{
    return m_state;
}

void DaemonClient::setRequestTimeout(int ms)
{
    m_requestTimeoutMs = ms;
    if (m_requestTimeoutMs <= 0) {
        m_timeoutSweeper.stop();
        return;
    }
    m_timeoutSweeper.setInterval(sweepInterval(m_requestTimeoutMs));
    if (!m_pending.isEmpty())
        m_timeoutSweeper.start();
}

void DaemonClient::connectToDaemon(const QString &socketName)
{
    m_socketName = socketName;
    m_manualDisconnect = false;
    tryConnect();
}

void DaemonClient::disconnectFromDaemon()
{
    m_manualDisconnect = true;
    m_reconnectTimer->stop();
    m_socket->disconnectFromServer();
}

QFuture<QJsonObject> DaemonClient::call(const QString &method, const QJsonObject &params)
{
    if (m_state != ConnectionState::Connected)
        return finishedWithError(QStringLiteral("daemon not connected"));

    const int id = nextRequestId();
    const QByteArray frame = FrameProtocol::encode(IpcMessage::request(id, method, params).toJson());

    if (m_socket->write(frame) != frame.size())
        return finishedWithError(QStringLiteral("socket write failed"));
    m_socket->flush();

    auto promise = std::make_shared<QPromise<QJsonObject>>();
    promise->start();
    const QFuture<QJsonObject> future = promise->future();

    if (m_requestTimeoutMs > 0) {
        m_pending.insert(id, {promise, std::chrono::steady_clock::now() + std::chrono::milliseconds(m_requestTimeoutMs)});
        m_timeoutSweeper.start();
    } else {
        m_pending.insert(id, {promise, std::chrono::steady_clock::time_point::max()});
    }

    return future;
}

int DaemonClient::nextRequestId()
{
    // id=0 是通知的保留值，回绕后必须回到 1
    if (m_nextId <= 0)
        m_nextId = 1;
    return m_nextId++;
}

void DaemonClient::onReadyRead()
{
    m_readBuffer.append(m_socket->readAll());

    // decode 会消费掉已拆出的字节，缓冲区只留半包尾部
    const QList<QByteArray> payloads = FrameProtocol::decode(m_readBuffer);
    for (const QByteArray &payload : payloads)
        dispatch(IpcMessage::fromJson(payload));
}

void DaemonClient::dispatch(const IpcMessage &message)
{
    // 非法帧既不是通知也不是响应，静默丢弃
    if (!message.parseOk)
        return;

    if (message.id == 0) {
        emit notificationReceived(message.method, message.params);
        return;
    }

    // 取不到说明已超时清理或属于重复响应
    const auto promise = takePending(message.id);
    if (!promise)
        return;

    if (message.isError)
        promise->setException(bineasytier::daemon::Error(QStringLiteral("daemon error: ") + message.errorMessage));
    else
        promise->addResult(message.result);
    promise->finish();
}

std::shared_ptr<QPromise<QJsonObject>> DaemonClient::takePending(int id)
{
    const auto node = m_pending.find(id);
    if (node == m_pending.end())
        return nullptr;

    const auto promise = node->promise;
    m_pending.erase(node);
    if (m_pending.isEmpty())
        m_timeoutSweeper.stop();
    return promise;
}

void DaemonClient::failAllPending(const QString &reason)
{
    // 先整体搬出表再结算：结算会触发调用方回调，回调里可能再次 call()
    const auto pending = std::move(m_pending);
    m_pending.clear();
    m_timeoutSweeper.stop();

    for (const PendingCall &call : pending) {
        call.promise->setException(bineasytier::daemon::Error(reason));
        call.promise->finish();
    }
}

void DaemonClient::expireOverdueCalls()
{
    const auto now = std::chrono::steady_clock::now();

    // 先收集再结算，避免结算回调里修改 m_pending 打乱遍历
    QList<int> overdue;
    overdue.reserve(m_pending.size());
    for (auto it = m_pending.cbegin(); it != m_pending.cend(); ++it) {
        if (now >= it->deadline)
            overdue.append(it.key());
    }

    for (int id : overdue) {
        if (const auto promise = takePending(id)) {
            promise->setException(bineasytier::daemon::Error(QStringLiteral("request timeout")));
            promise->finish();
        }
    }
}

void DaemonClient::onSocketConnected()
{
    // 新连接从头编号，并清掉旧连接可能残留的半包
    m_nextId = 1;
    m_readBuffer.clear();
    m_reconnectTimer->stop();
    setState(ConnectionState::Connected);
}

void DaemonClient::onSocketError()
{
    // Connected 状态下的错误会随后触发 disconnected，统一在那里处理
    if (m_state != ConnectionState::Connecting)
        return;

    setState(ConnectionState::Disconnected);

    if (m_manualDisconnect) {
        // Connecting 阶段主动断开时 Qt 走 errorOccurred 而非 disconnected，
        // 在此消费掉标记，避免下一轮又触发自动重连
        m_manualDisconnect = false;
        return;
    }

    m_reconnectTimer->start();
}

void DaemonClient::onDisconnected()
{
    failAllPending(QStringLiteral("daemon disconnected"));
    setState(ConnectionState::Disconnected);

    if (m_manualDisconnect) {
        m_manualDisconnect = false;
        return;
    }

    // 应用退出过程中不再重连，否则会把退出拖成死循环
    if (QCoreApplication::closingDown())
        return;

    tryConnect();
}

void DaemonClient::setState(ConnectionState state)
{
    if (m_state == state)
        return;
    m_state = state;
    emit connectionStateChanged(m_state);
}

void DaemonClient::tryConnect()
{
    if (m_state == ConnectionState::Connected)
        return;
    if (QCoreApplication::closingDown())
        return;

    setState(ConnectionState::Connecting);
    m_socket->connectToServer(m_socketName);
}
