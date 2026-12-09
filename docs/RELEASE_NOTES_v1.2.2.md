# 变更说明（v1.2.2）

> 范围：`v1.2.1..v1.2.2`，master 上 4 个工程提交 + 版本号提升。
> 基线：Windows 平台 ctest 42/42 全绿（offscreen / windows 双平台各跑一轮）。
> 定位：**纯工程版本，界面与交互行为零变化**。功能与 v1.2.1 完全一致。

---

## 1. d027b52 chore(package): 规范 qt.conf 并入库 .workbuddy 忽略

**问题**：`windeployqt` 会把开发机构建目录的绝对路径写进 `build/Output/qt.conf` 的
`[Paths] QmlImports`，该文件被 repack 脚本原样复制进发布包。目录改名后该路径已失效，
但残留在包里会误导排障（读起来像「包内带了某个开发机目录」）。

- 新增 `package/windows/qt.conf` 作为发布规范模板：`Prefix = .`，不含 `QmlImports`
- 新增 `package/windows/fix_qtconf.bat`：`windeployqt` 后一键归正（先删 `QmlImports`，
  再删因此空掉的 `[Paths]` 段头；bat 内注释一律 ASCII + 首行 `chcp 65001`，
  否则 cmd 会按 GBK 把中文注释当命令执行）
- README 单文件打包一节补上归正步骤，明确「模板为准」
- `.gitignore` 增加 `.workbuddy/`（工具侧本地记忆目录，非仓库内容）

## 2. b8362f8 perf(p1): Windows 端摘除 Qt Widgets，发布体积 −7.8 MB

主程序入口由 `QApplication` 换 `QGuiApplication`，`BinEasyTier.exe` 导入表中不再出现
`Qt6Widgets.dll`。四处界面全部改为系统原生实现：

| 组件 | 原实现 | 现实现 |
|---|---|---|
| 托盘图标 | `QSystemTrayIcon` | `Shell_NotifyIcon`（`TrayIconBackend_win32.cpp`）：隐藏顶层窗口收回调、`TaskbarCreated` 重挂、`NOTIFYICON_VERSION_4` 单击/右键分离、`QPixmap` 经 DIB 转 `HICON` |
| 托盘菜单 | `QMenu` / `QAction` | `TrayMenuController` 只下发 `TrayMenuItem{kind,text,command}`，Windows 渲染 `HMENU` + `TrackPopupMenu(TPM_RETURNCMD)` |
| 启动/退出提示 | `QMessageBox` + `QCheckBox` | `TaskDialog`（勾选框 = verification，即「不再提示」），不可用时回落 `MessageBoxW` |
| 更新提示 | `QDialog` + `QTextBrowser` | `TaskDialog` 三自定义按钮，Markdown 变更日志降级为等价纯文本 |
| 下载进度 | `QProgressDialog` | `IProgressDialog`（200 ms 轮询 `HasUserCancelled`） |

- 非 Windows 平台保留原 Qt 实现（`TrayIconBackend_qt.cpp`、`DownloadProgress_qt.cpp`、
  `UpdatePromptDialog.cpp`），平台差异收敛在 `src/platform/` 与 `src/system_tray/`
- `assets/win/app.manifest` 声明 comctl32 v6，随 RC 与图标一起编译
- **关键坑**：`TaskDialogIndirect` 属 comctl32 v6 导出集，直接链接导入库会让**无 v6 清单的
  进程（全部测试 exe）在加载期 `0xc0000139`**，连 `main` 都进不去。改为运行时
  `GetProcAddress`（`WinTaskDialogApi.h`）并去掉 comctl32 导入库后消失，同时保留
  `MessageBox` 回落

## 3. cc1c72d docs: 体积优化中止，未执行项统一作废

P1 剩余（Network / Sql / Svg）、P2 ICU 剥离、P3 懒初始化·QML AOT·LTO 全部停止排期，
`docs/OPTIMIZATION_PLAN.md` 保留已完成项与中止原因，避免后续按旧计划误推进。

## 4. 78ffe41 feat(dde): 节点列表接入类别分段

DDE 运行状态页此前把节点平铺成一列卡片，用户节点与公共服务器节点混排，滚到中段
分不清谁是谁。模型侧 `nodeKind` / `sectionCount` / `startsSection` 角色早已下发
（`NodeInfoModel` 按 本机 → 用户 → 服务器 排序并计算段首），只是 DDE 前端一直没接线。

- 新增 `dde/components/NodeSectionHeader.qml`：类别色点 + 类别名 + 段内计数徽章 +
  一句话说明 + 淡分隔线；配色取 DTK（本机弱前景 / 用户 `highlight` / 服务器 `statusBlue`）
- `NetworkRuningStatus.qml` 的 delegate 由裸 `Card` 改为「`Column{段头 + Card}`」，
  段头仅在 `startsSection` 为真时以 `implicitHeight` 占位。段头同属一个 delegate，
  滚动时不会被拆散，因此不用 `ListView` 的 section API（section 只合并相邻同值行，
  全局延迟排序会把同一段切碎）
- 组件属性名用 `kind` 而非 `nodeKind`：delegate 内 `nodeKind` 是模型角色名，同名会形成
  自引用绑定
- 不复用 `ui/BinEasytierNodeKind`：`ui/` 树只在 `BUILD_WITH_DDE=OFF` 时编入，两棵前端树
  整树二选一，DDE 构建下该单例不存在；两个文件头已注明措辞改动需两处同步

**验证限度**：DDE 前端依赖 `org.deepin.dtk`，只能在 Deepin/Linux 构建。Windows 侧仅做
`qmllint` 语法校验（无语法错误），运行期视觉需在 Linux 上 build 后目视确认。

---

## 升级说明

- 安装版：`bineasytier_v1.2.2_windows_amd64_setup.exe`（含安装向导）
- 便携版：`BinEasyTier-1.2.2.exe`（单文件，双击解压即用）
- 从 v1.2.1 覆盖安装无需迁移数据；配置文件与日志库路径不变
- 托盘图标、右键菜单、启动提示、更新提示的外观与 v1.2.1 一致（只是渲染层换成系统控件），
  唯一可感知差异是提示框按钮改为 Windows 原生样式
