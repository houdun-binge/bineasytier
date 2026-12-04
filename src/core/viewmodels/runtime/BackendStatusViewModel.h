/**
 * @file BackendStatusViewModel.h
 * @brief 后端守护进程连接状态 ViewModel
 *
 * 把 DaemonClient 的连接状态翻译成 QML 能直接绑定的三样东西：
 * connected / connecting / statusText。三者都由同一个状态快照派生，
 * 状态没变就不发信号，避免 QML 绑定被无意义地重算。
 */
#pragma once

#include <QObject>
#include <QString>

class DaemonClient;

/**
 * @brief 后端连接状态 ViewModel
 */
class BackendStatusViewModel : public QObject
{
    Q_OBJECT
    /// 是否已连接到后端守护进程
    Q_PROPERTY(bool connected READ connected NOTIFY connectedChanged FINAL)
    /// 是否正在连接后端守护进程
    Q_PROPERTY(bool connecting READ connecting NOTIFY connectingChanged FINAL)
    /// 连接状态文本（"后端已连接" / "连接中..." / "后端未连接"）
    Q_PROPERTY(QString statusText READ statusText NOTIFY statusTextChanged FINAL)

public:
    /**
     * @brief 构造后端状态 ViewModel
     * @param client 守护进程客户端（非所有权）
     * @param parent 父 QObject
     */
    explicit BackendStatusViewModel(DaemonClient *client, QObject *parent = nullptr);

    bool connected() const;
    bool connecting() const;
    /// 当前连接状态的本地化文本
    QString statusText() const;

    /// 手动触发一次重连（断连时状态栏"重新连接"按钮调用）
    Q_INVOKABLE void reconnect();

    /// 语言切换后重发 statusTextChanged，让 QML 重读翻译后的文本
    void refreshTranslations();

signals:
    void connectedChanged();
    void connectingChanged();
    void statusTextChanged();

private:
    /// 从客户端读取状态并只广播真正变化的派生属性
    void syncFromClient();

    DaemonClient *m_client = nullptr; ///< 守护进程客户端（非所有权）
    bool m_connected = false;         ///< 已连接快照
    bool m_connecting = false;        ///< 连接中快照
};
