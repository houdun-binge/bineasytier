/**
 * @file MessagePrompt.h
 * @brief 启动与退出阶段的桌面提示框
 *
 * 这类提示都出现在 QML 界面之外：daemon 服务缺失时窗口还没起来、托盘退出时
 * 窗口可能已隐藏。它们不能用 QML 弹窗（那时没有可用的 Overlay），只能用
 * QWidget 的模态框，因此单独收在平台层，装配层只描述「要说什么」。
 *
 * 文案与按钮排布都留在本文件——组装 AppServices 时不必再关心
 * 「勾选框放哪、哪个按钮是默认项」这类细节。
 */
#pragma once

#include <QString>

namespace bineasytier::platform {

/// 阻断式错误提示：标题 + 正文，只有一个「关闭」
void showCritical(const QString &title, const QString &text);

/// 阻断式信息提示：标题 + 正文，只有一个「确定」
void showInformation(const QString &title, const QString &text);

/// 阻断式警告提示：标题 + 正文，只有一个「确定」
void showWarning(const QString &title, const QString &text);

/**
 * @brief 二选一确认框
 * @param defaultYes 默认按钮是否为「是」（回车直接确认的危险动作应传 false）
 * @return 用户是否点了「是」
 */
bool askConfirm(const QString &title, const QString &text, bool defaultYes);

/// 退出确认的结果
struct ExitChoice {
    bool confirmed = false;     ///< 是否确认退出
    bool dontShowAgain = false; ///< 是否勾选了「不再显示此提示」
};

/**
 * @brief 托盘退出的二次确认
 *
 * 正文要说明「退出前端不会结束后端 VPN」，否则用户会以为断开是副作用。
 */
ExitChoice askExitConfirmation();

}  // namespace bineasytier::platform
