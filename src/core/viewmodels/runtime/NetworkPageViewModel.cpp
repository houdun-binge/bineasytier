/**
 * @file NetworkPageViewModel.cpp
 * @brief NetworkPageViewModel 实现
 *
 * 所有入口最终都汇到 adoptSelection()：先算出完整选择（实例名 + 运行态 + 安全模式），
 * 与之比较后逐项广播。这样「选中 → 加载编辑器 → 刷新运行态」无论从哪条路径进来，
 * 页面看到的状态组合都是一致的。
 */
#include "NetworkPageViewModel.h"

#include "core/runtime/VpnRuntimeService.h"
#include "core/viewmodels/ConfigEditorViewModel.h"
#include "core/viewmodels/ConfigListModel.h"

NetworkPageViewModel::NetworkPageViewModel(ConfigListModel *configListModel,
                                           ConfigEditorViewModel *configEditorViewModel,
                                           VpnRuntimeService *vpnRuntimeService,
                                           BackendStatusViewModel *backendStatusViewModel,
                                           QObject *parent)
    : QObject(parent)
    , m_configListModel(configListModel)
    , m_configEditorViewModel(configEditorViewModel)
    , m_vpnRuntimeService(vpnRuntimeService)
    , m_backendStatusViewModel(backendStatusViewModel)
{
    if (m_configEditorViewModel) {
        // 换实例与改安全模式都只是「重新取一次快照」，两条信号共用一个槽
        connect(m_configEditorViewModel, &ConfigEditorViewModel::currentInstanceNameChanged,
                this, &NetworkPageViewModel::syncFromEditor);
        connect(m_configEditorViewModel, &ConfigEditorViewModel::secureModeEnabledChanged,
                this, &NetworkPageViewModel::syncFromEditor);
    }
    // 初始快照：装配时编辑器可能已经选好了实例，QML 首次绑定就该读到它
    syncFromEditor();

    // 注意：configStateChanged → refreshRunning 的连接统一由 AppServices 装配，
    // 且保证 ConfigListModel 先更新状态缓存、本 ViewModel 再刷新（避免读到旧状态）。
}

// ==================== 状态访问器：除选中项外全部派生 ====================

bool NetworkPageViewModel::running() const
{
    return configRunStateIsRunning(m_selection.runState);
}

QString NetworkPageViewModel::currentInstanceName() const { return m_selection.instanceName; }
bool NetworkPageViewModel::currentInstanceRunning() const { return running(); }
int NetworkPageViewModel::currentInstanceRunState() const { return static_cast<int>(m_selection.runState); }
bool NetworkPageViewModel::currentInstanceBusy() const { return configRunStateIsBusy(m_selection.runState); }
bool NetworkPageViewModel::currentInstanceSecureMode() const { return m_selection.secureMode; }
bool NetworkPageViewModel::showEditor() const { return m_selection.instanceName.isEmpty() || !running(); }
bool NetworkPageViewModel::showRuntimeStatus() const { return !m_selection.instanceName.isEmpty() && running(); }

// ==================== 快照采集与广播 ====================

NetworkPageViewModel::Selection NetworkPageViewModel::probeSelection() const
{
    Selection next = m_selection;  // 选中项由本类持有，只有 syncFromEditor 会替换它
    next.runState = m_configListModel ? m_configListModel->instanceState(next.instanceName)
                                      : ConfigRunState::Stopped;
    next.secureMode = m_configEditorViewModel && m_configEditorViewModel->secureModeEnabled();
    return next;
}

void NetworkPageViewModel::syncFromEditor()
{
    Selection next = probeSelection();
    if (m_configEditorViewModel)
        next.instanceName = m_configEditorViewModel->currentInstanceName();
    adoptSelection(next);
}

void NetworkPageViewModel::adoptSelection(const Selection &next)
{
    const Selection previous = m_selection;
    if (previous.instanceName == next.instanceName && previous.runState == next.runState
        && previous.secureMode == next.secureMode) {
        return;
    }

    m_selection = next;

    if (previous.instanceName != next.instanceName)
        emit currentInstanceNameChanged();

    if (previous.runState != next.runState) {
        emit currentInstanceRunStateChanged();
        // busy 由运行态派生，NOTIFY 就是 runStateChanged，不必单独发；
        // 「是否在运行」另有属性，只在真的翻转时通知
        if (configRunStateIsRunning(previous.runState) != configRunStateIsRunning(next.runState))
            emit currentInstanceRunningChanged();
    }

    if (previous.secureMode != next.secureMode)
        emit currentInstanceSecureModeChanged();

    // 编辑器/运行态的切换只看「实例名」与「是否在运行」两个因素
    if (previous.instanceName != next.instanceName
        || configRunStateIsRunning(previous.runState) != configRunStateIsRunning(next.runState)) {
        emit pageStateChanged();
    }

    // 有实例在运行就同步给运行服务：节点/日志页据此知道该展示谁的数据
    if (configRunStateIsRunning(next.runState) && m_vpnRuntimeService && !next.instanceName.isEmpty())
        m_vpnRuntimeService->setActiveInstanceName(next.instanceName);
}

void NetworkPageViewModel::refreshRunning()
{
    adoptSelection(probeSelection());
}

// ==================== 页面操作 ====================

void NetworkPageViewModel::selectConfig(const QString &instanceName)
{
    // 外部实例（daemon 中存在但本地配置列表里没有）没有仓库记录：
    // 加载会让编辑器报错并把自己重置成空白，因此跳过加载
    const bool external = m_configListModel && m_configListModel->isExternal(instanceName);
    if (!external && m_configEditorViewModel)
        m_configEditorViewModel->loadConfig(instanceName);  // 内部会触发 syncFromEditor

    // 外部实例不经编辑器，选中项要在这里显式落地
    Selection next = probeSelection();
    next.instanceName = instanceName;
    adoptSelection(next);
}

void NetworkPageViewModel::clearSelection()
{
    // 无选中即无运行：运行态一并归零，避免留下「没选中却在运行」的状态
    adoptSelection(Selection{});
}

QString NetworkPageViewModel::createConfig()
{
    if (!m_configListModel)
        return {};
    const QString instanceName = m_configListModel->createNewConfig();
    if (!instanceName.isEmpty())
        selectConfig(instanceName);
    return instanceName;
}

void NetworkPageViewModel::deleteConfig(const QString &instanceName)
{
    // 仅转发删除请求：运行中的配置要先停止、真正删除后才清空页面选择，
    // 因此清空由 handleConfigDeleted(configDeleted 信号) 负责
    if (m_configListModel)
        m_configListModel->deleteConfig(instanceName);
}

void NetworkPageViewModel::handleConfigDeleted(const QString &instanceName)
{
    if (instanceName != m_selection.instanceName)
        return;

    // 配置已从仓库删除：丢弃编辑快照（不刷写待保存修改，避免"复活"配置），再清空选择
    if (m_configEditorViewModel)
        m_configEditorViewModel->discardAndClear();
    adoptSelection(Selection{});
}

void NetworkPageViewModel::renameConfig(const QString &instanceName, const QString &newDisplayName)
{
    if (m_configListModel)
        m_configListModel->renameConfig(instanceName, newDisplayName);
}

void NetworkPageViewModel::startConfig(const QString &instanceName)
{
    selectConfig(instanceName);
    if (m_vpnRuntimeService)
        m_vpnRuntimeService->startConfig(instanceName);
}

void NetworkPageViewModel::stopConfig(const QString &instanceName)
{
    selectConfig(instanceName);
    if (m_vpnRuntimeService)
        m_vpnRuntimeService->stopConfig(instanceName);
}

void NetworkPageViewModel::importConfigFile(const QString &filePath)
{
    if (m_configListModel)
        m_configListModel->importConfigFile(filePath);
}

void NetworkPageViewModel::importConfigUrl(const QString &url)
{
    if (m_configListModel)
        m_configListModel->importConfigUrl(url);
}
