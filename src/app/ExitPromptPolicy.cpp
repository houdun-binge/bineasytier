/**
 * @file ExitPromptPolicy.cpp
 * @brief 托盘退出请求的提示策略实现
 */
#include "ExitPromptPolicy.h"

#include "core/viewmodels/SettingsViewModel.h"
#include "platform/MessagePrompt.h"

namespace bineasytier::app {

void ExitPromptPolicy::setHandler(ExitPromptHandler handler)
{
    m_handler = std::move(handler);
}

bool ExitPromptPolicy::confirmQuit(SettingsViewModel *settings)
{
    // 设置不可用或未开启提示：不询问，直接退出
    if (!settings || !settings->showExitPrompt())
        return true;

    const ExitPromptResult result = showPrompt();
    if (!result.confirmed)
        return false;

    if (result.dontShowAgain)
        settings->setShowExitPrompt(false);
    return true;
}

ExitPromptResult ExitPromptPolicy::showPrompt()
{
    if (m_handler)
        return m_handler();

    const auto choice = bineasytier::platform::askExitConfirmation();
    return ExitPromptResult{choice.confirmed, choice.dontShowAgain};
}

} // namespace bineasytier::app
