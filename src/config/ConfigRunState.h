/**
 * @file ConfigRunState.h
 * @brief 配置实例的运行状态。
 *
 * 这是界面层使用的状态，粒度比 VpnController 内部的状态机粗：
 * 内部区分"等待 daemon 应答"等细节，界面只需要知道按钮该亮哪个。
 *
 * 数值会经信号传到 QML（按 int 传输），因此顺序不可改动 —— 改了就
 * 意味着托盘菜单与列表里的状态图标会错位。
 */
#pragma once

#include <QMetaType>
#include <QString>

enum class ConfigRunState {
    Stopped = 0,
    Starting = 1,
    Running = 2,
    Stopping = 3,
    Error = 4,
};

/** @brief 启动中或停止中：此时不接受新的启停指令。 */
constexpr bool configRunStateIsBusy(ConfigRunState state)
{
    return state == ConfigRunState::Starting || state == ConfigRunState::Stopping;
}

/** @brief 已停止或出错：只有这两种状态允许删除配置。 */
constexpr bool configRunStateCanDelete(ConfigRunState state)
{
    return state == ConfigRunState::Stopped || state == ConfigRunState::Error;
}

/** @brief 实例当前正在运行。 */
constexpr bool configRunStateIsRunning(ConfigRunState state)
{
    return state == ConfigRunState::Running;
}

/** @brief 状态的中文短标签，用于列表与托盘的提示文案。 */
inline QString configRunStateLabel(ConfigRunState state)
{
    switch (state) {
    case ConfigRunState::Stopped:
        return QStringLiteral("已停止");
    case ConfigRunState::Starting:
        return QStringLiteral("启动中");
    case ConfigRunState::Running:
        return QStringLiteral("运行中");
    case ConfigRunState::Stopping:
        return QStringLiteral("停止中");
    case ConfigRunState::Error:
        return QStringLiteral("异常");
    }
    return QStringLiteral("已停止");
}

/** @brief 把信号里传来的整数还原为状态，越界值按 Stopped 处理。 */
constexpr ConfigRunState configRunStateFromInt(int raw)
{
    switch (raw) {
    case 1:
        return ConfigRunState::Starting;
    case 2:
        return ConfigRunState::Running;
    case 3:
        return ConfigRunState::Stopping;
    case 4:
        return ConfigRunState::Error;
    default:
        return ConfigRunState::Stopped;
    }
}

Q_DECLARE_METATYPE(ConfigRunState)
