/**
 * @file AppLaunchManager.cpp
 * @brief 应用启动管理工具实现
 */
#include "AppLaunchManager.h"

#include <QLocalServer>
#include <QLocalSocket>

namespace {
/// 前端单实例 socket 名：同一用户会话内固定，跨平台由 QLocalServer 适配
constexpr char kSingleInstanceServerName[] = "cn.bineasytier.bineasytier.sock";
/// 自启动入口参数，精确匹配以免 --autostarted 之类的相似参数误判
constexpr char kAutoStartArgument[] = "--autostart";
} // namespace

AppLaunchManager::AppLaunchManager(QObject *parent)
    : QObject(parent)
    , m_singleInstanceServer(new QLocalServer(this))
{
    connect(m_singleInstanceServer, &QLocalServer::newConnection,
            this, &AppLaunchManager::drainPendingActivations);
}

AppLaunchManager::~AppLaunchManager()
{
    stopListening();
}

bool AppLaunchManager::isAutoStartLaunch(const QStringList &arguments)
{
    return arguments.contains(QString::fromLatin1(kAutoStartArgument));
}

QString AppLaunchManager::singleInstanceServerName()
{
    return QString::fromLatin1(kSingleInstanceServerName);
}

bool AppLaunchManager::tryConnectToExistingInstance(const QString &serverName, int timeoutMs)
{
    QLocalSocket socket;
    socket.connectToServer(serverName);
    return socket.waitForConnected(timeoutMs);
}

bool AppLaunchManager::listenForSingleInstance(const QString &serverName)
{
    if (m_singleInstanceServer->isListening())
        m_singleInstanceServer->close();

    m_singleInstanceServerName = serverName;
    if (m_singleInstanceServer->listen(serverName))
        return true;

    // 上次异常退出可能留下 socket 文件导致 listen 失败：清掉后重试一次
    QLocalServer::removeServer(serverName);
    return m_singleInstanceServer->listen(serverName);
}

bool AppLaunchManager::isSingleInstanceListening() const
{
    return m_singleInstanceServer->isListening();
}

void AppLaunchManager::stopListening()
{
    if (m_singleInstanceServer->isListening())
        m_singleInstanceServer->close();
    if (!m_singleInstanceServerName.isEmpty())
        QLocalServer::removeServer(m_singleInstanceServerName);
}

void AppLaunchManager::drainPendingActivations()
{
    // 新实例只用于唤起首实例，连接本身不带载荷：一律断开并释放
    while (QLocalSocket *socket = m_singleInstanceServer->nextPendingConnection()) {
        socket->disconnectFromServer();
        socket->deleteLater();
    }

    emit activationRequested();
}
