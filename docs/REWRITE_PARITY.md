# BinEasytierUI v2 重写：功能 Parity 清单与接口冻结基线

> 基线：tag `v1.0.2-base`（8e574d4），备份分支 `legacy-ui`。
> 规则：UI 重写期间 **不改任何 ViewModel 的属性名 / 方法签名 / 信号名**；
> 新页面只换皮不换逻辑。每页迁移完成须逐项勾验本清单后才能删旧页。

## 一、接口冻结面（import BinEasyTier 的 16 个 QML 单例）

注册于 `src/app/QmlSingletonRegistrar.cpp`，签名提取自各头文件，
重写期间任何增删改属性/方法/信号都视为破坏冻结（确需新增走评审追加，不改动既有项）。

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
- `autoStart`, `autoReconnect`, `autoReconnectBusy`, `autoCheckUpdates`, `updateCheckBusy`, `showExitPrompt`, `hideServerNodes`, `logLevel: int`, `maxLogEntries: int`, `themeMode: QString`, `language: QString`, `frontendVersion` (CONSTANT), `easyTierVersion` (CONSTANT)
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

## 二、页面功能 Parity 清单

### 1. 主壳 Main.qml
- [ ] 无边框窗口壳 / 自绘标题栏（最小化 / 最大化 / 关闭）
- [ ] 全局错误 Toast（AppState.showError / onErrorOccurred）
- [ ] 深浅色主题切换（SettingsViewModel.themeMode）+ 跟随系统
- [ ] 语言切换热生效（LanguageController + TranslatorInstaller）
- [ ] 系统托盘联动：显示/隐藏主窗、退出确认（ExitPromptPolicy）

### 2. 网络总览 NetworkOverview（751 行）
- [x] 顶部统计卡：运行中 / 已停止 / 配置总数
- [x] 配置卡片网格（宽屏 3 列 / 常规 2 列，卡片高 178）
- [x] 关键字搜索 + 状态过滤 + 标签过滤（ConfigFilterProxyModel.searchText/stateFilter/tagFilter）
- [x] 标签 facets 展示（tagFacets），卡片最多 3 个标签折 +N
- [x] 12 种特征标签文案（私有/公开/低延迟/静态IP/KCP/QUIC/出口节点/免TUN/P2P关闭/仅P2P/未加密）
- [x] 卡片内联启动 / 停止（过渡态：启动中/停止中/运行错误/运行中·外部）
- [x] 卡片右键菜单：重命名 / 删除
- [x] 新建配置 / 导入（文件 + URL，ConfigUrlImportDialog）
  - v2 增强：新建走 NewNetworkWizard 四步向导（模式/参数/节点/确认，导入分支仍直达既有对话框）
- [x] 外部实例标识（isExternal）
- [x] v2 增强：卡片第三行运行中显示 ↓/↑ 实时收发速率（instanceTrafficChanged 接入）

### 3. 网络详情 NetworkPage + InstanceList
- [x] 总览/详情双模式切换（overviewMode）
- [x] 左列表 + 右详情布局，返回按钮
- [x] 列表选择、复制实例 IP、重命名、删除（二次确认）、启停
- [x] 导入失败错误提示（onImportFailed → AppState.showError）
- [x] 入口收拢：卡片点击 → enterDetail → selectConfig；运行中自动进 RuntimeStatus（showRuntimeStatus 分支），未运行进编辑器

### 4. 配置编辑 ConfigFormTab + NetworkOptions
- [ ] Schema 驱动表单渲染（formSections 分组）
- [ ] 未保存变更标记（hasUnsavedChanges）+ 自动保存（flushAutoSave）
- [ ] 校验错误展示（errorMessages）
- [ ] 私钥生成 / 公钥派生（BinEasytierKeyActions）
- [ ] 服务器列表 / 代理网络列表 / 自定义路由 / 监听地址可编辑列表
- [ ] 导出配置到 URL / 文件（NetworkOptions.exportToUrl/exportToFile）

### 5. 运行状态 NetworkRuningStatus
- [ ] 节点信息列表（nodeInfoModel，隐藏服务节点开关生效）
- [ ] 流量面板（TrafficPanel，BinEasytierFormat.bytes/rate）
- [ ] 启停控制 + 过渡态 + 安全模式标识
- [ ] 运行日志（daemonLogModel）

### 6. 收藏节点 FavoriteNodesPage（315 行）
- [ ] 节点 CRUD（编辑对话框：名称/URI/公钥）
- [ ] URI 去重校验（uriExists）
- [ ] 文件导入 / URL 导入（FavoriteUrlImportDialog）/ 文件导出
- [ ] 单节点 TCP 拨测 + 一键全测（NodeLatencyTester，结果着色）
- [ ] 从收藏导入到配置（ImportNodesDialog + ImportNodesViewModel 勾选）

### 7. 日志 LogPage
- [ ] 等级过滤（信息/警告/错误/关闭）+ 等级着色
- [ ] 清空日志（确认）、导出日志（VpnRuntimeService.exportLog）
- [ ] 最大条数与设置页联动

### 8. 设置 SettingsPage（338 行）
- [ ] 行为设置：开机自启（失败回滚绑定）/ 自动回连（busy 禁用 + 失败回滚）/ 隐藏服务节点 / 自动检查更新
- [ ] 检查更新按钮（busy 态）+ 当前版本显示
- [ ] 日志设置：等级 ComboBox + 最大条数 SpinBox
- [ ] 版本信息：前端版本 + EasyTier 版本
- [ ] 危险操作：安装/卸载后端（确认框 + admin 权限文案）/ 清空配置（不可恢复警告 + 完成后重启）
- [ ] 操作失败 Toast，成功自动退出
- [ ] 版权信息（FontHelper.smallFont）

### 9. 凭据管理 CredentialManageDialog
- [ ] 凭据生成 / 列表 / 吊销 / 编辑密钥（busy/generating/listing/mutating 状态区分）
- [ ] 密钥查看（fetchingSecret/editSecretReady）

## 三、设计系统迁移策略

现状：第三方 `ThirdParty/SWB-QML-UI`（URI=SwbControls，shadcn 风格，SwbTheme token 单例，
本地修改记录 PATCHES.md）+ 自研 Bin 前缀组件（src/qml/ui，24 个文件）。

目标：**自研 BinEasytierUI v2 全面替换 SwbControls，最终移除 ThirdParty/SWB-QML-UI 依赖**
（与仓库既有约定一致：「新组件一律 Bin 前缀命名，替换完成后删除对应旧组件」）。

- BinEasytierTheme v2：token 单例（色彩/间距/圆角/字号/动效时长/阴影层级），深浅色 + 跟随系统
- 组件换代顺序：primitives（Button/IconButton/Dialog/Toast/Input/ComboBox/Switch/Slider/Tooltip）→ form → 布局壳（Sidebar/Navigation）
- SwbControls 在全部引用清零后从 CMakeLists.txt 移除（含 theme.qrc 图标资源）
- 每步闭环：改 → 编译 → ctest（QT_QPA_PLATFORM=windows）→ 审计 → 提交 → 推送 gitee
