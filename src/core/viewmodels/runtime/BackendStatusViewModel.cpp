/**
 * @file BackendStatusViewModel.cpp
 * @brief BackendStatusViewModel 实现
 *
 * 状态只有一个来源（DaemonClient::connectionState），三个属性都是它的纯派生：
 * 因此不需要各自维护成员，只维护一份快照并在状态翻转时通知对应属性。
 */
#include "BackendStatusViewModel.h"

#include "daemon_service/DaemonClient.h"

#include <QCoreApplication>

namespace {

/// 状态 → 界面文案。翻译上下文沿用 BackendStatusViewModel，既有 .ts 条目无需迁移。
QString describeState(DaemonClient::ConnectionState state)
{
    switch (state) {
    case DaemonClient::ConnectionState::Connected:
        return QCoreApplication::translate("BackendStatusViewModel", "后端已连接");
    case DaemonClient::ConnectionState::Connecting:
        return QCoreApplication::translate("BackendStatusViewModel", "连接中...");
    case DaemonClient::ConnectionState::Disconnected:
        break;
    }
    return QCoreApplication::translate("BackendStatusViewModel", "后端未连接");
}

}  // namespace

BackendStatusViewModel::BackendStatusViewModel(DaemonClient *client, QObject *parent)
    : QObject(parent)
    , m_client(client)
{
    if (!m_client)
        return;

    // 初始快照：QML 首次绑定就能读到当前状态，不必等第一次状态变化
    syncFromClient();
    connect(m_client, &DaemonClient::connectionStateChanged, this, &BackendStatusViewModel::syncFromClient);
}

bool BackendStatusViewModel::connected() const
{
    return m_connected;
}

bool BackendStatusViewModel::connecting() const
{
    return m_connecting;
}

QString BackendStatusViewModel::statusText() const
{
    if (m_connected)
        return describeState(DaemonClient::ConnectionState::Connected);
    if (m_connecting)
        return describeState(DaemonClient::ConnectionState::Connecting);
    return describeState(DaemonClient::ConnectionState::Disconnected);
}

void BackendStatusViewModel::reconnect()
{
    // 已连接无需重连；连接中等待自动重连结果即可，重复发起只会打断握手
    if (!m_client || m_connected || m_connecting)
        return;

    m_client->connectToDaemon();
}

void BackendStatusViewModel::refreshTranslations()
{
    emit statusTextChanged();
}

void BackendStatusViewModel::syncFromClient()
{
    const DaemonClient::ConnectionState state =
        m_client ? m_client->connectionState() : DaemonClient::ConnectionState::Disconnected;

    const bool wasConnected = m_connected;
    const bool wasConnecting = m_connecting;
    m_connected = state == DaemonClient::ConnectionState::Connected;
    m_connecting = state == DaemonClient::ConnectionState::Connecting;

    if (m_connected != wasConnected)
        emit connectedChanged();
    if (m_connecting != wasConnecting)
        emit connectingChanged();
    // 文案由这两个布尔派生，任一翻转都要刷新
    if (m_connected != wasConnected || m_connecting != wasConnecting)
        emit statusTextChanged();
}
