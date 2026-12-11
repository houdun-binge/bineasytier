/**
 * @file UpdatePromptDialog.cpp
 * @brief 新版本提示对话框实现
 *
 * 翻译上下文固定为 "UpdatePromptDialog"（显式 translate 调用，
 * 与 lupdate 扫描到的字面量上下文一致）。
 */
#include "UpdatePromptDialog.h"

#include <QCoreApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFont>
#include <QLabel>
#include <QPushButton>
#include <QTextBrowser>
#include <QVBoxLayout>

namespace {

using namespace bineasytier::update;

/// 翻译辅助：上下文固定，避免随命名空间变化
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

} // namespace

namespace bineasytier::update {

UpdatePromptDialog::Choice UpdatePromptDialog::prompt(const UpdateInfo &info)
{
    QDialog dialog(nullptr);
    dialog.setWindowTitle(trText("发现新版本"));
    // 高度需容纳标题 + 来源行 + 发布名 + 日志区 + 按钮行，过矮会把按钮挤出可视区域
    dialog.resize(600, 580);

    auto *layout = new QVBoxLayout(&dialog);

    auto *titleLabel = new QLabel(
        trText("发现 BinEasyTier 新版本：%1").arg(info.latestVersion), &dialog);
    QFont titleFont = titleLabel->font();
    titleFont.setBold(true);
    titleFont.setPointSize(titleFont.pointSize() + 2);
    titleLabel->setFont(titleFont);
    layout->addWidget(titleLabel);

    // 展示产物体积，便于用户判断下载量
    QString sizeHint;
    for (const UpdateAsset &asset : info.assets) {
        if (asset.url == info.downloadUrl && asset.size > 0) {
            sizeHint = humanSize(asset.size);
            break;
        }
    }
    auto *metaLabel = new QLabel(
        sizeHint.isEmpty() ? trText("更新来源：Gitee 仓库")
                           : trText("更新来源：Gitee 仓库 · 安装包约 %1").arg(sizeHint),
        &dialog);
    metaLabel->setEnabled(false);
    layout->addWidget(metaLabel);

    if (!info.title.isEmpty()) {
        auto *releaseNameLabel = new QLabel(info.title, &dialog);
        releaseNameLabel->setWordWrap(true);
        layout->addWidget(releaseNameLabel);
    }

    auto *bodyBrowser = new QTextBrowser(&dialog);
    bodyBrowser->setOpenExternalLinks(true);
    bodyBrowser->setMinimumHeight(160);
    bodyBrowser->setMaximumHeight(380);
    bodyBrowser->setMarkdown(info.body.isEmpty() ? trText("暂无更新日志。") : info.body);
    layout->addWidget(bodyBrowser, 1);

    auto *buttonBox = new QDialogButtonBox(&dialog);
    const bool canDownload = !info.downloadUrl.isEmpty() && info.downloadUrl != info.releaseUrl;
    QPushButton *downloadButton = buttonBox->addButton(
        canDownload ? trText("下载并安装") : trText("前往下载"), QDialogButtonBox::AcceptRole);
    QPushButton *pageButton = nullptr;
    if (canDownload)
        pageButton = buttonBox->addButton(trText("发布页"), QDialogButtonBox::ActionRole);
    buttonBox->addButton(trText("稍后"), QDialogButtonBox::RejectRole);
    layout->addWidget(buttonBox);

    Choice choice = Choice::Later;
    QObject::connect(downloadButton, &QPushButton::clicked, &dialog,
                     [&dialog, &choice, canDownload] {
                         // 没有本平台安装包时这个按钮的文案是「前往下载」，
                         // 语义是打开发布页；否则会把发布页 HTML 当安装包下载
                         choice = canDownload ? Choice::Download : Choice::OpenPage;
                         dialog.accept();
                     });
    if (pageButton) {
        QObject::connect(pageButton, &QPushButton::clicked, &dialog,
                         [&dialog, &choice] {
                             choice = Choice::OpenPage;
                             dialog.accept();
                         });
    }
    QObject::connect(buttonBox, &QDialogButtonBox::rejected, &dialog,
                     [&dialog, &choice] {
                         choice = Choice::Later;
                         dialog.reject();
                     });

    dialog.exec();
    return choice;
}

} // namespace bineasytier::update
