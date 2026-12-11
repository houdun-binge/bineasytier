/**
 * @file UpdatePromptDialog_win.cpp
 * @brief Windows 版新版本提示：comctl32 TaskDialog
 *
 * 动机：原实现用 QDialog + QTextBrowser 渲染 Markdown 更新日志，连带引入
 * Qt Widgets（7.5 MB）。Windows 版本改用 TaskDialog：
 * - 三个自定义按钮（下载并安装 / 发布页 / 稍后）文案与顺序保持一致；
 * - 更新日志在 TaskDialog 里只能纯文本，故把 Markdown 降级为等价纯文本
 *   （标题、列表、链接地址均保留可读性），不做富文本渲染；
 * - TaskDialog 不可用（清单未生效）时回落 MessageBoxW 二选一，语义不丢。
 */
#include "UpdatePromptDialog.h"

#include "platform/WinTaskDialogApi.h"

#include <QCoreApplication>
#include <QRegularExpression>
#include <QStringList>

#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif
#include <windows.h>
#include <commctrl.h>

namespace {

constexpr int kButtonDownload = 100;
constexpr int kButtonOpenPage = 101;
constexpr int kButtonLater = 102;

using namespace bineasytier::update;

/// 翻译辅助：上下文固定，与 Qt 版一致，lupdate 仍能提取
QString trText(const char *source)
{
    return QCoreApplication::translate("UpdatePromptDialog", source);
}

/// 字节数的人类可读表示（MB 保留一位小数）
QString humanSize(qint64 bytes)
{
    if (bytes <= 0)
        return QString();
    const double mb = static_cast<double>(bytes) / (1024.0 * 1024.0);
    return QStringLiteral("%1 MB").arg(mb, 0, 'f', 1);
}

/**
 * @brief Markdown → 纯文本
 *
 * TaskDialog 不支持富文本，做最小可读化：去掉强调标记、标题井号，
 * 列表符号换全角圆点，链接保留「文字 (地址)」。表格分隔行直接丢弃。
 */
QString markdownToPlain(const QString &markdown)
{
    QStringList lines;
    const QStringList rawLines = markdown.split(QLatin1Char('\n'));
    for (const QString &raw : rawLines) {
        QString line = raw;

        // 表格分隔行（|---|---|）对纯文本无意义
        if (QRegularExpression(QStringLiteral("^\\s*\\|?[\\s:-]*\\|[\\s:|-]*$")).match(line).hasMatch())
            continue;

        line.replace(QRegularExpression(QStringLiteral("^\\s{0,3}#{1,6}\\s*")), QString());
        line.replace(QRegularExpression(QStringLiteral("\\*\\*(.+?)\\*\\*")), QStringLiteral("\\1"));
        line.replace(QRegularExpression(QStringLiteral("__(.+?)__")), QStringLiteral("\\1"));
        line.replace(QRegularExpression(QStringLiteral("`([^`]*)`")), QStringLiteral("\\1"));
        line.replace(QRegularExpression(QStringLiteral("!?\\[([^\\]]*)\\]\\(([^)]+)\\)")),
                     QStringLiteral("\\1 (\\2)"));
        line.replace(QRegularExpression(QStringLiteral("^\\s*[-*+]\\s+")), QStringLiteral("• "));
        line.replace(QLatin1Char('|'), QLatin1Char(' '));

        lines.append(line);
    }

    // 压缩连续空行，避免对话框留白过多
    QString result;
    bool previousBlank = false;
    for (const QString &line : lines) {
        const bool blank = line.trimmed().isEmpty();
        if (blank && previousBlank)
            continue;
        if (!result.isEmpty())
            result.append(QLatin1Char('\n'));
        result.append(line);
        previousBlank = blank;
    }
    return result.trimmed();
}

} // namespace

namespace bineasytier::update {

UpdatePromptDialog::Choice UpdatePromptDialog::prompt(const UpdateInfo &info)
{
    const QString title = trText("发现新版本");
    const QString instruction = trText("发现 BinEasyTier 新版本：%1").arg(info.latestVersion);

    QString sizeHint;
    for (const UpdateAsset &asset : info.assets) {
        if (asset.url == info.downloadUrl && asset.size > 0) {
            sizeHint = humanSize(asset.size);
            break;
        }
    }
    const QString sourceLine =
        sizeHint.isEmpty() ? trText("更新来源：Gitee 仓库")
                           : trText("更新来源：Gitee 仓库 · 安装包约 %1").arg(sizeHint);

    const bool canDownload = !info.downloadUrl.isEmpty() && info.downloadUrl != info.releaseUrl;
    const QString downloadLabel = canDownload ? trText("下载并安装") : trText("前往下载");
    const QString laterLabel = trText("稍后");
    const QString pageLabel = trText("发布页");

    QString content;
    content.append(sourceLine);
    if (!info.title.isEmpty()) {
        content.append(QLatin1Char('\n'));
        content.append(info.title);
    }
    content.append(QStringLiteral("\n\n"));
    content.append(info.body.isEmpty() ? trText("暂无更新日志。") : markdownToPlain(info.body));

    const std::wstring titleW = title.toStdWString();
    const std::wstring instructionW = instruction.toStdWString();
    const std::wstring contentW = content.toStdWString();

    if (!bineasytier::platform::win32::taskDialogAvailable()) {
        const QString plain = instruction + QStringLiteral("\n\n") + content;
        const int answer = MessageBoxW(GetActiveWindow(),
                                       reinterpret_cast<LPCWSTR>(plain.utf16()),
                                       reinterpret_cast<LPCWSTR>(title.utf16()),
                                       MB_YESNO | MB_ICONINFORMATION | MB_DEFBUTTON1
                                           | MB_SETFOREGROUND);
        return answer == IDYES ? (canDownload ? Choice::Download : Choice::OpenPage)
                               : Choice::Later;
    }

    TASKDIALOGCONFIG config = {};
    config.cbSize = sizeof(TASKDIALOGCONFIG);
    config.hwndParent = GetActiveWindow();
    config.dwFlags = TDF_ALLOW_DIALOG_CANCELLATION | TDF_EXPANDED_BY_DEFAULT;
    config.pszWindowTitle = titleW.c_str();
    config.pszMainIcon = TD_INFORMATION_ICON;
    config.pszMainInstruction = instructionW.c_str();
    config.pszContent = contentW.c_str();

    TASKDIALOG_BUTTON buttons[3] = {};
    int buttonCount = 0;

    // 自定义按钮文案需在 TaskDialogIndirect 调用期间保持有效，这里单独持有
    std::wstring downloadLabelW = downloadLabel.toStdWString();
    std::wstring pageLabelW = pageLabel.toStdWString();
    std::wstring laterLabelW = laterLabel.toStdWString();

    buttons[buttonCount++] = {kButtonDownload, downloadLabelW.c_str()};
    if (canDownload) {
        buttons[buttonCount] = {kButtonOpenPage, pageLabelW.c_str()};
        ++buttonCount;
    }
    buttons[buttonCount] = {kButtonLater, laterLabelW.c_str()};
    ++buttonCount;

    config.pButtons = buttons;
    config.cButtons = static_cast<UINT>(buttonCount);
    config.nDefaultButton = kButtonDownload;

    int pressed = kButtonLater;
    bineasytier::platform::win32::showTaskDialog(&config, &pressed, nullptr, nullptr);

    if (pressed == kButtonDownload)
        return canDownload ? Choice::Download : Choice::OpenPage;
    if (pressed == kButtonOpenPage)
        return Choice::OpenPage;
    return Choice::Later;
}

} // namespace bineasytier::update
