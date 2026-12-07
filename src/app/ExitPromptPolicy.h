/**
 * @file ExitPromptPolicy.h
 * @brief 托盘退出请求的提示策略
 *
 * 决策链：设置未开启提示 → 直接放行；否则依次尝试
 * 注入的提示函数（测试可替换）与平台退出确认弹窗。
 * 「不再显示」勾选会回写到设置存储。
 */
#pragma once

#include <functional>

class SettingsViewModel;

namespace bineasytier::app {

/** @brief 退出提示弹窗返回结果 */
struct ExitPromptResult {
    bool confirmed = false;     ///< 用户是否点击了退出
    bool dontShowAgain = false; ///< 是否勾选了"不再显示此提示"
};

/** @brief 退出提示处理函数类型，可替换用于测试 */
using ExitPromptHandler = std::function<ExitPromptResult()>;

/** @brief 退出提示策略（无 QObject 依赖，可独立测试） */
class ExitPromptPolicy {
public:
    /** @brief 注入提示函数；未注入时使用平台退出确认弹窗 */
    void setHandler(ExitPromptHandler handler);

    /**
     * @brief 处理一次退出请求
     * @param settings 设置 ViewModel（为空或未开启提示时直接放行）
     * @return true 表示允许退出，false 表示用户留在应用
     */
    bool confirmQuit(SettingsViewModel *settings);

private:
    /// handler 优先，缺省落到平台弹窗
    ExitPromptResult showPrompt();

    ExitPromptHandler m_handler;
};

} // namespace bineasytier::app
