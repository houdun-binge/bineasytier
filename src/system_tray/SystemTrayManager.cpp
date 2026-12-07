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
#include <QTimer>
#include <QWindow>

namespace {

constexpr char kLogTag[] = "SystemTray";

/// 托盘消息级别到系统通知气泡图标的映射（消息类型层刻意不依赖 QSystemTrayIcon，
/// 这个转换只属于托盘输出端）
QSystemTrayIcon::MessageIcon toQtMessageIcon(TrayMessageLevel level)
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

} // namespace

SystemTrayManager::SystemTrayManager(QObject *parent)
    : QObject(parent)
    , m_menuController(new TrayMenuController(this))
    , m_tapScope(this)
{
    buildTray();
}

SystemTrayManager::~SystemTrayManager()
{
    if (m_mainWindow)
        m_mainWindow->removeEventFilter(this);
    detachMenu();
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

    // 只有「运行集合真的变了」才需要重刷菜单：轮询式调用会反复回报同一状态
    const bool wasRunning = m_runningInstances.contains(instanceName);
    const bool nowRunning = state == ConfigRunState::Running;
    if (wasRunning == nowRunning)
        return;

    if (nowRunning)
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
    return m_status.daemonText;
}

QString SystemTrayManager::daemonStatusMenuText() const
{
    return m_status.daemonMenuText;
}

QString SystemTrayManager::networkCountMenuText() const
{
    return m_status.networkMenuText;
}

QString SystemTrayManager::currentIconPath() const
{
    return m_status.iconPath;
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
    // 只有「托盘可用、关的是主窗口、且不是托盘发起的退出」才把关闭降级为隐藏，
    // 否则用户永远关不掉窗口
    const bool isMainWindowClose =
        m_mainWindow && watched == m_mainWindow.data() && event->type() == QEvent::Close;
    if (!isMainWindowClose || !isAvailable() || m_quitRequested)
        return QObject::eventFilter(watched, event);

    event->ignore();
    hideMainWindow();
    bineasytier::tray::info(QStringLiteral("BinEasyTier"),
                      tr("程序已隐藏到系统托盘，右键托盘图标可退出程序。"));
    return true;
}

void SystemTrayManager::buildTray()
{
    if (!QSystemTrayIcon::isSystemTrayAvailable()) {
        bineasytier::log::warning(bineasytier::log::Channel::Core,
                            QStringLiteral("当前系统托盘不可用，托盘功能将被禁用"),
                            kLogTag);
        // 状态快照仍要填一次：daemonStatusText() 等对外接口与托盘可用性无关
        refreshTray();
        return;
    }

    m_menuController->build();
    connect(m_menuController, &TrayMenuController::toggleWindowRequested,
            this, &SystemTrayManager::toggleMainWindow);
    connect(m_menuController, &TrayMenuController::quitRequested,
            this, &SystemTrayManager::requestQuit);

    m_trayIcon = new QSystemTrayIcon(QIcon(currentIconPath()), this);
    m_trayIcon->setContextMenu(m_menuController->menu());
    QObject::connect(m_trayIcon, &QSystemTrayIcon::activated,
                     this, [this](QSystemTrayIcon::ActivationReason reason) {
                         // 各桌面环境对单击的映射不一，Trigger 与 DoubleClick 都用来恢复窗口
                         if (reason == QSystemTrayIcon::Trigger
                             || reason == QSystemTrayIcon::DoubleClick)
                             showMainWindowFromTray();
                     });

    refreshTray();
    m_trayIcon->show();
}

void SystemTrayManager::refreshTray()
{
    // 快照先算：菜单文案与四个对外 getter 读同一份，语言切换时也只需重算一次
    m_status = bineasytier::tray::describeStatus(m_daemonState, runningConfigCount());

    // 托盘不可用时菜单不存在（buildTray 已提前返回），快照仍要保留，
    // 故仅在应用文案阶段早退
    if (!m_menuController->built())
        return;

    // 文本一律在刷新时重设，语言切换后无需区分「已创建 / 未创建」
    m_menuController->setTexts(m_status.daemonMenuText,
                               m_status.networkMenuText,
                               windowToggleText());
    m_menuController->setQuitText(tr("退出程序"));

    m_trayIcon->setIcon(QIcon(m_status.iconPath));
    m_trayIcon->setToolTip(m_status.toolTip);
}

QString SystemTrayManager::windowToggleText() const
{
    const bool windowVisible = m_mainWindow && m_mainWindow->isVisible();
    return windowVisible ? tr("关闭程序页面") : tr("开启程序页面");
}

void SystemTrayManager::updateWindowActionText()
{
    if (!m_menuController->built())
        return;

    m_menuController->setTexts(m_status.daemonMenuText,
                               m_status.networkMenuText,
                               windowToggleText());
    m_menuController->setQuitText(tr("退出程序"));
}

void SystemTrayManager::detachMenu()
{
    if (m_trayIcon)
        m_trayIcon->setContextMenu(nullptr);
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
        showMainWindow();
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
    detachMenu();
    if (m_trayIcon)
        m_trayIcon->hide();

    QTimer::singleShot(0, QCoreApplication::instance(), []() {
        QCoreApplication::quit();
    });
}
