/**
 * @file SystemTrayManager.h
 * @brief 系统托盘控制器
 *
 * 职责范围：托盘图标与右键菜单、窗口显隐切换、关闭拦截、真实通知输出。
 *
 * 设计约束：
 * - 业务层不应直接依赖本类，发送通知统一走 binet::tray::info/warning/error；
 * - 状态文案与图标由 tray::describeStatus 纯函数推导，本类只负责搬运；
 * - 窗口用 QPointer 弱引用，QML 根窗口可能早于托盘管理器销毁。
 */
#pragma once

#include "config/ConfigRunState.h"
#include "daemon_service/DaemonClient.h"
#include "system_tray/TrayMessageTap.h"
#include "system_tray/TrayStatusDescriptor.h"

#include <QObject>
#include <QPointer>
#include <QSet>
#include <QSystemTrayIcon>

#include <memory>

class QAction;
class QMenu;
class QWindow;

/** @brief 应用系统托盘控制器 */
class SystemTrayManager : public QObject, public binet::tray::Tap {
    Q_OBJECT

public:
    explicit SystemTrayManager(QObject *parent = nullptr);
    ~SystemTrayManager() override;

    /** @brief 绑定主窗口；托盘菜单与关闭拦截都围绕该窗口工作 */
    void setMainWindow(QWindow *window);
    /** @brief 从托盘或启动流程显示主窗口，并同步菜单文字 */
    void showMainWindowFromTray();

    /** @brief 是否已由托盘菜单发起退出 */
    bool quitRequested() const;
    /** @brief 当前平台是否成功创建了托盘图标 */
    bool isAvailable() const;

    /** @brief 执行真实退出流程：解除窗口过滤、隐藏托盘并退出应用 */
    void quitApplication();

    /** @brief 更新 daemon 连接状态，刷新菜单与图标 */
    void setDaemonConnectionState(DaemonClient::ConnectionState state);
    /** @brief 语言切换后按新翻译重建菜单与提示文案 */
    void retranslateTray();
    /** @brief 更新单个配置的运行状态，仅 Running 计入网络连接数 */
    void setConfigRunState(const QString &instanceName, ConfigRunState state);
    /** @brief 当前 Running 配置数量 */
    int runningConfigCount() const;

    /** @brief 后端状态纯文本 */
    QString daemonStatusText() const;
    /** @brief 带颜色圆点的后端状态菜单文本 */
    QString daemonStatusMenuText() const;
    /** @brief 带颜色圆点的网络连接数菜单文本 */
    QString networkCountMenuText() const;
    /** @brief 当前应使用的托盘图标资源路径 */
    QString currentIconPath() const;
    /** @brief 收到托盘通知，转换为系统通知气泡 */
    void onTrayMessage(const TrayMessage &message) override;

signals:
    /** @brief 用户通过托盘菜单请求退出，由 AppServices 决定是否确认 */
    void quitRequestedByUser();

protected:
    /** @brief 拦截主窗口关闭事件，把右上角关闭转换为隐藏到托盘 */
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    /// 构造托盘图标与菜单；托盘不可用时只记日志，其余接口保持空操作
    void buildTray();
    /// 重算状态快照，并按快照刷新菜单文案、图标与悬停提示
    void refreshTray();
    /// 只刷新窗口开关项的文案
    void updateWindowActionText();
    /// 把菜单从托盘图标上摘下来：菜单由本类独占，图标只持有裸指针
    void detachMenu();
    void showMainWindow();
    void hideMainWindow();
    void toggleMainWindow();
    void requestQuit();

    /// 托盘消息级别到系统通知图标的映射
    static QSystemTrayIcon::MessageIcon toQtMessageIcon(TrayMessageLevel level);

    QPointer<QWindow> m_mainWindow;          ///< QML 根窗口弱引用，销毁后自动置空
    std::unique_ptr<QMenu> m_menu;           ///< 托盘右键菜单（无父对象，由本类独占）
    QSystemTrayIcon *m_trayIcon = nullptr;   ///< 系统托盘图标，父对象为 this
    QAction *m_daemonStatusAction = nullptr; ///< 只读项：后端状态
    QAction *m_networkCountAction = nullptr; ///< 只读项：运行中网络数
    QAction *m_toggleWindowAction = nullptr; ///< 开启/关闭程序页面
    QAction *m_quitAction = nullptr;         ///< 退出程序
    QSet<QString> m_runningInstances;        ///< 处于 Running 的配置实例名
    DaemonClient::ConnectionState m_daemonState = DaemonClient::ConnectionState::Disconnected;
    bool m_quitRequested = false; ///< 是否由托盘菜单请求真正退出

    /// 当前状态的展示数据快照：菜单文案与对外的四个 getter 读同一份，
    /// 避免各自调用 describeStatus 得出不一致的文案
    binet::tray::StatusDescriptor m_status;

    /// 订阅作用域：声明在最后，析构时最先执行，保证先退订再拆托盘对象
    binet::tray::Scope m_tapScope;
};
