/**
 * @file NetworkPageViewModel.h
 * @brief 网络页面 ViewModel，协调配置列表、编辑器、VPN 运行服务和页面状态
 *
 * 页面状态只有一份：当前选择（实例名 + 运行态 + 安全模式）。
 * 其余 Q_PROPERTY —— 是否在运行、是否过渡中、该显示编辑器还是运行态 ——
 * 全部由它派生，因此不存在「缓存字段忘了同步」这类不一致。
 */
#pragma once

#include <QObject>
#include <QString>

#include "config/ConfigRunState.h"

class BackendStatusViewModel;
class ConfigEditorViewModel;
class ConfigListModel;
class VpnRuntimeService;

/**
 * @brief 网络页面协调 ViewModel：聚合配置列表/编辑器/VPN 运行服务，管理页面状态切换
 */
class NetworkPageViewModel : public QObject
{
    Q_OBJECT
    /// 当前选中的配置实例名称
    Q_PROPERTY(QString currentInstanceName READ currentInstanceName NOTIFY currentInstanceNameChanged FINAL)
    /// 当前选中的配置是否正在运行（由运行态派生）
    Q_PROPERTY(bool currentInstanceRunning READ currentInstanceRunning NOTIFY currentInstanceRunningChanged FINAL)
    /// 当前选中实例的完整运行状态（ConfigRunState 整数值：0=Stopped,1=Starting,2=Running,3=Stopping,4=Error）
    Q_PROPERTY(int currentInstanceRunState READ currentInstanceRunState NOTIFY currentInstanceRunStateChanged FINAL)
    /// 是否处于启动/停止过渡中（由运行态派生，用于禁用编辑与重复操作）
    Q_PROPERTY(bool currentInstanceBusy READ currentInstanceBusy NOTIFY currentInstanceRunStateChanged FINAL)
    /// 当前选中实例是否启用安全模式（凭据管理/签发等能力的前置条件）
    Q_PROPERTY(bool currentInstanceSecureMode READ currentInstanceSecureMode NOTIFY currentInstanceSecureModeChanged FINAL)
    /// 是否展示编辑器界面（无选中实例 或 选中实例未运行）
    Q_PROPERTY(bool showEditor READ showEditor NOTIFY pageStateChanged FINAL)
    /// 是否展示运行时状态界面（有选中实例且正在运行）
    Q_PROPERTY(bool showRuntimeStatus READ showRuntimeStatus NOTIFY pageStateChanged FINAL)

public:
    /**
     * @brief 构造网络页面 ViewModel
     * @param configListModel 配置列表模型
     * @param configEditorViewModel 配置编辑器 ViewModel
     * @param vpnRuntimeService VPN 运行服务（启动/停止/状态查询的唯一入口）
     * @param backendStatusViewModel 后端状态 ViewModel
     * @param parent 父 QObject
     */
    explicit NetworkPageViewModel(ConfigListModel *configListModel,
                                  ConfigEditorViewModel *configEditorViewModel,
                                  VpnRuntimeService *vpnRuntimeService,
                                  BackendStatusViewModel *backendStatusViewModel,
                                  QObject *parent = nullptr);

    QString currentInstanceName() const;
    bool currentInstanceRunning() const;
    int currentInstanceRunState() const;
    bool currentInstanceBusy() const;
    bool currentInstanceSecureMode() const;
    bool showEditor() const;
    bool showRuntimeStatus() const;

public slots:
    /// 重新读取选中实例的运行状态（由配置状态变更信号触发）
    void refreshRunning();
    /// 配置真正删除成功后清空当前选择（由 configDeleted 信号触发）
    void handleConfigDeleted(const QString &instanceName);

public:
    /// 选中一个配置实例：加载编辑器并刷新页面状态
    Q_INVOKABLE void selectConfig(const QString &instanceName);
    /// 清空当前选中（外部实例从 daemon 消失时使用，避免残留指向已移除实例）
    Q_INVOKABLE void clearSelection();
    /// 创建新配置并自动选中
    Q_INVOKABLE QString createConfig();
    /// 删除指定配置（实际清空由 handleConfigDeleted 完成）
    Q_INVOKABLE void deleteConfig(const QString &instanceName);
    /// 重命名指定配置的显示名称
    Q_INVOKABLE void renameConfig(const QString &instanceName, const QString &newDisplayName);
    /// 启动指定配置（自动选中后调用 VpnRuntimeService::startConfig）
    Q_INVOKABLE void startConfig(const QString &instanceName);
    /// 停止指定配置（自动选中后调用 VpnRuntimeService::stopConfig）
    Q_INVOKABLE void stopConfig(const QString &instanceName);
    /// 从文件导入配置
    Q_INVOKABLE void importConfigFile(const QString &filePath);
    /// 从 bin:// URL 导入配置
    Q_INVOKABLE void importConfigUrl(const QString &url);

signals:
    /// 当前选中实例名称变化时发射
    void currentInstanceNameChanged();
    /// 当前选中实例「是否在运行」变化时发射
    void currentInstanceRunningChanged();
    /// 当前选中实例完整运行状态变化时发射
    void currentInstanceRunStateChanged();
    /// 当前选中实例安全模式开关变化时发射
    void currentInstanceSecureModeChanged();
    /// 编辑器/运行时页面切换时发射
    void pageStateChanged();

private:
    /// 页面当前选择：实例名 + 运行态 + 安全模式，其余属性全部由它派生
    struct Selection {
        QString instanceName;
        ConfigRunState runState = ConfigRunState::Stopped;
        bool secureMode = false;
    };

    /// 保留当前选中项，重新读取它的运行态与安全模式
    Selection probeSelection() const;
    /// 编辑器换了实例或改了安全模式：连带选中项一起重新取快照
    void syncFromEditor();
    /// 采纳新快照，只广播真正变化的部分
    void adoptSelection(const Selection &next);

    bool running() const;

    ConfigListModel *m_configListModel = nullptr;               ///< 配置列表模型（非所有权）
    ConfigEditorViewModel *m_configEditorViewModel = nullptr;   ///< 配置编辑器（非所有权）
    VpnRuntimeService *m_vpnRuntimeService = nullptr;           ///< VPN 运行服务（非所有权）
    BackendStatusViewModel *m_backendStatusViewModel = nullptr; ///< 后端状态（非所有权）
    Selection m_selection;                                      ///< 页面当前选择
};
