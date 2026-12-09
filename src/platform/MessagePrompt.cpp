/**
 * @file MessagePrompt.cpp
 * @brief 启动与退出阶段桌面提示框的实现
 *
 * 每条文案都用 QCoreApplication::translate("MessagePrompt", ...) 取：直接写
 * QObject::tr 会把条目归到 "QObject" 上下文，既与 Qt 自身的条目混在一起，
 * 也没法在本模块内统一维护。上下文必须是字面量，lupdate 才提取得到。
 */
#include "platform/MessagePrompt.h"

#include <QCheckBox>
#include <QCoreApplication>
#include <QMessageBox>

namespace bineasytier::platform {

void showCritical(const QString &title, const QString &text)
{
    QMessageBox box(QMessageBox::Critical, title, text, QMessageBox::Close, nullptr);
    box.button(QMessageBox::Close)
        ->setText(QCoreApplication::translate("MessagePrompt", "关闭"));
    box.exec();
}

void showInformation(const QString &title, const QString &text)
{
    QMessageBox box(QMessageBox::Information, title, text, QMessageBox::Ok, nullptr);
    box.button(QMessageBox::Ok)
        ->setText(QCoreApplication::translate("MessagePrompt", "确定"));
    box.exec();
}

void showWarning(const QString &title, const QString &text)
{
    QMessageBox box(QMessageBox::Warning, title, text, QMessageBox::Ok, nullptr);
    box.button(QMessageBox::Ok)
        ->setText(QCoreApplication::translate("MessagePrompt", "确定"));
    box.exec();
}

bool askConfirm(const QString &title, const QString &text, bool defaultYes)
{
    QMessageBox box(QMessageBox::Question, title, text,
                    QMessageBox::Yes | QMessageBox::No, nullptr);
    box.button(QMessageBox::Yes)
        ->setText(QCoreApplication::translate("MessagePrompt", "是"));
    box.button(QMessageBox::No)
        ->setText(QCoreApplication::translate("MessagePrompt", "否"));
    box.setDefaultButton(defaultYes ? QMessageBox::Yes : QMessageBox::No);
    return box.exec() == QMessageBox::Yes;
}

ExitChoice askExitConfirmation()
{
    QMessageBox box(
        QMessageBox::Information,
        QCoreApplication::translate("MessagePrompt", "退出前端程序"),
        QCoreApplication::translate(
            "MessagePrompt", "退出 BinEasyTier 前端程序不会结束正在运行的后端 VPN 实例。"),
        QMessageBox::Ok | QMessageBox::Cancel, nullptr);
    // 提示正文放补充说明，主文案只留一句结论
    box.setInformativeText(QCoreApplication::translate(
        "MessagePrompt", "如需断开 VPN，请先在网络页面手动点击「停止」按钮。"));

    auto *checkBox =
        new QCheckBox(QCoreApplication::translate("MessagePrompt", "不再显示此提示"), &box);
    box.setCheckBox(checkBox);

    // 退出是破坏性动作：默认落在「取消」上，避免回车误退
    box.setDefaultButton(QMessageBox::Cancel);
    box.button(QMessageBox::Ok)
        ->setText(QCoreApplication::translate("MessagePrompt", "退出程序"));
    box.button(QMessageBox::Cancel)
        ->setText(QCoreApplication::translate("MessagePrompt", "取消"));

    const bool confirmed = box.exec() == QMessageBox::Ok;
    return ExitChoice{confirmed, confirmed && checkBox->isChecked()};
}

}  // namespace bineasytier::platform
