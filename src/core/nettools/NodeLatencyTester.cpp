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
constexpr quint16 kDefaultPort = 11010;   // EasyTier 默认端口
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
    QString trimmed = uri.trimmed();
    for (const char *scheme : kTcpSchemes) {
        if (trimmed.startsWith(QLatin1String(scheme), Qt::CaseInsensitive)) {
            trimmed = trimmed.mid(static_cast<int>(qstrlen(scheme)));
            break;
        }
    }
    if (trimmed.startsWith(QStringLiteral("udp://"), Qt::CaseInsensitive)
        || trimmed.startsWith(QStringLiteral("quic://"), Qt::CaseInsensitive)) {
        return false;
    }
    const int colon = trimmed.lastIndexOf(QLatin1Char(':'));
    if (colon <= 0 || colon == trimmed.size() - 1)
        return false;
    const QString host = trimmed.left(colon);
    bool portOk = false;
    trimmed.mid(colon + 1).toUShort(&portOk);
    return portOk && !host.isEmpty();
}

void NodeLatencyTester::testNode(const QString &uri)
{
    // 去协议前缀
    QString trimmed = uri.trimmed();
    for (const char *scheme : kTcpSchemes) {
        if (trimmed.startsWith(QLatin1String(scheme), Qt::CaseInsensitive)) {
            trimmed = trimmed.mid(static_cast<int>(qstrlen(scheme)));
            break;
        }
    }

    // UDP 类协议不支持 TCP 拨测
    if (trimmed.startsWith(QStringLiteral("udp://"), Qt::CaseInsensitive)
        || trimmed.startsWith(QStringLiteral("quic://"), Qt::CaseInsensitive)) {
        emit testFinished(uri, false, 0, tr("UDP/QUIC 协议不支持 TCP 连通性测试"));
        return;
    }

    // 解析 host:port（无端口时用 EasyTier 默认端口）
    const int colon = trimmed.lastIndexOf(QLatin1Char(':'));
    if (colon <= 0 || colon == trimmed.size() - 1) {
        emit testFinished(uri, false, 0, tr("地址格式无效，应为 host:port"));
        return;
    }
    const QString host = trimmed.left(colon);
    bool portOk = false;
    const quint16 port = trimmed.mid(colon + 1).toUShort(&portOk);
    if (!portOk) {
        emit testFinished(uri, false, 0, tr("端口无效"));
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
