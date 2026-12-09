/**
 * @file MessagePrompt_win.cpp
 * @brief Windows 下的阻断式提示框：TaskDialog（失败回落 MessageBoxW）
 *
 * 动机：原实现基于 QMessageBox/QCheckBox，仅这几处提示就依赖 Qt Widgets。
 * 改用 comctl32 的 TaskDialogIndirect：
 * - 原生的「关闭 / 是 / 否」结构一致，按钮文案可自定义中文；
 * - 「不再显示此提示」勾选框直接对应 TaskDialog 的 verification 机制；
 * - 不引入任何 Qt 界面模块。
 *
 * 注意：TaskDialogIndirect 需要进程启用 comctl32 v6 激活上下文，清单见
 * assets/win/app.manifest，随 exe 资源编译；未生效时统一回落 MessageBoxW，
 * 功能不丢失（只是缺少勾选框，此时按「不记住选择」处理）。
 */
#include "platform/MessagePrompt.h"

#include "platform/WinTaskDialogApi.h"

#include <QString>

#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif
#include <windows.h>
#include <commctrl.h>

namespace bineasytier::platform {

using win32::showTaskDialog;
using win32::taskDialogAvailable;

namespace {

constexpr int kButtonYes = 100;
constexpr int kButtonNo = 101;

/// 让 TaskDialog 以主窗口为父，避免弹在任务栏之外
HWND activeWindow()
{
    return GetActiveWindow();
}

/// TaskDialog 不可用时的回落：按钮文案由系统本地化，语义与 TaskDialog 分支一致
int fallbackMessageBox(UINT flags, const QString &title, const QString &text)
{
    return MessageBoxW(activeWindow(), reinterpret_cast<LPCWSTR>(text.utf16()),
                       reinterpret_cast<LPCWSTR>(title.utf16()), flags | MB_SETFOREGROUND);
}

} // namespace

void showCritical(const QString &title, const QString &text)
{
    if (!taskDialogAvailable()) {
        fallbackMessageBox(MB_OK | MB_ICONERROR, title, text);
        return;
    }

    TASKDIALOGCONFIG config = {};
    config.cbSize = sizeof(TASKDIALOGCONFIG);
    config.hwndParent = activeWindow();
    config.dwFlags = TDF_ALLOW_DIALOG_CANCELLATION;
    config.pszWindowTitle = L"BinEasyTier";
    config.pszMainIcon = TD_ERROR_ICON;
    config.pszMainInstruction = reinterpret_cast<LPCWSTR>(title.utf16());
    config.pszContent = reinterpret_cast<LPCWSTR>(text.utf16());

    TASKDIALOG_BUTTON buttons[] = {
        {IDOK, L"关闭"},
    };
    config.pButtons = buttons;
    config.cButtons = ARRAYSIZE(buttons);
    config.dwCommonButtons = 0;

    int pressed = IDOK;
    showTaskDialog(&config, &pressed, nullptr, nullptr);
}

bool askConfirm(const QString &title, const QString &text, bool defaultYes)
{
    if (!taskDialogAvailable()) {
        const int answer = fallbackMessageBox(MB_YESNO | MB_ICONQUESTION
                                                 | (defaultYes ? MB_DEFBUTTON1 : MB_DEFBUTTON2),
                                             title, text);
        return answer == IDYES;
    }

    TASKDIALOGCONFIG config = {};
    config.cbSize = sizeof(TASKDIALOGCONFIG);
    config.hwndParent = activeWindow();
    config.dwFlags = TDF_ALLOW_DIALOG_CANCELLATION | TDF_USE_COMMAND_LINKS;
    config.pszWindowTitle = L"BinEasyTier";
    config.pszMainIcon = TD_INFORMATION_ICON;
    config.pszMainInstruction = reinterpret_cast<LPCWSTR>(title.utf16());
    config.pszContent = reinterpret_cast<LPCWSTR>(text.utf16());

    TASKDIALOG_BUTTON buttons[] = {
        {kButtonYes, L"是"},
        {kButtonNo, L"否"},
    };
    config.pButtons = buttons;
    config.cButtons = ARRAYSIZE(buttons);
    config.nDefaultButton = defaultYes ? kButtonYes : kButtonNo;

    int pressed = defaultYes ? kButtonYes : kButtonNo;
    showTaskDialog(&config, &pressed, nullptr, nullptr);
    return pressed == kButtonYes;
}

ExitChoice askExitConfirmation()
{
    const QString title = QStringLiteral("退出前端程序");
    const QString text = QStringLiteral("退出 BinEasyTier 前端程序不会结束正在运行的后端 VPN 实例。\n"
                                        "如需断开 VPN，请先在网络页面手动点击「停止」按钮。");

    if (!taskDialogAvailable()) {
        const int answer = fallbackMessageBox(MB_OKCANCEL | MB_ICONINFORMATION | MB_DEFBUTTON2,
                                             title, text);
        // 无勾选框时按「每次都要确认」处理，避免误记用户意图
        return ExitChoice{answer == IDOK, false};
    }

    TASKDIALOGCONFIG config = {};
    config.cbSize = sizeof(TASKDIALOGCONFIG);
    config.hwndParent = activeWindow();
    config.dwFlags = TDF_ALLOW_DIALOG_CANCELLATION;
    config.pszWindowTitle = L"BinEasyTier";
    config.pszMainIcon = TD_INFORMATION_ICON;
    config.pszMainInstruction = reinterpret_cast<LPCWSTR>(title.utf16());
    config.pszContent = reinterpret_cast<LPCWSTR>(text.utf16());
    config.pszVerificationText = L"不再显示此提示";

    TASKDIALOG_BUTTON buttons[] = {
        {IDOK, L"退出程序"},
        {IDCANCEL, L"取消"},
    };
    config.pButtons = buttons;
    config.cButtons = ARRAYSIZE(buttons);
    // 退出是破坏性动作：默认落在「取消」上，避免回车误退
    config.nDefaultButton = IDCANCEL;

    int pressed = IDCANCEL;
    BOOL verificationChecked = FALSE;
    showTaskDialog(&config, &pressed, nullptr, &verificationChecked);

    const bool confirmed = pressed == IDOK;
    return ExitChoice{confirmed, confirmed && verificationChecked != FALSE};
}

void showInformation(const QString &title, const QString &text)
{
    if (!taskDialogAvailable()) {
        fallbackMessageBox(MB_OK | MB_ICONINFORMATION, title, text);
        return;
    }

    TASKDIALOGCONFIG config = {};
    config.cbSize = sizeof(TASKDIALOGCONFIG);
    config.hwndParent = activeWindow();
    config.dwFlags = TDF_ALLOW_DIALOG_CANCELLATION;
    config.pszWindowTitle = L"BinEasyTier";
    config.pszMainIcon = TD_INFORMATION_ICON;
    config.pszMainInstruction = reinterpret_cast<LPCWSTR>(title.utf16());
    config.pszContent = reinterpret_cast<LPCWSTR>(text.utf16());
    config.dwCommonButtons = TDCBF_OK_BUTTON;

    int pressed = IDOK;
    showTaskDialog(&config, &pressed, nullptr, nullptr);
}

void showWarning(const QString &title, const QString &text)
{
    if (!taskDialogAvailable()) {
        fallbackMessageBox(MB_OK | MB_ICONWARNING, title, text);
        return;
    }

    TASKDIALOGCONFIG config = {};
    config.cbSize = sizeof(TASKDIALOGCONFIG);
    config.hwndParent = activeWindow();
    config.dwFlags = TDF_ALLOW_DIALOG_CANCELLATION;
    config.pszWindowTitle = L"BinEasyTier";
    config.pszMainIcon = TD_WARNING_ICON;
    config.pszMainInstruction = reinterpret_cast<LPCWSTR>(title.utf16());
    config.pszContent = reinterpret_cast<LPCWSTR>(text.utf16());
    config.dwCommonButtons = TDCBF_OK_BUTTON;

    int pressed = IDOK;
    showTaskDialog(&config, &pressed, nullptr, nullptr);
}

} // namespace bineasytier::platform
