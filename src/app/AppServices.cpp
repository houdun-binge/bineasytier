/**
 * @file AppServices.cpp
 * @brief AppServices 实现
 *
 * 装配分三步，顺序即依赖顺序：
 *   1. buildDaemonLayer  —— daemon IPC，后面所有服务都靠它
 *   2. buildBaseServices —— 状态 / 设置 / 语言 / 字体 / 托盘，以及全局通知连线
 *   3. buildDataLayer    —— 仓储、核心服务、ViewModel，要求数据库连接有效
 * 最后按语言切换补齐需要重翻译的界面部件。
 */
#include "AppServices.h"

#include "core/config/ConfigCommandService.h"
#include "core/config/ConfigImportExportService.h"
#include "core/credential/CredentialService.h"
#include "core/settings/DangerousOperationService.h"
#include "core/favorite/FavoriteNodeImportExportService.h"
#include "core/logging/SqliteLogTap.h"
#include "core/nettools/NodeLatencyTester.h"
#include "core/runtime/VpnRuntimeService.h"
#include "core/settings/UpdateCheckService.h"
#include "log/LogBus.h"
#include "sqlite_repository/FavoriteNodeRepository.h"
#include "sqlite_repository/LogRepository.h"
#include "sqlite_repository/NetworkConfigRepository.h"
#include "daemon_service/DaemonApi.h"
#include "daemon_service/DaemonClient.h"
#include "system_tray/SystemTrayManager.h"
#include "system_tray/TrayMessageBus.h"
#include "platform/DaemonRegisterHelper.h"
#include "platform/DaemonServicePrompt.h"
#include "platform/FontHelper.h"
#include "platform/MessagePrompt.h"
#include "core/viewmodels/AppState.h"
#include "core/viewmodels/ConfigEditorViewModel.h"
#include "LanguageController.h"
#include "core/viewmodels/ConfigFilterProxyModel.h"
#include "core/viewmodels/ConfigListModel.h"
#include "core/viewmodels/credential/CredentialViewModel.h"
#include "core/viewmodels/FavoriteNodeViewModel.h"
#include "core/viewmodels/LogViewModel.h"
#include "core/viewmodels/SettingsViewModel.h"
#include "core/viewmodels/nodes/ImportNodesViewModel.h"
#include "core/viewmodels/runtime/BackendStatusViewModel.h"
#include "core/viewmodels/runtime/NetworkPageViewModel.h"
#include "core/runtime/StatusMonitor.h"

#include <QCoreApplication>
#include <QQmlApplicationEngine>
#include <QUrl>

AppServices::AppServices(const QSqlDatabase &database,
                         QQmlApplicationEngine *engine,
                         DaemonConnectionMode daemonConnectionMode,
                         QObject *parent)
    : QObject(parent)
    , m_engine(engine)
{
    buildDaemonLayer(daemonConnectionMode);
    buildBaseServices();
    if (database.isValid())
        buildDataLayer(database);
    wireTranslationRefresh();

    if (daemonConnectionMode == ConnectToDaemon)
        m_settingsViewModel->checkForUpdatesOnStartup();
}

void AppServices::buildDaemonLayer(DaemonConnectionMode daemonConnectionMode)
{
    QObject *parentObject = serviceParent();

    m_daemonClient = new DaemonClient(parentObject);
    if (daemonConnectionMode == ConnectToDaemon)
        m_daemonClient->connectToDaemon(QStringLiteral("binet-daemon.sock"));
    m_daemonApi = new DaemonApi(m_daemonClient, parentObject);
    m_backendStatusViewModel = new BackendStatusViewModel(m_daemonClient, parentObject);
}

void AppServices::buildBaseServices()
{
    QObject *parentObject = serviceParent();

    m_appState = new AppState(parentObject);
    m_updateCheckService = new UpdateCheckService(parentObject);
    // 设置 ViewModel：直接协调本地设置、daemon 自动回连与版本更新检查
    m_settingsViewModel = new SettingsViewModel(m_daemonApi, m_updateCheckService, QString(), parentObject);
    // 语言控制器：构造时按持久化语言安装翻译器（早于 engine.load，首帧即正确语言）
    m_languageController = new LanguageController(m_engine, m_settingsViewModel, parentObject);
    m_fontHelper = new FontHelper(parentObject);
    m_systemTrayManager = new SystemTrayManager(parentObject);
    // 托盘需要立即显示 daemon 初始状态，后续变化在 wireRuntime() 中持续同步
    m_systemTrayManager->setDaemonConnectionState(m_daemonClient->connectionState());

    wireNotifications();

    // daemon 连上后查一次自动回连的后端状态
    QObject::connect(m_daemonClient, &DaemonClient::connectionStateChanged,
                     m_settingsViewModel, [this](DaemonClient::ConnectionState state) {
                         if (state == DaemonClient::ConnectionState::Connected)
                             m_settingsViewModel->refreshAutoReconnect();
                     });

    // 托盘退出请求 → 由 AppServices 编排退出提示策略
    QObject::connect(m_systemTrayManager, &SystemTrayManager::quitRequestedByUser,
                     this, &AppServices::handleUserQuitRequest);
}

void AppServices::buildDataLayer(const QSqlDatabase &database)
{
    QObject *parentObject = serviceParent();

    m_configRepository = new NetworkConfigRepository(database, parentObject);
    m_favoriteNodeRepository = new FavoriteNodeRepository(database, parentObject);
    m_logRepository = new LogRepository(database, parentObject);

    // ---- 收藏节点与节点拨测 ----
    m_favoriteNodeImportExportService = new FavoriteNodeImportExportService(m_favoriteNodeRepository, parentObject);
    m_favoriteNodeViewModel = new FavoriteNodeViewModel(m_favoriteNodeRepository,
                                                        m_favoriteNodeImportExportService,
                                                        parentObject);
    m_importNodesViewModel = new ImportNodesViewModel(m_favoriteNodeViewModel, parentObject);
    m_nodeLatencyTester = new NodeLatencyTester(parentObject);
    wireFavoriteNodeNotifications();

    // ---- 日志：模型 + 落库消费端 ----
    m_logViewModel = new LogViewModel(m_logRepository, parentObject);
    // 日志消费端不挂在对象树上：生命周期由 AppServices 独占，
    // 挂在 parent 下反而会与总线挂接状态产生竞态。
    m_logTap = new binet::log::SqliteLogTap(m_logRepository);

    // ---- 运行时：状态监视与 VPN 运行服务 ----
    m_statusMonitor = new StatusMonitor(parentObject);
    m_vpnRuntimeService = new VpnRuntimeService(m_daemonClient, m_daemonApi,
                                                m_configRepository, m_statusMonitor,
                                                parentObject);

    // ---- 临时凭证：签发安全模式临时节点密钥 ----
    m_credentialService = new CredentialService(m_daemonApi, parentObject);
    m_credentialViewModel = new CredentialViewModel(m_credentialService, parentObject);

    // ---- 危险操作：后端安装/卸载与全量数据清空 ----
    m_dangerousOperationService = new DangerousOperationService(m_vpnRuntimeService,
                                                                m_configRepository,
                                                                m_favoriteNodeRepository,
                                                                m_logRepository,
                                                                QString(),
                                                                parentObject);
    // 清空全部数据成功后退出应用（信号方式便于测试）
    QObject::connect(m_dangerousOperationService, &DangerousOperationService::quitRequested,
                     this, []() { QCoreApplication::quit(); });

    // ---- 配置：命令/导入导出、列表、筛选、编辑器、页面协调 ----
    m_configCommandService = new ConfigCommandService(m_configRepository, parentObject);
    m_configImportExportService = new ConfigImportExportService(m_configRepository, m_daemonApi, parentObject);
    m_configListModel = new ConfigListModel(m_configCommandService, m_configImportExportService, parentObject);
    m_configFilterProxyModel = new ConfigFilterProxyModel(parentObject);
    m_configFilterProxyModel->setSourceModel(m_configListModel);
    m_configEditorViewModel = new ConfigEditorViewModel(m_configCommandService, parentObject);
    m_networkPageViewModel = new NetworkPageViewModel(m_configListModel, m_configEditorViewModel,
                                                      m_vpnRuntimeService, m_backendStatusViewModel,
                                                      parentObject);

    wireLogging();
    wireRuntime();
    wireConfigCoordination();
}

void AppServices::wireTranslationRefresh()
{
    // 语言切换后重建配置编辑器的表单元数据缓存（编辑器未创建时跳过）
    if (m_configEditorViewModel) {
        QObject::connect(m_languageController, &LanguageController::retranslated,
                         m_configEditorViewModel, &ConfigEditorViewModel::refreshFormSections);
    }
    // 托盘菜单/提示与底部状态栏文案随语言即时刷新
    QObject::connect(m_languageController, &LanguageController::retranslated,
                     m_systemTrayManager, &SystemTrayManager::retranslateTray);
    QObject::connect(m_languageController, &LanguageController::retranslated,
                     m_backendStatusViewModel, &BackendStatusViewModel::refreshTranslations);
}

AppState *AppServices::appState() const { return m_appState; }
SettingsViewModel *AppServices::settingsViewModel() const { return m_settingsViewModel; }
FavoriteNodeViewModel *AppServices::favoriteNodeViewModel() const { return m_favoriteNodeViewModel; }
LogViewModel *AppServices::logViewModel() const { return m_logViewModel; }
FontHelper *AppServices::fontHelper() const { return m_fontHelper; }
ConfigListModel *AppServices::configListModel() const { return m_configListModel; }
ConfigFilterProxyModel *AppServices::configFilterProxyModel() const { return m_configFilterProxyModel; }
ConfigEditorViewModel *AppServices::configEditorViewModel() const { return m_configEditorViewModel; }
NetworkPageViewModel *AppServices::networkPageViewModel() const { return m_networkPageViewModel; }
BackendStatusViewModel *AppServices::backendStatusViewModel() const { return m_backendStatusViewModel; }
ImportNodesViewModel *AppServices::importNodesViewModel() const { return m_importNodesViewModel; }

NodeLatencyTester *AppServices::nodeLatencyTester() const { return m_nodeLatencyTester; }
VpnRuntimeService *AppServices::vpnRuntimeService() const { return m_vpnRuntimeService; }
CredentialService *AppServices::credentialService() const { return m_credentialService; }
CredentialViewModel *AppServices::credentialViewModel() const { return m_credentialViewModel; }
DangerousOperationService *AppServices::dangerousOperationService() const { return m_dangerousOperationService; }
DaemonClient *AppServices::daemonClient() const { return m_daemonClient; }
DaemonApi *AppServices::daemonApi() const { return m_daemonApi; }
SystemTrayManager *AppServices::systemTrayManager() const { return m_systemTrayManager; }
LanguageController *AppServices::languageController() const { return m_languageController; }

QObject *AppServices::serviceParent() const
{
    // 优先使用 QML 引擎作为父对象，确保服务对象生命周期与 QML 引擎绑定
    return m_engine ? static_cast<QObject *>(m_engine) : const_cast<AppServices *>(this);
}

void AppServices::wireLogging()
{
    if (!m_logTap || !m_settingsViewModel || m_logWired)
        return;
    m_logWired = true;

    const int limit = m_settingsViewModel->maxLogEntries();
    m_logTap->setMaxEntries(limit);
    if (m_logViewModel)
        m_logViewModel->setMaxEntries(limit);

    binet::log::bus::setThreshold(binet::log::severityFromLegacy(m_settingsViewModel->logLevel()));

    // 挂接之前总线已接收过启动阶段（main 与装配期）的记录，这些还没落库。
    // 先取快照、再挂接、最后补写，既不会漏也不会与后续实时写入重复。
    const QVector<binet::log::Record> early = binet::log::bus::recent(64);
    binet::log::bus::detach(m_logTap);
    binet::log::bus::attach(m_logTap);
    for (const binet::log::Record &record : early)
        m_logTap->onRecord(record);

    // 设置变更时同步到总线与消费端
    QObject::connect(m_settingsViewModel, &SettingsViewModel::logLevelChanged,
                     this, [this]() {
                         binet::log::bus::setThreshold(
                             binet::log::severityFromLegacy(m_settingsViewModel->logLevel()));
                     });
    QObject::connect(m_settingsViewModel, &SettingsViewModel::maxLogEntriesChanged,
                     this, [this]() {
                         const int next = m_settingsViewModel->maxLogEntries();
                         m_logTap->setMaxEntries(next);
                         if (m_logViewModel)
                             m_logViewModel->setMaxEntries(next);
                     });
}

void AppServices::wireNotifications()
{
    if (!m_appState)
        return;

    QObject::connect(m_appState, &AppState::errorOccurred,
                     this, [](const QString &message) {
                         binet::tray::error(QStringLiteral("错误"), message);
                     });
}

void AppServices::wireFavoriteNodeNotifications()
{
    if (!m_favoriteNodeViewModel)
        return;

    QObject::connect(m_favoriteNodeViewModel, &FavoriteNodeViewModel::importCompleted,
                     this, [](int importedCount, int skippedCount) {
                         binet::tray::info(
                             QStringLiteral("节点导入完成"),
                             QStringLiteral("已导入 %1 个节点，跳过 %2 个节点").arg(importedCount).arg(skippedCount));
                     });
    QObject::connect(m_favoriteNodeViewModel, &FavoriteNodeViewModel::exportCompleted,
                     this, []() {
                         binet::tray::info(QStringLiteral("节点导出完成"),
                                           QStringLiteral("收藏节点已导出"));
                     });
}

namespace {

/// 运行时连线的公共前提：这几个对象缺一个，后面的 connect 都会是空目标
bool runtsReady(const VpnRuntimeService *runtime, const AppState *state,
                const ConfigListModel *list, const NetworkPageViewModel *page)
{
    return runtime && state && list && page;
}

}  // namespace

void AppServices::wireRuntime()
{
    if (!runtsReady(m_vpnRuntimeService, m_appState, m_configListModel, m_networkPageViewModel))
        return;

    wireRuntimeSettings();
    wireDaemonState();
    wireConfigLifecycle();
    wireInstanceSelection();
}

void AppServices::wireRuntimeSettings()
{
    if (!m_settingsViewModel || !m_vpnRuntimeService)
        return;

    // 「隐藏服务节点」只影响运行状态 UI 展示，作用于 VPN 运行服务的节点信息模型
    m_vpnRuntimeService->setHideServerNodes(m_settingsViewModel->hideServerNodes());
    QObject::connect(m_settingsViewModel, &SettingsViewModel::hideServerNodesChanged,
                     m_vpnRuntimeService, [this]() {
                         m_vpnRuntimeService->setHideServerNodes(m_settingsViewModel->hideServerNodes());
                     });
}

void AppServices::wireDaemonState()
{
    // daemon 状态变化 → 托盘图标优先级（红/普通/绿）
    QObject::connect(m_daemonClient, &DaemonClient::connectionStateChanged,
                     m_systemTrayManager, &SystemTrayManager::setDaemonConnectionState);

    // 断开后尝试拉起系统服务（整个生命周期最多一次，由 ensureDaemonServiceOnce 自己兜住）
    QObject::connect(m_daemonClient, &DaemonClient::connectionStateChanged,
                     this, [this](DaemonClient::ConnectionState state) {
                         if (state == DaemonClient::ConnectionState::Disconnected)
                             ensureDaemonServiceOnce();
                     });
}

void AppServices::wireConfigLifecycle()
{
    // 运行中的配置数 → 托盘标题里的统计
    QObject::connect(m_vpnRuntimeService, &VpnRuntimeService::configStateChanged,
                     m_systemTrayManager, &SystemTrayManager::setConfigRunState);
    // 停止失败 → 全局错误消息
    QObject::connect(m_vpnRuntimeService, &VpnRuntimeService::stopFailed,
                     m_appState, &AppState::showError);

    // 列表请求停止 → 运行服务
    QObject::connect(m_configListModel, &ConfigListModel::requestStopConfig,
                     m_vpnRuntimeService, &VpnRuntimeService::stopConfig);
    // 配置删除 → 清理对应 controller
    QObject::connect(m_configListModel, &ConfigListModel::configDeleted,
                     m_vpnRuntimeService, &VpnRuntimeService::cleanupController);
    // 配置新建/导入 → 同步本地 controller，与数据库配置集合保持一致
    QObject::connect(m_configListModel, &ConfigListModel::configCreated,
                     m_vpnRuntimeService, &VpnRuntimeService::ensureLocalController);

    // 状态变化 → 列表卡片显示状态。先于下面的页面刷新，保证页面读到已更新的缓存。
    QObject::connect(m_vpnRuntimeService, &VpnRuntimeService::configStateChanged,
                     m_configListModel, &ConfigListModel::onRunningStateChanged);
    // 心跳统计（IP / 节点数 / 延迟）→ 列表卡片副行
    QObject::connect(m_vpnRuntimeService, &VpnRuntimeService::instanceStatsChanged,
                     m_configListModel, &ConfigListModel::onInstanceStatsChanged);
    // 状态变化 → 页面 ViewModel 刷新当前实例
    QObject::connect(m_vpnRuntimeService, &VpnRuntimeService::configStateChanged,
                     m_networkPageViewModel, &NetworkPageViewModel::refreshRunning);
}

void AppServices::wireInstanceSelection()
{
    // 外部实例增减 → 列表尾部追加或移除条目
    QObject::connect(m_vpnRuntimeService, &VpnRuntimeService::externalInstancesChanged,
                     m_configListModel, &ConfigListModel::onExternalInstancesChanged);

    // 当前选中的外部实例消失 → 清空选中，避免右侧残留失效实例
    QObject::connect(m_vpnRuntimeService, &VpnRuntimeService::externalInstancesChanged,
                     this, [this](const QStringList &instanceNames) {
                         const QString current = m_networkPageViewModel->currentInstanceName();
                         if (current.isEmpty())
                             return;
                         // 本地配置不受外部实例集合变化影响
                         if (m_configListModel->isLocalInstance(current))
                             return;
                         if (!instanceNames.contains(current))
                             m_networkPageViewModel->clearSelection();
                     });
}

void AppServices::wireConfigCoordination()
{
    if (!m_configListModel || !m_configEditorViewModel || !m_networkPageViewModel)
        return;

    // 配置重命名成功后：同步编辑器共享快照的显示名称，
    // 避免用户随后修改其他字段触发完整保存时，把旧显示名覆盖回去。
    QObject::connect(m_configListModel, &ConfigListModel::configRenamed,
                     m_configEditorViewModel, &ConfigEditorViewModel::syncDisplayName);

    // 配置真正从仓库删除成功后（含运行中先停止后删除）：再清空页面选择。
    // 编辑器使用"丢弃式清空"，不刷写待保存修改，避免把已删除配置重新保存回仓库。
    QObject::connect(m_configListModel, &ConfigListModel::configDeleted,
                     m_networkPageViewModel, &NetworkPageViewModel::handleConfigDeleted);
}

void AppServices::ensureDaemonServiceOnce()
{
    if (m_daemonServiceEnsureAttempted)
        return;
    m_daemonServiceEnsureAttempted = true;

    const auto action = DaemonRegisterHelper::requiredAction();
    if (action == DaemonRegisterHelper::RequiredAction::None ||
        action == DaemonRegisterHelper::RequiredAction::UnsupportedPlatform) {
        return;
    }

    // 后端程序不在位：说什么都无法继续，直接提示后退出
    if (action == DaemonRegisterHelper::RequiredAction::DaemonBinaryMissing) {
        binet::platform::showCritical(
            QStringLiteral("后端程序缺失"),
            binet::platform::describeMissingDaemonBinary(DaemonRegisterHelper::daemonBinaryPath()));
        QCoreApplication::quit();
        return;
    }

    // 提示文案按平台区分（Windows 服务 / systemd unit），由平台层提供
    if (!binet::platform::askConfirm(QStringLiteral("需要后端服务"),
                                     binet::platform::describeServiceRequirement(action), true)) {
        QCoreApplication::quit();
        return;
    }

    const auto result = DaemonRegisterHelper::ensureDaemonService();
    const bool failed = result == DaemonRegisterHelper::EnsureResult::RegisterFailed ||
                        result == DaemonRegisterHelper::EnsureResult::StartFailed;
    if (failed) {
        binet::platform::showCritical(QStringLiteral("后端服务启动失败"),
                                      binet::platform::describeServiceEnsureFailure());
        QCoreApplication::quit();
    }
}

void AppServices::setExitPromptHandler(ExitPromptHandler handler)
{
    m_exitPromptHandler = std::move(handler);
}

void AppServices::handleUserQuitRequest()
{
    if (!m_systemTrayManager)
        return;

    if (!m_settingsViewModel || !m_settingsViewModel->showExitPrompt()) {
        m_systemTrayManager->quitApplication();
        return;
    }

    const ExitPromptResult result = m_exitPromptHandler
        ? m_exitPromptHandler()
        : showExitPromptDialog();

    if (!result.confirmed)
        return;

    if (result.dontShowAgain)
        m_settingsViewModel->setShowExitPrompt(false);

    m_systemTrayManager->quitApplication();
}

AppServices::ExitPromptResult AppServices::showExitPromptDialog()
{
    const auto choice = binet::platform::askExitConfirmation();
    return ExitPromptResult{choice.confirmed, choice.dontShowAgain};
}
