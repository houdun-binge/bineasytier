/**
 * @file MessagePrompt.cpp
 * @brief 启动与退出阶段桌面提示框的实现
 */
#include "platform/MessagePrompt.h"

#include <QCheckBox>
#include <QMessageBox>

namespace binet::platform {

void showCritical(const QString &title, const QString &text)
{
    QMessageBox box(QMessageBox::Critical, title, text, QMessageBox::Close, nullptr);
    box.button(QMessageBox::Close)->setText(QObject::tr("关闭"));
    box.exec();
}

bool askConfirm(const QString &title, const QString &text, bool defaultYes)
{
    QMessageBox box(QMessageBox::Question, title, text,
                    QMessageBox::Yes | QMessageBox::No, nullptr);
    box.button(QMessageBox::Yes)->setText(QObject::tr("是"));
    box.button(QMessageBox::No)->setText(QObject::tr("否"));
    box.setDefaultButton(defaultYes ? QMessageBox::Yes : QMessageBox::No);
    return box.exec() == QMessageBox::Yes;
}

ExitChoice askExitConfirmation()
{
    QMessageBox box(QMessageBox::Information, QObject::tr("退出前端程序"),
                    QObject::tr("退出 BinEasyTier 前端程序不会结束正在运行的后端 VPN 实例。"),
                    QMessageBox::Ok | QMessageBox::Cancel, nullptr);
    // 提示正文放补充说明，主文案只留一句结论
    box.setInformativeText(QObject::tr("如需断开 VPN，请先在网络页面手动点击「停止」按钮。"));

    auto *checkBox = new QCheckBox(QObject::tr("不再显示此提示"), &box);
    box.setCheckBox(checkBox);

    // 退出是破坏性动作：默认落在「取消」上，避免回车误退
    box.setDefaultButton(QMessageBox::Cancel);
    box.button(QMessageBox::Ok)->setText(QObject::tr("退出程序"));
    box.button(QMessageBox::Cancel)->setText(QObject::tr("取消"));

    const bool confirmed = box.exec() == QMessageBox::Ok;
    return ExitChoice{confirmed, confirmed && checkBox->isChecked()};
}

}  // namespace binet::platform
