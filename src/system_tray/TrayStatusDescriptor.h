/**
 * @file TrayStatusDescriptor.h
 * @brief 托盘展示状态的纯计算
 *
 * 托盘图标、菜单文案、悬停提示都是从「daemon 连接状态 + Running 网络数」推导
 * 出来的纯函数结果。把它们从 SystemTrayManager 里拆出来，既能单独断言，
 * 也避免管理器里出现大量只读 getter 的重复判断。
 */
#pragma once

#include "daemon_service/DaemonClient.h"

#include <QString>

namespace bineasytier::tray {

/// 一次刷新的全部派生展示数据
struct StatusDescriptor {
    QString daemonText;      ///< 后端状态纯文本，例如「未连接」
    QString daemonMenuText;  ///< 带颜色圆点的后端状态菜单项
    QString networkMenuText; ///< 带颜色圆点的网络连接数菜单项
    QString toolTip;         ///< 托盘悬停提示
    QString iconPath;        ///< 托盘图标资源路径
};

/**
 * @brief 计算托盘展示数据
 * @param state daemon 连接状态
 * @param runningCount 处于 Running 的配置数量
 */
StatusDescriptor describeStatus(DaemonClient::ConnectionState state, int runningCount);

/// 仅取图标路径；供需要频繁刷新的场景避免整体拷贝
QString resolveIconPath(DaemonClient::ConnectionState state, int runningCount);

} // namespace bineasytier::tray
