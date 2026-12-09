/**
 * @file TrayIconBackend_qt.cpp
 * @brief 非 Windows 平台的托盘后端：QSystemTrayIcon + QMenu
 *
 * Linux/DDE 等桌面环境继续使用 Qt 自带托盘实现，行为与改造前一致：
 * 菜单项由 TrayMenuItem 列表重建，命令经 commandTriggered 回传。
 */
#include "system_tray/TrayIconBackend.h"

#include <QAction>
#include <QIcon>
#include <QMenu>
#include <QSystemTrayIcon>

namespace bineasytier::tray {

namespace {

/// 通知级别到 Qt 气泡图标的映射
QSystemTrayIcon::MessageIcon toQtMessageIcon(TrayMessageLevel level)
{
    switch (level) {
    case TrayMessageLevel::Warning:
        return QSystemTrayIcon::Warning;
    case TrayMessageLevel::Error:
        return QSystemTrayIcon::Critical;
    case TrayMessageLevel::Info:
        break;
    }
    return QSystemTrayIcon::Information;
}

class QtTrayIconBackend : public TrayIconBackend {
    Q_OBJECT

public:
    explicit QtTrayIconBackend(QObject *parent)
        : TrayIconBackend(parent)
        , m_menu(new QMenu())
    {
        m_trayIcon = new QSystemTrayIcon(this);
        m_trayIcon->setContextMenu(m_menu);
        connect(m_trayIcon, &QSystemTrayIcon::activated, this,
                [this](QSystemTrayIcon::ActivationReason reason) {
                    if (reason == QSystemTrayIcon::Trigger
                        || reason == QSystemTrayIcon::DoubleClick)
                        emit activated();
                });
        connect(m_trayIcon, &QSystemTrayIcon::messageClicked, this,
                [this]() { emit activated(); });
    }

    ~QtTrayIconBackend() override
    {
        // 菜单由本后端独占，先摘掉再析构，避免托盘图标持空指针
        if (m_trayIcon)
            m_trayIcon->setContextMenu(nullptr);
        delete m_menu;
    }

    void setIconPath(const QString &path) override
    {
        if (!m_trayIcon)
            return;
        m_trayIcon->setIcon(QIcon(path));
    }

    void setToolTip(const QString &text) override
    {
        if (m_trayIcon)
            m_trayIcon->setToolTip(text);
    }

    void setMenuItems(const QList<TrayMenuItem> &items) override
    {
        m_menu->clear();
        for (const TrayMenuItem &item : items) {
            switch (item.kind) {
            case TrayMenuItem::Kind::Separator:
                m_menu->addSeparator();
                break;
            case TrayMenuItem::Kind::Info: {
                QAction *action = m_menu->addAction(item.text);
                action->setEnabled(false);
                break;
            }
            case TrayMenuItem::Kind::Action: {
                QAction *action = m_menu->addAction(item.text);
                const int command = item.command;
                connect(action, &QAction::triggered, this,
                        [this, command]() { emit commandTriggered(command); });
                break;
            }
            }
        }
    }

    void show() override
    {
        if (m_trayIcon)
            m_trayIcon->show();
    }

    void hide() override
    {
        if (m_trayIcon)
            m_trayIcon->hide();
    }

    bool isVisible() const override
    {
        return m_trayIcon && m_trayIcon->isVisible();
    }

    void showMessage(TrayMessageLevel level, const QString &title, const QString &body,
                     int durationMs) override
    {
        if (!m_trayIcon)
            return;
        m_trayIcon->showMessage(title, body, toQtMessageIcon(level),
                                durationMs > 0 ? durationMs : 3000);
    }

private:
    QSystemTrayIcon *m_trayIcon = nullptr;
    QMenu *m_menu = nullptr; ///< 自绘上下文菜单，生命周期由本类独占
};

} // namespace

TrayIconBackend::TrayIconBackend(QObject *parent)
    : QObject(parent)
{
}

TrayIconBackend::~TrayIconBackend() = default;

bool TrayIconBackend::isSystemTrayAvailable()
{
    return QSystemTrayIcon::isSystemTrayAvailable();
}

TrayIconBackend *TrayIconBackend::create(QObject *parent)
{
    return new QtTrayIconBackend(parent);
}

} // namespace bineasytier::tray

#include "TrayIconBackend_qt.moc"
