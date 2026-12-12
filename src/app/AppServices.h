/**
 * @file AppServices.h
 * @brief 应用服务装配层，创建并持有所有核心服务对象
 *
 * AppServices 是应用启动时的服务对象工厂和依赖注入容器：
 * - 按依赖顺序创建所有服务、ViewModel、Repository 对象
 * - 以 QQmlApplicationEngine 作为父对象，统一管理生命周期
 * - 通过 wireLogging() / wireRuntime() 完成信号-槽连线
 * - 通过访问器方法供 QmlSingletonRegistrar 注册到 QML 上下文
 *
 * ## 创建的服务对象分类
 * - 基础模块：DaemonClient、DaemonApi、各 Repository、SystemTrayManager、FontHelper
 * - 应用核心服务：VpnRuntimeService、ConfigCommandService、ConfigImportExportService、CredentialService、DangerousOperationService 等
 * - ViewModel / Model：各种 ViewModel 和 Model（供 QML 绑定）
 * - 运行状态：StatusMonitor、NodeInfoModel、DaemonLogModel
 *
 * @see QmlSingletonRegistrar
 */
#pragma once

#include "ExitPromptPolicy.h"
#include "platform/DaemonServiceBootstrapper.h"

#include <QObject>
#include <QSqlDatabase>

class AppState;
class BackendStatusViewModel;
class ClipboardConfigWatcher;
class ConfigCommandService;
class ConfigEditorViewModel;
class ConfigImportExportService;
class ConfigListModel;
class ConfigFilterProxyModel;
class CredentialService;
class CredentialViewModel;
class DaemonApi;
class DaemonClient;
class DangerousOperationService;
class FavoriteNodeImportExportService;
class FavoriteNodeRepository;
class FavoriteNodeViewModel;
class FontHelper;
class ImportNodesViewModel;
class LanguageController;
namespace bineasytier::log {
class SqliteLogTap;
}

class LogRepository;
class LogViewModel;
class NetworkConfigRepository;
class NetworkPageViewModel;
class NodeLatencyTester;
class QQmlApplicationEngine;
class SettingsViewModel;
class StatusMonitor;
class SystemTrayManager;
class UpdateCheckService;
class VpnRuntimeService;

/** @brief 应用服务装配容器，负责所有核心服务对象的创建、连线与生命周期管理 */
class AppServices : public QObject {
    Q_OBJECT

public:
    /** @brief daemon 连接模式枚举 */
    enum DaemonConnectionMode {
        ConnectToDaemon,     ///< 启动时连接 daemon
        SkipDaemonConnection ///< 跳过 daemon 连接（测试场景用）
    };

    /**
     * @brief 构造函数，按依赖顺序创建所有服务对象
     * @param database             SQLite 数据库连接（isValid() 为 false 时不创建数据相关服务）
     * @param engine               QQmlApplicationEngine，作为服务对象的父级
     * @param daemonConnectionMode daemon 连接策略
     * @param settingsFilePath     设置文件路径（空串用默认 AppConfigLocation/settings3.json，测试注入临时路径）
     * @param parent               父对象
     */
    explicit AppServices(const QSqlDatabase &database,
                         QQmlApplicationEngine *engine,
                         DaemonConnectionMode daemonConnectionMode = ConnectToDaemon,
                         const QString &settingsFilePath = QString(),
                         QObject *parent = nullptr);
    /** @brief 兜底收尾：若 main 未显式调 shutdown()，析构时再关一次落库端（幂等）。 */
    ~AppServices() override;

    // ===== 服务对象访问器 =====

    /// 获取应用全局状态（消息通知、当前页面等）
    AppState *appState() const;
    /// 获取设置 ViewModel（日志级别、自启动等）
    SettingsViewModel *settingsViewModel() const;
    /// 获取收藏节点 ViewModel
    FavoriteNodeViewModel *favoriteNodeViewModel() const;
    /// 获取日志 ViewModel
    LogViewModel *logViewModel() const;
    /// 获取字体辅助工具（QML 中文字体支持）
    FontHelper *fontHelper() const;
    /// 获取配置列表 Model（网络配置的管理界面数据源）
    ConfigListModel *configListModel() const;
    /// 获取配置过滤代理 Model（总览页的关键字/状态/标签筛选）
    ConfigFilterProxyModel *configFilterProxyModel() const;
    /// 获取配置编辑器 ViewModel
    ConfigEditorViewModel *configEditorViewModel() const;
    /// 获取网络页面 ViewModel（配置启停、节点信息、日志综合视图）
    NetworkPageViewModel *networkPageViewModel() const;
    /// 获取后端状态 ViewModel（daemon 连接状态）
    BackendStatusViewModel *backendStatusViewModel() const;
    /// 获取导入节点 ViewModel（从收藏节点导入配置）
    ImportNodesViewModel *importNodesViewModel() const;
    /// 获取节点连通性测试服务（收藏节点 TCP 拨测）
    NodeLatencyTester *nodeLatencyTester() const;
    /// 获取 VPN 运行服务（应用级 runtime 协调器，UI 层访问 VPN 运行能力的唯一入口）
    VpnRuntimeService *vpnRuntimeService() const;
    /// 获取临时凭证服务（应用核心层，签发安全模式临时节点密钥）
    CredentialService *credentialService() const;
    /// 获取临时凭证 ViewModel（运行状态页"添加临时节点密钥"入口）
    CredentialViewModel *credentialViewModel() const;
    /// 获取危险操作服务（后端安装/卸载、清空全部数据；QML 注册名 DangerousOperationViewModel）
    DangerousOperationService *dangerousOperationService() const;
    /// 获取 daemon IPC 客户端
    DaemonClient *daemonClient() const;
    /// 获取 daemon API（JSON-RPC 调用封装）
    DaemonApi *daemonApi() const;
    /// 获取系统托盘管理器（窗口显隐、托盘菜单、托盘消息输出）
    SystemTrayManager *systemTrayManager() const;
    /// 获取语言控制器（界面语言装卸翻译器与即时重翻译）
    LanguageController *languageController() const;
    /// 获取剪贴板分享链接检测器（发现有效 bin:// 链接时提示导入）
    ClipboardConfigWatcher *clipboardConfigWatcher() const;

    /** @brief 注入退出提示函数（替换平台弹窗，测试用）；见 bineasytier::app::ExitPromptPolicy */
    void setExitPromptHandler(bineasytier::app::ExitPromptHandler handler);

    /**
     * @brief 停机收尾：在 QML 引擎销毁之前调用。
     *
     * 为什么需要它：日志落库端（SqliteLogTap）析构时会同步写库，而仓储挂在
     * 引擎子对象树上、先于 AppServices 被销毁。若退出时不显式先关掉 tap，
     * 引擎拆除阶段写库会踩已析构的 LogRepository（关机 UAF）。
     * 这里摘除总线挂接并释放 tap，之后再拆引擎就只剩空壳。
     */
    void shutdown();

private:
    /// 返回服务对象的父级（优先使用 QML 引擎，确保生命周期由引擎管理）
    QObject *serviceParent() const;

    /// 阶段一：daemon IPC 客户端与 API、后端连接状态
    void buildDaemonLayer(DaemonConnectionMode daemonConnectionMode);
    /// 阶段二：应用基础服务（状态 / 设置 / 语言 / 字体 / 托盘）与全局通知连线
    void buildBaseServices();
    /// 阶段三：数据相关服务与 ViewModel（要求数据库连接有效）
    void buildDataLayer(const QSqlDatabase &database);
    /// 语言切换后需要重建文案的界面部件
    void wireTranslationRefresh();

    /// 装配日志：设置阈值、挂接 SQLite 消费端、把设置变更同步到总线
    void wireLogging();
    /// 连线全局通知相关信号与槽（AppState ↔ 系统托盘消息分发器）
    void wireNotifications();
    /// 连线收藏节点批量操作通知（FavoriteNodeViewModel ↔ 系统托盘消息分发器）
    void wireFavoriteNodeNotifications();
    /// 连线运行时信号与槽：按事件源分成四组，见下面四个私有方法
    void wireRuntime();
    /// 设置项 → 运行服务（隐藏服务节点）
    void wireRuntimeSettings();
    /// daemon 连接状态 → 托盘图标 + 断线拉起服务
    void wireDaemonState();
    /// 配置生命周期：启停、增删、状态与统计回灌
    void wireConfigLifecycle();
    /// 外部实例集合变化 → 列表条目与当前选中
    void wireInstanceSelection();
    /// 连线配置协调信号与槽（ConfigListModel ↔ ConfigEditorViewModel / NetworkPageViewModel）
    void wireConfigCoordination();
    /// daemon 断开时尝试确保系统服务已注册并启动（每次应用生命周期最多一次）
    void ensureDaemonServiceOnce();

    /// 处理托盘菜单用户退出请求：策略判定后执行退出。
    void handleUserQuitRequest();

    QQmlApplicationEngine *m_engine = nullptr;
    NetworkConfigRepository *m_configRepository = nullptr;
    FavoriteNodeRepository *m_favoriteNodeRepository = nullptr;
    LogRepository *m_logRepository = nullptr;
    DaemonClient *m_daemonClient = nullptr;
    DaemonApi *m_daemonApi = nullptr;
    BackendStatusViewModel *m_backendStatusViewModel = nullptr;
    AppState *m_appState = nullptr;
    SettingsViewModel *m_settingsViewModel = nullptr;
    QString m_settingsFilePath;                          ///< 设置文件路径（空串用默认路径）
    FavoriteNodeImportExportService *m_favoriteNodeImportExportService = nullptr;
    FavoriteNodeViewModel *m_favoriteNodeViewModel = nullptr;
    ImportNodesViewModel *m_importNodesViewModel = nullptr;
    NodeLatencyTester *m_nodeLatencyTester = nullptr;
    LogViewModel *m_logViewModel = nullptr;
    bineasytier::log::SqliteLogTap *m_logTap = nullptr;
    bool m_logWired = false;
    StatusMonitor *m_statusMonitor = nullptr;
    VpnRuntimeService *m_vpnRuntimeService = nullptr;
    CredentialService *m_credentialService = nullptr;
    CredentialViewModel *m_credentialViewModel = nullptr;
    DangerousOperationService *m_dangerousOperationService = nullptr;
    ConfigCommandService *m_configCommandService = nullptr;
    ConfigImportExportService *m_configImportExportService = nullptr;
    ConfigListModel *m_configListModel = nullptr;
    ConfigFilterProxyModel *m_configFilterProxyModel = nullptr;
    ConfigEditorViewModel *m_configEditorViewModel = nullptr;
    NetworkPageViewModel *m_networkPageViewModel = nullptr;
    ClipboardConfigWatcher *m_clipboardConfigWatcher = nullptr;
    FontHelper *m_fontHelper = nullptr;
    UpdateCheckService *m_updateCheckService = nullptr;
    LanguageController *m_languageController = nullptr;
    SystemTrayManager *m_systemTrayManager = nullptr;
    bool m_daemonServiceEnsureAttempted = false;
    /// 退出提示与后端服务引导下沉后的策略对象
    bineasytier::app::ExitPromptPolicy m_exitPromptPolicy;
    bineasytier::platform::DaemonServiceBootstrapper m_serviceBootstrapper;
};
