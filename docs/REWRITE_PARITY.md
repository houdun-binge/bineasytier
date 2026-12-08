# BinEasytierUI v2 迁移归档与接口冻结基线

> **状态：迁移已完成并归档。**
> - v2 已成为共享前端唯一入口：`main.cpp` 默认加载 `MainV2.qml`，
>   legacy `Main.qml` 与 `BINEASYTIER_UI_V2` 环境开关已移除。
> - `ThirdParty/SWB-QML-UI` 已从构建中移除（不再 `add_subdirectory`），
>   全部控件由自研 BinEasytierUI 层（`src/qml/ui/`）提供；目录仅作历史参考保留。
> - 基线 tag `v1.0.2-base`（8e574d4），备份分支 `legacy-ui`（历史回溯用）。

## 一、接口冻结面（import BinEasyTier 的 16 个 QML 单例）

注册于 `src/app/QmlSingletonRegistrar.cpp`。以下签名是 QML 层依赖的对外契约，
任何增删改属性/方法/信号都视为破坏冻结（新增走评审追加，不改动既有项）。

### AppState
- `homeDirectory: QString` (CONSTANT)
- `showError(message)`

### ConfigListModel
- `runningCount: int` / `count: int`
- `refresh()`, `createNewConfig()`, `deleteConfig(instanceName)`, `renameConfig(instanceName, newDisplayName)`
- `importConfigFile(filePath)`, `importConfigUrl(url)`, `exportConfigFile(instanceName, filePath)`, `exportConfigUrl(instanceName)`
- `isExternal(instanceName)`, `isLocalInstance(instanceName)`

### ConfigFilterProxyModel
- `searchText` / `stateFilter` / `tagFilter` (读写) / `count: int` / `hasActiveFilter: bool` / `tagFacets: QVariantList`
- `clearFilters()`

### ConfigEditorViewModel
- 会话：`currentInstanceName`, `hasUnsavedChanges`, `errorMessages: QStringList`, `formSections: QVariantList`
- 全部 45 个配置字段双向绑定属性（displayName/hostname/networkName/networkSecret/dhcp/ipv4/latencyFirst/privateMode/servers/enableEncryption/encryptionAlgorithm/noTun/mtu/listenAddresses/proxyNetworks/customRoutes/enableKcpProxy/disableKcpInput/enableQuicProxy/disableQuicInput/disableRelayKcp/disableRelayQuic/enableRelayForeignNetworkKcp/enableRelayForeignNetworkQuic/disableUdpHolePunching/disableTcpHolePunching/disableUpnp/needP2p/lazyP2p/p2pOnly/disableP2p/disableSymHolePunching/relayAllPeerRpc/bindDevice/multiThread/useSmoltcp/enableIpv6/devName/enableExitNode/systemForwarding/acceptDns/defaultProtocol/exitNodes/enableForeignNetworkWhitelist/foreignNetworkWhitelist/secureModeEnabled/localPrivateKey/credentialFile）
- `generateRandomPrivateKey()`, `derivePublicKey()`, `toLocalFilePath(urlOrPath)`
- `loadConfig(instanceName)`, `save()`, `cancel()`, `clear()`, `flushAutoSave()`, `resetToDefaults()`
- `fieldValue(key)`, `setFieldValue(key, value)`

### NetworkPageViewModel
- `currentInstanceName`, `currentInstanceRunning`, `currentInstanceRunState`, `currentInstanceBusy`, `currentInstanceSecureMode`, `showEditor`, `showRuntimeStatus`
- `selectConfig(instanceName)`, `clearSelection()`, `createConfig()`, `deleteConfig(instanceName)`, `renameConfig(instanceName, newDisplayName)`, `startConfig(instanceName)`, `stopConfig(instanceName)`, `importConfigFile(filePath)`, `importConfigUrl(url)`

### SettingsViewModel
- `autoStart`, `autoReconnect`, `autoReconnectBusy`, `autoCheckUpdates`, `updateCheckBusy`, `showExitPrompt`, `hideServerNodes`, `logLevel: int`, `maxLogEntries: int`, `themeMode: QString`, `uiMaterial: QString`, `language: QString`, `frontendVersion` (CONSTANT), `easyTierVersion` (CONSTANT)
- `load()`, `save()`, `refreshAutoReconnect()`, `setAutoReconnectEnabled(enabled)`, `setAutoStart(enabled) → bool`, `refreshAutoStart()`, `checkForUpdates()`

### FavoriteNodeViewModel
- `count: int`
- `loadNodes()`, `addNode(name, uri, publicKey)`, `updateNode(id, name, uri, publicKey)`, `removeNode(id)`, `clearAll()`
- `importNodesFromFile(fileUrl)`, `importNodesFromUrl(url)`, `exportNodesToFile(fileUrl)`
- `uriExists(uri, excludeId)`, `uriAt(row)`

### ImportNodesViewModel
- `count: int`; `reload()`, `setChecked(row, checked)`, `selectedNodes()`

### NodeLatencyTester
- `testing: bool`; `isTestable(uri)`, `testNode(uri)`, `cancelAll()`
- 信号：`testFinished(uri, ok, latencyMs, message)`、`errorOccurred(message)`

### LogViewModel
- `count: int`; `loadLogs()`, `clearLogs()`

### BackendStatusViewModel
- `connected`, `connecting`, `statusText`; `reconnect()`

### VpnRuntimeService
- `activeInstanceName`, `nodeInfoModel: NodeInfoModel*`, `daemonLogModel: DaemonLogModel*`
- `exportLog(filePath) → bool`

### CredentialViewModel
- `busy`, `generating`, `listing`, `mutating`, `fetchingSecret`, `editSecretReady`, `credentialListModel: CredentialListModel*`
- `generateCredential(instanceName, …)`, `prepareEdit(instanceName, credentialId)`, `listCredentials(instanceName)`, `upsertCredential(instanceName, …)`, `revokeCredential(instanceName, …)`

### DangerousOperationViewModel（= DangerousOperationService）
- `busy`, `daemonInstalled`, `daemonOperationEnabled`
- `refreshDaemonStatus()`, `performDaemonOperation()`, `clearAllData()`
- 信号：`operationFinished(success, message)`

### FontHelper / LanguageController
- `FontHelper.smallFont: QFont`
- `LanguageController.language`, `availableLanguages`, `setLanguage(value)`

## 二、页面功能 Parity（迁移结果归档）

迁移目标已全部达成，以下为各页面的最终实现承载（含迁移期间新增的 v2 增强）：

| 页面 | 载体 | v2 增强 |
|---|---|---|
| 主壳 | `MainV2.qml`（无边框 + 自绘标题栏 + Win11 圆角） | 主题/材质跟随设置、可折叠侧边栏 |
| 网络总览 | `NetworkOverview.qml` | 卡片实时收发速率、特征标签 +N 折叠 |
| 网络详情 | `NetworkPage.qml` + `InstanceList.qml` | 紧凑实例行（状态点 + IP/节点/延迟副行） |
| 配置编辑 | `ConfigFormTab.qml` + `NetworkOptions.qml` | Schema 驱动表单、自动保存、`bin://` 导出 |
| 新建向导 | `NewNetworkWizard.qml` | 四步引导 + 高级折叠区（v2 新增） |
| 运行状态 | `NetworkRuningStatus.qml` | 流量曲线面板、节点三分段 + NAT 类型 |
| 收藏节点 | `FavoriteNodesPage.qml` | 并发测速着色、URL 导入 |
| 日志 | `LogPage.qml` | 等级过滤着色、导出 |
| 设置 | `SettingsPage.qml` | 三材质循环、三版本显示 |
| 凭据管理 | `CredentialManageDialog.qml` | 生成/列表/吊销/编辑密钥 |
| DDE 前端 | `src/qml/dde/**`（33 个 QML，DTK 直连） | 与共享前端业务层完全复用 |

回归保障：42 个自动化测试套件（单元 / ViewModel / QML 冒烟 / 布局探针 / 快照抓帧），
其中 12 个 QML 冒烟/快照直接加载 `MainV2.qml` 断言骨架与页面切换。

## 三、设计系统（迁移结果）

- `src/qml/ui/` 为 BinEasytierUI 唯一控件层：`theme/`（`BinEasytierTheme` token 单例，
  色彩/间距/圆角/字阶/动效/三材质）、`controls/`（17 个）、`primitives/`（13 个）、
  `shell/`（窗口壳、侧边栏、标题栏、状态栏）、`form/`。
- 深浅色 + 跟随系统、三材质（classic/glass/frost）由 token 派生属性驱动，
  既有消费点零改动覆盖。
- 任何新 primitive 在获得第二个使用者后落入 `ui/`，不再派生旧控件。
