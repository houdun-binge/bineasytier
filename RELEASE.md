## 版本发行说明 —— BinEasyTier 1.1.0

1.1.0 为 BinEasytierUI v2 界面换代版本，功能行为与 1.0.2 完全一致（37 项自动化测试全绿）：

1. **BinEasytierUI v2 设计系统**：自研 token 单例 `BinEasytierTheme`（明/暗/跟随系统三态、语义色板、状态三态色、圆角/字阶/间距/动效时长全套），全部 QML 控件换代（Button/TextField/ComboBox/Switch/Menu/Dialog/TabBar 等 20+ 组件）
2. **无边框窗口壳** `BinEasytierWindow`：自绘标题栏（拖拽/双击最大化/最小化关闭钮）、Windows 11 圆角检测、v2 可折叠侧边栏（选中指示条 + hover 浮起 + 折叠气泡提示）
3. **移除第三方 UI 依赖**：不再链接 SWB-QML-UI（SwbControls），主题切换图标迁入自有资源，界面渲染完全自主
4. **旧壳保留兼容**：`BINEASYTIER_UI_V2=1` 环境变量可体验新版无边框壳；旧 `Main.qml` 同步获得 v2 视觉，过渡期双壳并存
5. 工程质量：`QQmlEngine::warnings` 统一转进应用日志通道（QML 报错可查）；翻译 en / zh_TW 零未完成条目

打包命令与 1.0.2 一致，版本号传入 1.1.0 即可。

## 版本发行说明 —— BinEasyTier 1.0.2

1.0.2 为重构维护版本，功能行为与 1.0.1 一致，主要变更在内部结构与组件化：

1. 运行时拆分：`HeartbeatPoller`（心跳轮询两段异步链）、`StopAllCoordinator`（批量停止编排 + 30s 安全超时）下沉，`VpnRuntimeService` 收敛为纯编排
2. 语言子系统拆分：`LanguageCatalog`（语言表/locale 推导纯函数）+ `TranslatorInstaller`（翻译器装卸），新增语言只补一行表
3. 危险操作拆分：`DataWiper`（逐项清库 + 失败清单）、`DaemonRegisterHelper::toggleService`（后端安装/卸载归一进平台层）
4. QML 组件化：ImportNodeRow、FavoriteNodeEditDialog、FavoriteUrlImportDialog、BinEasytierInputDialog、BinEasytierBackButton、ProxyNetworkEditDialog、LogEntryRow、ConfigUrlImportDialog、ConfigUrlExportDialog、SidebarFooter 十个新组件，页面收敛为编排
5. 翻译全量补齐：en / zh_TW 零未完成条目；更新检查服务三拆（UpdateTypes / SemanticVersion / UpdatePromptDialog）

打包命令与 1.0.1 一致，版本号传入 1.0.2 即可。

## 版本发行说明 —— BinEasyTier 1.0.1

1.0.1 为维护版本，包含以下变更：

1. 修复暗色主题下设置、日志、节点收藏页卡片出现纯白描边的问题（SWB-QML-UI 组件库缺失 `shadow` 颜色令牌，`Qt.rgba(undefined.r, …)` 绑定失败回退默认白色）
2. 移除测试中针对该绑定报错的噪声过滤，同类 QML 绑定错误今后直接判定测试失败
3. 彻底移除上游 qteasytier 命名残留：同步工作流、发布镜像脚本、AUR 包名、desktop 文件、issue 模板、CI 版本正则与 update.json
4. AUR 包更名为 `bineasytier` / `bineasytier-bin`，修复 PKGBUILD 三处失效路径引用
5. 守护进程仓库地址提为可覆盖缓存变量 `BINEASYTIER_DAEMON_REPO_URL`

打包命令与 1.0.0 一致，版本号传入 1.0.1 即可。

## 版本发行说明 —— BinEasyTier 1.0.0

BinEasyTier 是面向 EasyTier 的独立桌面客户端，1.0.0 为首个独立发行版本。

### 主要更新内容

**界面与交互**

1. 侧边栏改为「图标 + 文字」导航，新增总览式首页：运行统计卡 + 白色配置卡片网格
2. 配置卡片增加特征标签行（私有 / 低延迟 / KCP / 静态 IP 等），直接提供运行 / 停止 / 查看详情与右键菜单
3. 总览页支持按关键字、运行状态、特征标签三类条件组合筛选，带「筛出 N 个 / 共 M 个」与一键清除
4. 详情页左栏改为 60px 紧凑实例行，悬浮才显示重命名 / 删除
5. 日志、设置、节点收藏、运行状态四页统一卡片节奏与参数行布局
6. 运行状态页内置实时流量面板（RX/TX 双曲线，约 3 分钟历史）与按延迟排序的节点表
7. 底部状态栏增加后端连接指示，断连时转红告警并提供「重新连接」

**主题与品牌**

8. 全套配色重制为奶油暖调（奶油底 + 暖黑文字 + 低饱和青绿强调），明暗双色板同步
9. 新增应用图标与独立命名，后台服务改为 `bineasytier-daemon.sock`，可与其它 EasyTier 客户端共存

**功能**

10. 收藏节点页支持一键 TCP 并发测速，按延迟分级着色
11. 配置分享链接改用 `bin://` 前缀，兼容旧版 `qtet://`，解码增加粘贴容错
12. 检查更新与下载更新改走本仓库（`update.json` 清单 + Release 附件），内置下载器带进度与「下载并安装」
13. 新增 Windows NSIS 安装包：图形化向导、注册表写入、开始菜单与桌面快捷方式、daemon 服务自动注册与卸载清理
14. 新增 Linux 服务端一键部署脚本（自动探测架构、SHA256 校验、systemd 服务）

**基础设施**

15. 国际化覆盖 简体中文 / 繁體中文 / English，零缺失
16. 若干修复与优化

### Windows 安装包

`package/windows/package.nsi` 是 NSIS 3 安装脚本，`build_installer.sh` 封装了完整编译流程：

```bash
cd package/windows
./build_installer.sh 1.0.0
# 产物：dist/bineasytier_v1.0.0_windows_amd64_setup.exe
```

安装包行为：

- 图形化安装向导：欢迎 → 许可协议 → 组件选择 → 安装目录 → 安装进度 → 完成
- 默认为所有用户安装到 `C:\Program Files\BinEasyTier`（需管理员权限）
- 写入注册表：应用信息键、`App Paths\BinEasyTier.exe`、控制面板「程序和功能」卸载项（含安装体积）
- 创建开始菜单项与桌面快捷方式（桌面快捷方式可在组件页取消）
- 安装完成后注册并启动 `bineasytier-daemon.sock` 后台守护服务
- 卸载时先停止并移除服务再删除文件，避免 `bineasytier-daemon.exe` 被占用；同时清理注册表与快捷方式
- 覆盖升级时自动停止旧服务并沿用原安装目录

依赖：`makensis`（MSYS2 下 `pacman -S mingw-w64-ucrt-x86_64-nsis`）。

单文件便携版仍可用 `7z.sfx` + payload 方式生成，二者互不影响。
