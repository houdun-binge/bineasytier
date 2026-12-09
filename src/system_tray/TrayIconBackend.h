/**
 * @file TrayIconBackend.h
 * @brief 托盘图标后端抽象：Win32 原生实现与 Qt 实现共享同一最小接口
 *
 * 抽象动机：Qt 的 QSystemTrayIcon 位于 Qt Widgets，仅为一个托盘图标就拖进
 * 7.5 MB 的 Qt6Widgets.dll + styles 插件。Windows 下改用 Shell_NotifyIcon
 * 直连（shell32 系统 DLL，无额外体积），Linux/其它平台继续走 QSystemTrayIcon。
 *
 * 约束：
 * - 本接口只表达「图标 + 悬停提示 + 原生菜单 + 通知气泡」，不含任何业务判断；
 * - 菜单内容以 TrayMenuItem 列表下发，由后端负责渲染成平台原生菜单，
 *   业务侧不再持有 QMenu/QAction；
 * - 命令编号用 TrayCommand 常量，跨后端一致。
 */
#pragma once

#include <QList>
#include <QObject>
#include <QString>

#include "system_tray/TrayMessageTypes.h"

namespace bineasytier::tray {

/// 菜单项：Info 为只读信息行（灰显不可点），Action 为可点击命令
struct TrayMenuItem {
    enum class Kind {
        Info,
        Separator,
        Action,
    };

    Kind kind = Kind::Info;
    QString text;
    int command = 0; ///< Kind::Action 时有效，取值见 TrayCommand
};

/// 菜单命令编号（后端与 TrayMenuController 共用，不要随意改号）
enum TrayCommand : int {
    CommandToggleWindow = 1, ///< 开启/关闭程序页面
    CommandQuit = 2,         ///< 退出程序
};

/**
 * @brief 托盘图标后端
 *
 * 创建前先调 isSystemTrayAvailable()：不可用时 create() 仍返回对象，但
 * show() 为空操作，调用方据此把托盘功能整体降级。
 */
class TrayIconBackend : public QObject {
    Q_OBJECT

public:
    explicit TrayIconBackend(QObject *parent = nullptr);
    ~TrayIconBackend() override;

    /// 当前桌面会话是否提供托盘区
    static bool isSystemTrayAvailable();

    /// 按平台创建后端；Windows 走 Shell_NotifyIcon，其余平台走 QSystemTrayIcon
    static TrayIconBackend *create(QObject *parent = nullptr);

    virtual void setIconPath(const QString &path) = 0;
    virtual void setToolTip(const QString &text) = 0;
    virtual void setMenuItems(const QList<TrayMenuItem> &items) = 0;
    virtual void show() = 0;
    virtual void hide() = 0;
    virtual bool isVisible() const = 0;

    /// 通知气泡：level 决定图标，durationMs <= 0 时用系统默认时长
    virtual void showMessage(TrayMessageLevel level, const QString &title,
                             const QString &body, int durationMs) = 0;

signals:
    /// 单击或双击：调用方通常据此恢复主窗口
    void activated();
    /// 菜单项被点击，参数为 TrayCommand
    void commandTriggered(int command);
};

} // namespace bineasytier::tray
