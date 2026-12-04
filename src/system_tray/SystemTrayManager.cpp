/**
 * @file SystemTrayManager.cpp
 * @brief 系统托盘控制器实现
 */
#include "system_tray/SystemTrayManager.h"

#include "log/LogBus.h"
#include "system_tray/TrayMessageBus.h"

#include <QAction>
#include <QCoreApplication>
#include <QEvent>
#include <QIcon>
#include <QMenu>
#include <QTimer>
#include <QWindow>

namespace {

constexpr char kLogTag[] = "SystemTray";

} // namespace

SystemTrayManager::SystemTrayManager(QObject *parent)
    : QObject(parent)
    , m_tapScope(this)
{
    buildTray();
}

SystemTrayManager::~SystemTrayManager()
{
    if (m_mainWindow)
        m_mainWindow->removeEventFilter(this);
    // 菜单由本类独占，必须先与托盘图标解绑，避免图标持有悬空菜单指针
    if (m_trayIcon)
        m_trayIcon->setContextMenu(nullptr);
}

void SystemTrayManager::setMainWindow(QWindow *window)
{
    if (m_mainWindow == window)
        return;

    if (m_mainWindow) {
        m_mainWindow->removeEventFilter(this);
        QObject::disconnect(m_mainWindow.data(), nullptr, this, nullptr);
    }

    m_mainWindow = window;

    if (m_mainWindow && isAvailable()) {
        m_mainWindow->installEventFilter(this);
        QObject::connect(m_mainWindow, &QWindow::visibleChanged,
                         this, &SystemTrayManager::updateWindowActionText,
                         Qt::UniqueConnection);
        QObject::connect(m_mainWindow, &QObject::destroyed, this, [this, window]() {
            // QML 根窗口可能早于托盘管理器析构，销毁后必须清空弱引用，
            // 否则退出流程会访问悬空窗口。
            if (m_mainWindow == window)
                m_mainWindow = nullptr;
            updateWindowActionText();
        });
    }

    updateWindowActionText();
}

void SystemTrayManager::showMainWindowFromTray()
{
    showMainWindow();
}

bool SystemTrayManager::quitRequested() const
{
    return m_quitRequested;
}

bool SystemTrayManager::isAvailable() const
{
    return m_trayIcon && m_trayIcon->isVisible();
}

void SystemTrayManager::setDaemonConnectionState(DaemonClient::ConnectionState state)
{
    if (m_daemonState == state)
        return;

    m_daemonState = state;
    // daemon 不可用时本地运行实例状态已不可信，立即清空，避免菜单显示虚假连接数
    if (m_daemonState != DaemonClient::ConnectionState::Connected)
        m_runningInstances.clear();

    refreshTray();
}

void SystemTrayManager::setConfigRunState(const QString &instanceName, ConfigRunState state)
{
    if (instanceName.isEmpty())
        return;

    if (state == ConfigRunState::Running)
        m_runningInstances.insert(instanceName);
    else
        m_runningInstances.remove(instanceName);

    refreshTray();
}

int SystemTrayManager::runningConfigCount() const
{
    return m_runningInstances.size();
}

QString SystemTrayManager::daemonStatusText() const
{
    return descriptor().daemonText;
}

QString SystemTrayManager::daemonStatusMenuText() const
{
    return descriptor().daemonMenuText;
}

QString SystemTrayManager::networkCountMenuText() const
{
    return descriptor().networkMenuText;
}

QString SystemTrayManager::currentIconPath() const
{
    return descriptor().iconPath;
}

binet::tray::StatusDescriptor SystemTrayManager::descriptor() const
{
    return binet::tray::describeStatus(m_daemonState, runningConfigCount());
}

void SystemTrayManager::onTrayMessage(const TrayMessage &message)
{
    if (!m_trayIcon || !m_trayIcon->isVisible())
        return;

    m_trayIcon->showMessage(message.title,
                            message.message,
                            toQtMessageIcon(message.level),
                            message.durationMs);
}

bool SystemTrayManager::eventFilter(QObject *watched, QEvent *event)
{
    // 只有「托盘可用且不是托盘菜单发起的退出」才把关闭降级为隐藏，
    // 否则用户永远关不掉窗口。
    const bool shouldHide = m_mainWindow && watched == m_mainWindow.data()
                            && event->type() == QEvent::Close
                            && isAvailable() && !m_quitRequested;
    if (!shouldHide)
        return QObject::eventFilter(watched, event);

    event->ignore();
    hideMainWindow();
    binet::tray::info(QStringLiteral("BinEasyTier"),
                      tr("程序已隐藏到系统托盘，右键托盘图标可退出程序。"));
    return true;
}

void SystemTrayManager::buildTray()
{
    if (!QSystemTrayIcon::isSystemTrayAvailable()) {
        binet::log::warning(binet::log::Channel::Core,
                            QStringLiteral("当前系统托盘不可用，托盘功能将被禁用"),
                            kLogTag);
        return;
    }

    m_menu = std::make_unique<QMenu>();
    m_daemonStatusAction = m_menu->addAction(QString());
    m_networkCountAction = m_menu->addAction(QString());
    m_menu->addSeparator();
    m_toggleWindowAction = m_menu->addAction(QString());
    m_quitAction = m_menu->addAction(QString());

    QObject::connect(m_toggleWindowAction, &QAction::triggered,
                     this, &SystemTrayManager::toggleMainWindow);
    QObject::connect(m_quitAction, &QAction::triggered,
                     this, &SystemTrayManager::requestQuit);

    m_trayIcon = new QSystemTrayIcon(QIcon(currentIconPath()), this);
    m_trayIcon->setContextMenu(m_menu.get());
    QObject::connect(m_trayIcon, &QSystemTrayIcon::activated,
                     this, [this](QSystemTrayIcon::ActivationReason reason) {
                         // 各桌面环境对单击的映射不一，Trigger 与 DoubleClick 都用来恢复窗口
                         if (reason == QSystemTrayIcon::Trigger || reason == QSystemTrayIcon::DoubleClick)
                             showMainWindowFromTray();
                     });

    refreshTray();
    m_trayIcon->show();
}

void SystemTrayManager::refreshTray()
{
    const auto status = descriptor();

    // 文本一律在刷新时重设，语言切换后无需区分「已创建 / 未创建」
    if (m_quitAction)
        m_quitAction->setText(tr("退出程序"));
    updateWindowActionText();

    if (m_daemonStatusAction)
        m_daemonStatusAction->setText(status.daemonMenuText);
    if (m_networkCountAction)
        m_networkCountAction->setText(status.networkMenuText);

    if (m_trayIcon) {
        m_trayIcon->setIcon(QIcon(status.iconPath));
        m_trayIcon->setToolTip(status.toolTip);
    }
}

void SystemTrayManager::updateWindowActionText()
{
    if (!m_toggleWindowAction)
        return;

    const bool windowVisible = m_mainWindow && m_mainWindow->isVisible();
    m_toggleWindowAction->setText(windowVisible ? tr("关闭程序页面") : tr("开启程序页面"));
}

void SystemTrayManager::retranslateTray()
{
    refreshTray();
}

void SystemTrayManager::showMainWindow()
{
    if (!m_mainWindow)
        return;

    m_mainWindow->show();
    m_mainWindow->raise();
    m_mainWindow->requestActivate();
    updateWindowActionText();
}

void SystemTrayManager::hideMainWindow()
{
    if (!m_mainWindow)
        return;

    m_mainWindow->hide();
    updateWindowActionText();
}

void SystemTrayManager::toggleMainWindow()
{
    if (m_mainWindow && m_mainWindow->isVisible())
        hideMainWindow();
    else
        showMainWindowFromTray();
}

void SystemTrayManager::requestQuit()
{
    emit quitRequestedByUser();
}

void SystemTrayManager::quitApplication()
{
    m_quitRequested = true;

    // 先解除窗口过滤与窗口弱引用，避免退出过程中窗口销毁回调再次进入本类
    if (m_mainWindow) {
        m_mainWindow->removeEventFilter(this);
        m_mainWindow = nullptr;
    }

    // 托盘菜单由原生平台事件触发，直接析构会崩；先解绑并隐藏，再延迟到事件返回后退出
    if (m_trayIcon) {
        m_trayIcon->setContextMenu(nullptr);
        m_trayIcon->hide();
    }

    QTimer::singleShot(0, QCoreApplication::instance(), []() {
        QCoreApplication::quit();
    });
}

QSystemTrayIcon::MessageIcon SystemTrayManager::toQtMessageIcon(TrayMessageLevel level)
{
    switch (level) {
    case TrayMessageLevel::Info:
        return QSystemTrayIcon::Information;
    case TrayMessageLevel::Warning:
        return QSystemTrayIcon::Warning;
    case TrayMessageLevel::Error:
        return QSystemTrayIcon::Critical;
    }
    return QSystemTrayIcon::NoIcon;
}
