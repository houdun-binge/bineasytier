/**
 * @file TrayMenuController.cpp
 * @brief 托盘右键菜单的构建与文案刷新实现
 */
#include "TrayMenuController.h"

#include <QAction>
#include <QMenu>

TrayMenuController::TrayMenuController(QObject *parent)
    : QObject(parent)
{
}

TrayMenuController::~TrayMenuController() = default;

void TrayMenuController::build()
{
    if (m_menu)
        return;

    m_menu = std::make_unique<QMenu>();
    m_daemonStatusAction = m_menu->addAction(QString());
    m_networkCountAction = m_menu->addAction(QString());
    m_menu->addSeparator();
    m_toggleWindowAction = m_menu->addAction(QString());
    m_quitAction = m_menu->addAction(QString());
    // 兜底默认文案：语言刷新会覆盖；防止只调 setTexts 漏掉退出项时再现空菜单条
    m_quitAction->setText(tr("退出程序"));

    QObject::connect(m_toggleWindowAction, &QAction::triggered,
                     this, &TrayMenuController::toggleWindowRequested);
    QObject::connect(m_quitAction, &QAction::triggered,
                     this, &TrayMenuController::quitRequested);
}

bool TrayMenuController::built() const
{
    return m_menu != nullptr;
}

QMenu *TrayMenuController::menu() const
{
    return m_menu.get();
}

void TrayMenuController::setTexts(const QString &daemonStatus, const QString &networkCount,
                                  const QString &windowToggle)
{
    if (m_daemonStatusAction)
        m_daemonStatusAction->setText(daemonStatus);
    if (m_networkCountAction)
        m_networkCountAction->setText(networkCount);
    if (m_toggleWindowAction)
        m_toggleWindowAction->setText(windowToggle);
}

void TrayMenuController::setQuitText(const QString &quitText)
{
    if (m_quitAction)
        m_quitAction->setText(quitText);
}

bool TrayMenuController::hasDaemonStatusAction() const
{
    return m_daemonStatusAction != nullptr;
}

bool TrayMenuController::hasNetworkCountAction() const
{
    return m_networkCountAction != nullptr;
}
