/**
 * @file main.cpp
 * @brief 应用程序入口
 *
 * 按顺序完成初始化：
 * 1. 创建 QGuiApplication（托盘与提示框均走系统原生实现，不再需要 Qt Widgets）
 * 2. 抢占单实例（已有实例则唤起它并退出）
 * 3. 打开 SQLite 数据库并建表/迁移
 * 4. 创建 QQmlApplicationEngine，装配所有服务对象（AppServices）
 * 5. 将所有服务对象注册为 QML 单例
 * 6. 加载 QML 主界面，绑定窗口与托盘的生命周期
 * 7. 进入事件循环
 */
#if defined(_WIN32)
#include <QGuiApplication>
#else
// 非 Windows：提示框走 QMessageBox、托盘走 QSystemTrayIcon，二者都要求 QApplication
#include <QApplication>
#endif
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQmlError>
#include <QUrl>
#include <QQuickWindow>
#include <QSysInfo>
#include <QVersionNumber>

#include "app/AppLaunchManager.h"
#include "app/AppServices.h"
#include "app/ClipboardConfigWatcher.h"
#include "app/QmlSingletonRegistrar.h"
#include "app/QrCodeImageProvider.h"
#include "sqlite_repository/DatabaseConnection.h"
#include "system_tray/SystemTrayManager.h"
#include "log/LogBus.h"

namespace {

/**
 * @brief Windows 11（build 22000+）检测，用于 BinEasytierWindow 圆角
 *
 * QSysInfo::productVersion() 返回 "10"/"11" 等内核版本号，
 * 仅在 Windows 平台有意义，其他平台一律返回 false。
 */
bool isWindows11OrLater()
{
#ifndef Q_OS_WIN
    return false;
#else
    return QVersionNumber::fromString(QSysInfo::productVersion()).majorVersion() >= 11;
#endif
}

/**
 * @brief 加载主界面，并把窗口生命周期交给托盘管理器
 *
 * 三件事绑定在这里：托盘持有主窗口、其他实例的激活请求转发给托盘、
 * 「关闭即退出 / 后台常驻」的策略与首帧是否显示。
 *
 * @param autoStartLaunch 本次是否为开机自启动（自启动且托盘可用时不显示窗口）
 * @return false 表示 QML 根对象不是窗口，调用方应退出
 */
bool loadMainUi(QQmlApplicationEngine &engine,
                AppLaunchManager &launchManager,
                SystemTrayManager *tray,
                bool autoStartLaunch)
{
    // BinEasytierUI v2 已转正为唯一共享前端（legacy Main.qml 已移除）。

    // Windows 11 圆角检测：RtlGetVersion >= 10.0.22000（Win11）视为支持圆角。
    // 未注入时 BinEasytierWindow 走方角兜底，不影响其余平台。
    engine.rootContext()->setContextProperty(
        QStringLiteral("BinEasytierWindowRounded"), isWindows11OrLater());

    // QML 加载失败与运行期告警统一转进 bineasytier 日志通道，保证排障有据可查
    QObject::connect(&engine, &QQmlEngine::warnings,
                     [](const QList<QQmlError> &warnings) {
        for (const auto &warning : warnings)
            bineasytier::log::error(bineasytier::log::Channel::Core, warning.toString());
    });

    // 从内嵌 QRC 加载，避免依赖程序目录中的本地 QML 文件
#ifdef BINEASYTIER_WITH_DDE
    engine.load(QUrl(QStringLiteral("qrc:/BinEasyTier/dde/DdeMain.qml")));
#else
    engine.load(QUrl(QStringLiteral("qrc:/BinEasyTier/MainV2.qml")));
#endif

    if (engine.rootObjects().isEmpty()) {
        bineasytier::log::error(bineasytier::log::Channel::Core, QStringLiteral("QML 主界面加载失败"));
        return false;
    }

    auto *mainWindow = qobject_cast<QWindow *>(engine.rootObjects().first());
    if (!mainWindow) {
        bineasytier::log::error(bineasytier::log::Channel::Core,
                          QStringLiteral("QML 根对象不是窗口，无法绑定系统托盘"));
        return false;
    }

    tray->setMainWindow(mainWindow);
    QObject::connect(&launchManager, &AppLaunchManager::activationRequested,
                     tray, &SystemTrayManager::showMainWindowFromTray);

    // 只有托盘可用时才保持后台运行；否则沿用 Qt 默认的关闭即退出行为
    const bool trayAvailable = tray->isAvailable();
    QGuiApplication::setQuitOnLastWindowClosed(!trayAvailable);

    // 普通启动显示主窗口；自启动且托盘可用时保持隐藏，避免登录后窗口闪现
    if (!autoStartLaunch || !trayAvailable)
        tray->showMainWindowFromTray();

    return true;
}

} // namespace

int main(int argc, char *argv[])
{
    // 使用软件渲染降低资源占用
    //QQuickWindow::setGraphicsApi(QSGRendererInterface::Software);

#if defined(_WIN32)
    QGuiApplication app(argc, argv);
#else
    QApplication app(argc, argv);
#endif
    app.setOrganizationName(QStringLiteral("bineasytier"));
    app.setApplicationName(QStringLiteral("BinEasyTier"));
    app.setWindowIcon(QIcon(":/icons/bineasytier.png"));

    AppLaunchManager launchManager;
    if (AppLaunchManager::tryConnectToExistingInstance())
        return 0;

    if (!launchManager.listenForSingleInstance()) {
        bineasytier::log::error(bineasytier::log::Channel::Core, QStringLiteral("单实例监听启动失败"));
        return 1;
    }

    const bool autoStartLaunch = AppLaunchManager::isAutoStartLaunch(QGuiApplication::arguments());

    // 旧版 binet.db 就躺在当前配置目录里：先归位到 bineasytier.db，
    // 老用户升级后仍能看到原有配置。
    DatabaseConnection::adoptLegacyDatabase();

    // 打开默认路径的 SQLite 数据库（自动建表/迁移）
    DatabaseConnection db(DatabaseConnection::defaultDatabasePath());
    if (!db.open()) {
        bineasytier::log::error(bineasytier::log::Channel::Core, QStringLiteral("数据库打开失败"));
        return 1;
    }

    // 引擎作为所有服务对象的父级，负责其生命周期
    QQmlApplicationEngine engine;
    AppServices services(db.database(), &engine);
    registerQmlSingletons(engine, services);
    // 分享配置二维码图像源（image://qr/...）：无状态，所有权移交给引擎
    engine.addImageProvider(QStringLiteral("qr"), new bineasytier::QrCodeImageProvider());

    if (!loadMainUi(engine, launchManager, services.systemTrayManager(), autoStartLaunch))
        return 1;

#ifndef BINEASYTIER_WITH_DDE
    // 剪贴板分享链接检测：窗口就绪后先查一次；后端连上与窗口显隐/激活
    // 由 watcher 内部接线补充检查。DDE 前端没有对应弹窗，不接。
    if (auto *mainWindowForClipboard =
            qobject_cast<QWindow *>(engine.rootObjects().value(0))) {
        services.clipboardConfigWatcher()->setMainWindow(mainWindowForClipboard);
        services.clipboardConfigWatcher()->checkNow();
    }
#endif

    // 停机收尾：必须在 engine 析构之前释放日志落库端，否则引擎拆除时
    // ~SqliteLogTap 会写已析构的仓储（关机 UAF）。aboutToQuit 先于 engine
    // 析构触发；services 是栈对象且声明在 engine 之后，其析构又会再调一次
    // shutdown()（幂等），两条路径互为保险。
    QObject::connect(&app, &QCoreApplication::aboutToQuit, &services, &AppServices::shutdown);

    return QGuiApplication::exec();
}
