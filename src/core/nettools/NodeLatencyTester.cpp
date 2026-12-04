/**
 * @file NodeLatencyTester.cpp
 * @brief 收藏节点 TCP 连通性测试服务实现
 */
#include "NodeLatencyTester.h"

#include <QTcpSocket>
#include <QTimer>

#include <utility>

namespace {

/// EasyTier 默认端口：节点地址省略端口时使用
constexpr quint16 kDefaultPort = 11010;

/// 可 TCP 建连的协议前缀；ws/wss 握手阶段仍走 TCP，因此同样适用
constexpr const char *kTcpSchemes[] = { "tcp://", "wss://", "ws://", "wg://" };

/// UDP 类协议前缀：TCP 建连结果不能反映其连通性
constexpr const char *kUdpSchemes[] = { "udp://", "quic://" };

bool hasScheme(const QString &text, const char *scheme)
{
    return text.startsWith(QLatin1String(scheme), Qt::CaseInsensitive);
}

/// 剥掉 TCP 类协议前缀；不在表内的前缀原样保留，由调用方判定
QString stripTcpScheme(const QString &text)
{
    for (const char *scheme : kTcpSchemes) {
        if (hasScheme(text, scheme))
            return text.mid(static_cast<int>(qstrlen(scheme)));
    }
    return text;
}

/**
 * @brief 从 host[:port] 中拆出主机；端口经 outPort 返回。
 *
 * 缺端口、端口段非法、纯 IPv6 字面量（[::1]）都退回默认端口 ——
 * 拨测只需要一个可连的地址，格式细节不值得区分成多种错误。
 * 主机部分为空时返回空串，调用方据此判为无效地址。
 */
QString hostOf(const QString &address, quint16 *outPort)
{
    *outPort = kDefaultPort;

    const QString trimmed = address.trimmed();
    if (trimmed.isEmpty())
        return QString();

    const int colon = trimmed.lastIndexOf(QLatin1Char(':'));
    const int bracket = trimmed.lastIndexOf(QLatin1Char(']'));
    // 方括号之后才可能是端口分隔符：[::1] 不带端口，[::1]:11010 带
    if (bracket > 0 && colon < bracket)
        return trimmed;

    bool portOk = false;
    const quint16 parsed =
        (colon > 0 && colon < trimmed.size() - 1) ? trimmed.mid(colon + 1).toUShort(&portOk) : 0;
    if (!portOk)
        return trimmed; // 无端口段或端口非法（含未加方括号的裸 IPv6）

    *outPort = parsed;
    return trimmed.left(colon);
}

} // namespace

NodeLatencyTester::NodeLatencyTester(QObject *parent)
    : QObject(parent)
{
}

NodeLatencyTester::~NodeLatencyTester()
{
    // 析构期不发信号：这些 socket 由父子关系回收，只需把连接断掉
    for (const Session &session : std::as_const(m_sessions))
        session.socket->abort();
    m_sessions.clear();
}

bool NodeLatencyTester::testing() const
{
    return !m_sessions.isEmpty();
}

void NodeLatencyTester::setConnectTimeoutMs(int timeoutMs)
{
    if (timeoutMs > 0)
        m_connectTimeoutMs = timeoutMs;
}

NodeLatencyTester::Target NodeLatencyTester::parseTarget(const QString &uri)
{
    const QString text = uri.trimmed();

    // UDP 类协议不剥前缀：其前缀本身就是要判定的信息
    for (const char *scheme : kUdpSchemes) {
        if (hasScheme(text, scheme))
            return { Target::Status::UdpProtocol, QString(), 0 };
    }

    Target target;
    target.host = hostOf(stripTcpScheme(text), &target.port);
    target.status = target.host.isEmpty() ? Target::Status::Invalid : Target::Status::Testable;
    return target;
}

bool NodeLatencyTester::isTestable(const QString &uri) const
{
    return parseTarget(uri).status == Target::Status::Testable;
}

void NodeLatencyTester::testNode(const QString &uri)
{
    const Target target = parseTarget(uri);

    switch (target.status) {
    case Target::Status::UdpProtocol:
        emit testFinished(uri, false, 0, tr("UDP/QUIC 协议不支持 TCP 连通性测试"));
        return;
    case Target::Status::Invalid:
        emit testFinished(uri, false, 0, tr("地址格式无效，应为 host:port"));
        return;
    case Target::Status::Testable:
        break;
    }

    if (m_sessions.contains(uri))
        return; // 同一地址已在测试中，重复请求直接忽略

    auto *socket = new QTcpSocket(this);
    Session session;
    session.socket = socket;
    session.timer.start();
    m_sessions.insert(uri, session);

    emit testStarted(uri);

    // connected / errorOccurred / 超时三路都收口到 finish()；
    // 以 uri 为键，finish 天然幂等，先到的那一路结算后其余两路自然失效
    connect(socket, &QTcpSocket::connected, this, [this, uri]() { finish(uri, true, QString()); });
    connect(socket, &QTcpSocket::errorOccurred, this, [this, uri, socket](QTcpSocket::SocketError) {
        finish(uri, false, socket->errorString());
    });
    QTimer::singleShot(m_connectTimeoutMs, socket, [this, uri]() {
        finish(uri, false, tr("连接超时（%1 ms）").arg(m_connectTimeoutMs));
    });

    socket->connectToHost(target.host, target.port);
    syncTesting(false);
}

void NodeLatencyTester::cancelAll()
{
    if (m_sessions.isEmpty())
        return;

    const QList<Session> sessions = [this]() {
        QList<Session> drained;
        drained.reserve(m_sessions.size());
        for (const Session &session : std::as_const(m_sessions))
            drained.append(session);
        m_sessions.clear();
        return drained;
    }();

    for (const Session &session : sessions) {
        session.socket->abort();
        session.socket->deleteLater();
    }
    syncTesting(true);
}

void NodeLatencyTester::finish(const QString &uri, bool ok, const QString &message)
{
    const auto it = m_sessions.find(uri);
    if (it == m_sessions.end())
        return; // 已结算或被取消

    const int latency = static_cast<int>(it->timer.elapsed());
    QTcpSocket *socket = it->socket;
    m_sessions.erase(it);

    socket->abort();
    socket->deleteLater();

    emit testFinished(uri, ok, latency, ok ? tr("连通") : message);
    syncTesting(true);
}

void NodeLatencyTester::syncTesting(bool wasTesting)
{
    if (wasTesting != testing())
        emit testingChanged();
}
