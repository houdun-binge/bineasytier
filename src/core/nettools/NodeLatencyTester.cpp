/**
 * @file NodeLatencyTester.cpp
 * @brief 收藏节点 TCP 连通性测试服务实现
 */
#include "NodeLatencyTester.h"

#include <QTcpSocket>
#include <QTimer>

namespace {
// TCP 类协议前缀：拨测时统一剥掉；udp/quic 为 UDP 类，无法 TCP 拨测
constexpr const char *kTcpSchemes[] = { "tcp://", "wss://", "ws://", "wg://" };
constexpr int kConnectTimeoutMs = 3000;   // 拨测超时
constexpr quint16 kDefaultPort = 11010;   // EasyTier 默认端口（节点地址省略端口时使用）

/* 剥掉 TCP 类协议前缀，返回剩余的 host[:port] 部分 */
QString stripScheme(const QString &uri)
{
    QString trimmed = uri.trimmed();
    for (const char *scheme : kTcpSchemes) {
        if (trimmed.startsWith(QLatin1String(scheme), Qt::CaseInsensitive)) {
            trimmed = trimmed.mid(static_cast<int>(qstrlen(scheme)));
            break;
        }
    }
    return trimmed;
}

/* 从 host[:port] 中拆出主机与端口；省略端口时使用 EasyTier 默认端口。
 * 返回 false 仅当主机部分为空（无法拨测）。
 * 兼容 IPv6 字面量：[::1] 或 [::1]:11010，取 ] 之后的部分作端口。 */
bool splitHostPort(const QString &address, QString *host, quint16 *port)
{
    const QString trimmed = address.trimmed();
    if (trimmed.isEmpty())
        return false;

    int colon = trimmed.lastIndexOf(QLatin1Char(':'));
    const int bracket = trimmed.lastIndexOf(QLatin1Char(']'));
    if (bracket > 0 && colon < bracket) {
        // 纯 IPv6 字面量（无端口），如 [::1]
        *host = trimmed;
        *port = kDefaultPort;
        return true;
    }
    if (colon <= 0 || colon == trimmed.size() - 1) {
        // 无端口段或以冒号结尾：整段视为主机，使用默认端口
        *host = trimmed;
        *port = kDefaultPort;
        return true;
    }

    bool portOk = false;
    const quint16 parsed = trimmed.mid(colon + 1).toUShort(&portOk);
    if (!portOk) {
        // 端口段非法：整段视为主机（如裸 IPv6 未加方括号的容错），仍走默认端口
        *host = trimmed;
        *port = kDefaultPort;
        return true;
    }

    *host = trimmed.left(colon);
    *port = parsed;
    return !host->isEmpty();
}
}

NodeLatencyTester::NodeLatencyTester(QObject *parent)
    : QObject(parent)
{
}

NodeLatencyTester::~NodeLatencyTester()
{
    cancelAll();
}

bool NodeLatencyTester::testing() const
{
    return !m_pending.isEmpty();
}

bool NodeLatencyTester::isTestable(const QString &uri) const
{
    const QString address = stripScheme(uri);
    if (address.startsWith(QStringLiteral("udp://"), Qt::CaseInsensitive)
        || address.startsWith(QStringLiteral("quic://"), Qt::CaseInsensitive)) {
        return false;
    }
    QString host;
    quint16 port = 0;
    return splitHostPort(address, &host, &port);
}

void NodeLatencyTester::testNode(const QString &uri)
{
    const QString address = stripScheme(uri);

    // UDP 类协议不支持 TCP 拨测
    if (address.startsWith(QStringLiteral("udp://"), Qt::CaseInsensitive)
        || address.startsWith(QStringLiteral("quic://"), Qt::CaseInsensitive)) {
        emit testFinished(uri, false, 0, tr("UDP/QUIC 协议不支持 TCP 连通性测试"));
        return;
    }

    // 解析 host:port（省略端口时使用 EasyTier 默认端口 11010）
    QString host;
    quint16 port = 0;
    if (!splitHostPort(address, &host, &port)) {
        emit testFinished(uri, false, 0, tr("地址格式无效，应为 host:port"));
        return;
    }

    // 同一 URI 已在测试中则忽略重复请求
    for (const PendingTest &pending : m_pending) {
        if (pending.uri == uri)
            return;
    }

    auto *socket = new QTcpSocket(this);
    PendingTest pending;
    pending.uri = uri;
    pending.host = host;
    pending.port = port;
    pending.timer.start();
    m_pending.insert(socket, pending);
    emit testStarted(uri);
    emit testingChanged();

    // 事件驱动：connected / errorOccurred / 超时 三路收口到 finish()
    connect(socket, &QTcpSocket::connected, this, [this, socket]() {
        finish(socket, true, QString());
    });
    connect(socket, &QTcpSocket::errorOccurred, this, [this, socket](QTcpSocket::SocketError) {
        finish(socket, false, socket->errorString());
    });
    QTimer::singleShot(kConnectTimeoutMs, socket, [this, socket]() {
        if (m_pending.contains(socket))
            finish(socket, false, tr("连接超时（%1 ms）").arg(kConnectTimeoutMs));
    });
    socket->connectToHost(host, port);
}

void NodeLatencyTester::cancelAll()
{
    const auto sockets = m_pending.keys();
    for (QTcpSocket *socket : sockets) {
        m_pending.remove(socket);
        socket->abort();
        socket->deleteLater();
    }
    if (!sockets.isEmpty())
        emit testingChanged();
}

void NodeLatencyTester::finish(QTcpSocket *socket, bool ok, const QString &message)
{
    if (!m_pending.contains(socket))
        return;
    const PendingTest pending = m_pending.take(socket);
    socket->abort();
    socket->deleteLater();
    const int latency = static_cast<int>(pending.timer.elapsed());
    emit testFinished(pending.uri, ok, latency, ok ? tr("连通") : message);
    emit testingChanged();
}
