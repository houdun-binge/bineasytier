/**
 * @file TrayMenuController.cpp
 * @brief 托盘右键菜单的内容模型实现
 */
#include "TrayMenuController.h"

using bineasytier::tray::CommandQuit;
using bineasytier::tray::CommandToggleWindow;
using bineasytier::tray::TrayMenuItem;

TrayMenuController::TrayMenuController(QObject *parent)
    : QObject(parent)
{
}

TrayMenuController::~TrayMenuController() = default;

void TrayMenuController::build()
{
    if (m_built)
        return;

    m_entries.clear();
    m_entries.append(Entry{TrayMenuItem::Kind::Info, QString(), 0});
    m_entries.append(Entry{TrayMenuItem::Kind::Info, QString(), 0});
    m_entries.append(Entry{TrayMenuItem::Kind::Separator, QString(), 0});
    m_entries.append(Entry{TrayMenuItem::Kind::Action, QString(), CommandToggleWindow});
    m_entries.append(Entry{TrayMenuItem::Kind::Action, tr("退出程序"), CommandQuit});
    m_built = true;
}

bool TrayMenuController::built() const
{
    return m_built;
}

QList<TrayMenuItem> TrayMenuController::items() const
{
    QList<TrayMenuItem> result;
    result.reserve(m_entries.size());
    for (const Entry &entry : m_entries)
        result.append(TrayMenuItem{entry.kind, entry.text, entry.command});
    return result;
}

void TrayMenuController::setTexts(const QString &daemonStatus, const QString &networkCount,
                                 const QString &windowToggle)
{
    if (m_entries.size() < 4)
        return;

    m_entries[0].text = daemonStatus;
    m_entries[1].text = networkCount;
    m_entries[3].text = windowToggle;
}

void TrayMenuController::setQuitText(const QString &quitText)
{
    if (m_entries.isEmpty())
        return;

    m_entries.last().text = quitText;
}

bool TrayMenuController::hasDaemonStatusAction() const
{
    return m_built && !m_entries.isEmpty();
}

bool TrayMenuController::hasNetworkCountAction() const
{
    return m_built && m_entries.size() > 1;
}
