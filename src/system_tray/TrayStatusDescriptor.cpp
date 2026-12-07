/**
 * @file TrayStatusDescriptor.cpp
 * @brief 托盘展示状态的纯计算实现
 *
 * 文案统一走 QCoreApplication::translate("SystemTrayManager", ...)：上下文名与
 * 原先 SystemTrayManager::tr 完全一致，既有翻译条目无需迁移，source 字符串也
 * 保持逐字不变（含颜色圆点），否则英文界面会回退到中文。
 */
#include "system_tray/TrayStatusDescriptor.h"

#include <QCoreApplication>

namespace bineasytier::tray {
namespace {

QString text(const char *source)
{
    return QCoreApplication::translate("SystemTrayManager", source);
}

constexpr char kIconRed[] = ":/icons/bineasytier-red.png";     ///< 后端未连接
constexpr char kIconGreen[] = ":/icons/bineasytier-green.png"; ///< 有网络在运行
constexpr char kIconDefault[] = ":/icons/bineasytier.png";     ///< 后端正常但无运行网络

/// 后端状态纯文本
QString daemonStateText(DaemonClient::ConnectionState state)
{
    switch (state) {
    case DaemonClient::ConnectionState::Connected:
        return text("已连接");
    case DaemonClient::ConnectionState::Connecting:
        return text("连接中");
    case DaemonClient::ConnectionState::Disconnected:
        return text("未连接");
    }
    return text("未连接");
}

/// 带颜色圆点的后端状态菜单项；三种状态各有独立 source 字符串以复用既有翻译
QString daemonMenuText(DaemonClient::ConnectionState state, const QString &stateText)
{
    switch (state) {
    case DaemonClient::ConnectionState::Connected:
        return text("🟢 后端状态：%1").arg(stateText);
    case DaemonClient::ConnectionState::Connecting:
        return text("🟠 后端状态：%1").arg(stateText);
    case DaemonClient::ConnectionState::Disconnected:
        return text("🔴 后端状态：%1").arg(stateText);
    }
    return text("🔴 后端状态：%1").arg(stateText);
}

} // namespace

QString resolveIconPath(DaemonClient::ConnectionState state, int runningCount)
{
    // 后端断开时本地运行状态不可信，直接以红色示警，避免误报「一切正常」
    if (state != DaemonClient::ConnectionState::Connected)
        return QLatin1String(kIconRed);
    if (runningCount > 0)
        return QLatin1String(kIconGreen);
    return QLatin1String(kIconDefault);
}

StatusDescriptor describeStatus(DaemonClient::ConnectionState state, int runningCount)
{
    StatusDescriptor descriptor;
    descriptor.daemonText = daemonStateText(state);
    descriptor.daemonMenuText = daemonMenuText(state, descriptor.daemonText);

    // 有网络在跑才用绿色圆点；否则用橙色表示「已连接但没有网络」
    const QString networkDot = runningCount > 0 ? QStringLiteral("🟢") : QStringLiteral("🟠");
    descriptor.networkMenuText = text("%1 网络连接：%2 个").arg(networkDot).arg(runningCount);

    // 悬停提示沿用未翻译的固定格式，与历史行为一致
    descriptor.toolTip = QStringLiteral("BinEasyTier\n后端状态：%1\n网络连接：%2 个")
                             .arg(descriptor.daemonText)
                             .arg(runningCount);

    descriptor.iconPath = resolveIconPath(state, runningCount);
    return descriptor;
}

} // namespace bineasytier::tray
