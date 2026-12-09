# 体积与性能优化方案

> 基线：v1.2.1，Windows x64 发布产物 `stage-final` = 194.8 MB（`du` 198 MB）
> 约束：界面、交互、全部功能行为完全一致；不改变 QML 与对外单例接口
> 数据来源：本仓库实测（文件级体积求和、CMake 组件清单、QML import 统计、启动序列与关键实现点）

> **执行状态（2026-12-08）**
> - ✅ P0-1 静态库：`repack` 脚本本就白名单复制，历史 `.a` 已从工作区产物清除
> - ✅ P0-2 非 Basic 样式：打包脚本排除 5 套样式 DLL 与 share 对应 QML 子树
> - ✅ P3 更新检查延后：AppServices 装配改为 2s 延迟触发（挂 settingsViewModel 生命周期）
> - ✅ P4 日志批写：SqliteLogTap 改 32 条/200ms 聚批 + 单事务 `insertLogs`，写盘时机变化
>     （崩溃前 ≤200ms 尾批可能丢失，已在头文件标注）；同时消除发布线程直用
>     QSqlDatabase 的跨线程隐患
> - ↩️ P4 模糊缓存：已回退。`ShaderEffectSource live:false` 对隐藏氛围源的静帧采样
>     在窗口未渲染/布局未稳时序下取到空纹理（深色玻璃快照色斑丢失，多种调度时机
>     均不可靠），为保像素一致性恢复直连 `MultiEffect` 源
> - ✅ P1-Widgets（7.8 MB）：Windows 端彻底摘除 Qt Widgets。托盘改 `Shell_NotifyIcon`（`TrayIconBackend_win32.cpp`），托盘菜单改 HMENU（`TrayMenuController` 只下发 `TrayMenuItem` 列表）；启动提示改 TaskDialog（`MessagePrompt_win.cpp`）、更新提示改 TaskDialog（`UpdatePromptDialog_win.cpp`）、下载进度改 IProgressDialog（`DownloadProgress_win.cpp`）；入口由 `QApplication` 换 `QGuiApplication`。实测 `BinEasyTier.exe` 导入表已无 `Qt6Widgets.dll`，移除该 DLL 与 `plugins/styles/` 后应用正常启动、托盘图标与右键菜单均可用；ctest 双基线 42/42 全绿（测试二进制仍链 Widgets，只为 QTEST_MAIN）
> - ⚠️ TaskDialog 需 comctl32 v6 清单（`assets/win/app.manifest` 随 RC 编译）；同时改为运行时 `GetProcAddress` 解析，避免无清单进程在加载期 0xc0000139（曾导致全部测试无法启动）
> - ⛔ **体积优化到此中止（2026-12-09，项目决策）**。已完成的 P0 / P1-Widgets / P3 更新检查延后 / P4 日志批写全部保留；以下未执行项统一作废，不再排期：
>   - ⛔ P1 Network（2.1 MB）：须先把 `AppLaunchManager` 的 QLocalServer 换 Win32 命名管道
>   - ⛔ P1 Sql（净收益约 0.2 MB）：sqlite3 代码需并入 exe，性价比不足
>   - ⛔ P1 Svg（0.68 MB + qsvg 插件）：需 18 个图标预渲染与像素 diff 验收
>   - ⛔ P2 ICU 剥离（36.5 MB）：需切 Qt 工具链 + 全量中文编码回归
>   - ⛔ P3 懒初始化 / QML AOT / LTO
> - 中止后基线：P1-Widgets 已并入 master，`BinEasyTier.exe` 导入表无 `Qt6Widgets.dll` / `Qt6Svg.dll`；发布包体积还原（195 MB 级）以现有 repack 脚本为准，本轮不改动打包链路

## 结论

- 约 63 MB（32%）为可零风险回收的死重量：三代命名遗留静态库 12.5 MB、未使用 QML 控件样式 17.7 MB、未裁剪 share/qml 4.9 MB、exe 资源与符号。
- 约 12 MB 可通过依赖裁剪回收（Widgets / Network / Sql / Svg）。
- 最大单笔为 ICU 36.5 MB（18.7%），需切换 Qt 工具链，是唯一可能引入可感知差异的项。
- 启动瓶颈：启动期急切构造约 20 个服务 + 启动即发更新检查 + 同步 DB 迁移。
- 运行时瓶颈：日志逐条同步落库（`SqliteLogTap.cpp:23`，发布线程直写）+ MultiEffect 对静态源每帧重算。
- 目标：体积 198 MB → 98–110 MB（−46%~−48%）；冷启动 −20~30%；首帧 −15%；日志写入 IO −90%。

## 一、体积构成（194.8 MB，文件级求和）

| 类别 | 体积 | 占比 | 性质 |
|---|---|---|---|
| ICU（icudt 31.6 + icuin 3.0 + icuuc 1.9） | 36.5 MB | 18.7% | Qt6Core 硬依赖（MSYS2 工具链带入） |
| Qt 主模块（Gui 10.3 / Quick 7.6 / Widgets 7.5 / Core 7.1 / Qml 6.5） | 39.0 MB | 20.0% | 核心运行时 |
| 未使用 Controls 样式（Imagine 4.3 / FluentWinUI3 3.9 / Material 3.1 / Basic 3.0 / Universal 2.7 / Fusion 2.5 + StyleImpl） | 17.7 MB | 9.1% | 项目仅用 `QtQuick.Controls.Basic` |
| BinEasyTier.exe | 22.7 MB | 11.6% | 无调试符号，含 qmlcache 与静态链入 appcore |
| easytier_ffi.dll（Rust） | 16.5 MB | 8.5% | 无 `.debug_info`，保留符号表 |
| 静态库 × 24（三代命名：binet_ / 旧前缀 / bineasytier_） | 12.5 MB | 6.4% | 运行时完全无用 |
| share/qt6/qml | 4.9 MB | 2.5% | QML 模块磁盘副本，与 qrc 存在重叠 |
| QuickDialogs2 系列 | 5.0 MB | 2.6% | 目录选择对话框 |
| libstdc++-6.dll | 2.5 MB | 1.3% | MinGW 运行时 |
| 其他（Network 2.1 / daemon 1.3 / Svg 0.7 / Sql 0.3 / 插件 2.9 / 杂项） | 约 19 MB | 10% | |

## 二、优化项

### P0 零代码风险清理（约 30–35 MB）

**P0-1 剔除静态库（12.5 MB）**
- 范围：`stage-final/*.a` 全部 24 个（根因：`repack_121.sh` 第 8 行 `cp -r "$OUT"/*` 全量复制 `build/Output`，把链接期中间产物一起打进了 payload）。
- 做法：打包改为白名单复制（`.exe/.dll/插件目录/share/翻译`）；清理 `build/Output` 历史 `.a`。
- 风险：无（无运行时引用）。
- 验证：安装目录无 `.a`；启动冒烟。
- 不变性：不进入任何加载路径。

**P0-2 仅保留 Controls.Basic 样式（约 17.7 MB + share 对应 QML）**
- 依据：import 统计 `QtQuick.Controls.Basic` 14 处，其余样式零引用。
- 做法：白名单排除 Imagine/Material/Universal/Fusion/FluentWinUI3 及 StyleImpl；同步剔除 share 中对应子树。
- 前置验证：`QML_IMPORT_TRACE=1` 启动确认仅加载 Basic；在副本上删除后跑全页面巡检。
- 风险：中（隐式样式解析缺失会运行期崩溃）。
- 验证：加载模块清单、三材质 × 双壳全页截图 diff = 0。

**P0-3 share/qml 瘦身（约 3–4 MB）**
- 做法：逐子树裁剪，以「启动 + 全页面巡检 + 对话框打开」为准入条件。
- 风险：中（QML 磁盘回退路径）。
- 验证：`QT_LOGGING_RULES="qt.qml.import.debug=true"` 无缺失告警。

**P0-4 exe 资源与符号核查（2–4 MB）**
- 现状：无 `.debug_*`；体积来自 qmlcache + qrc + 静态链入。
- 做法：`-Os` + LTO（见 P3）；确认 `.icns/.dci` 未进 qrc（已确认仅 3 个 png + ico 经 RC 嵌入）。

### P1 依赖裁剪（约 12 MB）

| 项 | 范围 | 收益 | 风险 | 验证 | 不变性保障 |
|---|---|---|---|---|---|
| Qt6Widgets → Win32 托盘 | `src/system_tray/*` 870 行 + `main.cpp` | 7.5 MB + styles 0.3 MB | 中 | `tst_system_tray_manager`、`tst_tray_message_bus` | 菜单本为自绘 QML Popup；保留旧后端开关可回退 |
| Qt6Network → libcurl / asio | UpdateCheck、节点导入、测速 | 2.1 MB + tls 0.42 MB | 中 | JSON 解析一致、测速误差 <5% | 仅换传输层，解析逻辑不动 |
| Qt6Sql → sqlite3 | `sqlite_repository/*` | 0.3 MB + sqldrivers 0.65 MB | 中 | 3 个 repository 测试 | 同一 DB 文件/SQL/事务语义，PRAGMA 保留 |
| Qt6Svg → PNG 图标 | 19 个 SVG | 0.7 MB + imageformat | 低 | 图标像素 diff = 0 | 构建期预渲染，引用路径不变 |

### P2 ICU 剥离（36.5 MB，需工具链变更）

- 方案优先级：官方 Qt 6.8 Windows 二进制（无 ICU 依赖）→ 自建 `-no-icu` → 精简 icudt（不推荐）。
- 风险：高（GBK 文件名、导入导出、剪贴板、排序规则）。
- 验证：中文路径读写、CSV/JSON 导入导出、区域格式；`tst_config_url_codec`、`tst_network_conf`、`tst_favorite_node_import_export_service`。
- 不变性保障：分支上双构建（ICU / 无 ICU）跑同一套 41 用例与同一批中文样本，逐项 diff 后再合并。

### P3 加载效率与启动速度

启动序列基线：`QApplication` → 单实例探测（100ms 超时）→ 同步 DB 打开 + 迁移 → 急切构造约 20 个服务 + `checkForUpdatesOnStartup()` → `engine.load(MainV2)` → 首帧（glass/frost 编译 MultiEffect 着色器）。

| 项 | 范围 | 收益 | 风险 | 验证 |
|---|---|---|---|---|
| 更新检查延后至首帧后 | `AppServices.cpp:65` | 冷启动 −10~15% | 低 | 首帧耗时；提示仍出现 |
| 重服务懒初始化 | ImportExport、LatencyTester、LogViewModel | −5~10% 启动，常驻内存下降 | 中 | 首次进页 <100ms |
| DB 迁移仅在版本变化执行 | `DatabaseConnection::migrate` | 启动 −几十 ms | 低 | 二次启动耗时、legacy 迁移用例 |
| QML AOT（QMLTC）试点 | v2 壳页面 | 首帧 −10~20% | 中 | 首帧、快照帧一致 |
| LTO + `-Os` | Release 链接 | exe −2~4 MB | 低 | 体积、41 用例 |

度量：`BINEASYTIER_STARTUP_TRACE=1` 下用 `QElapsedTimer` 打点 5 阶段，冷启动 10 次取中位数；对照 ETW FirstFrame。

### P4 运行时性能

| 瓶颈 | 方案 | 风险 | 验证 | 不变性 |
|---|---|---|---|---|
| 日志同步落库（每条 INSERT + 淘汰 + WAL 提交，发布线程直写） | 有界队列 + 后台线程批量事务（50 条 / 200ms），退出 flush | 中：崩溃前尾部日志可能丢 | 日志页条数与顺序一致；UI 卡顿消失 | 内容/级别/顺序/淘汰规则不变，仅写盘时机变化 |
| MultiEffect 静态源每帧重算（blurMax 96/64） | `ShaderEffectSource{ live:false }` 缓存模糊纹理，材质/尺寸变化才重算 | 低 | `QSG_RENDER_TIMING=1` 帧耗时；idle CPU | 源为静态 `glassAmbient`，像素结果一致；classic 模式零影响 |
| 心跳轮询 3s 常驻 | 窗口隐藏/最小化时降频（3s→10s），显示恢复 | 中（托盘刷新延迟） | 常驻 CPU；tooltip 新鲜度 | 可见状态刷新率不变 |
| 模型刷新 | 仅 3 处 `beginResetModel`，保持现状，高频模型补局部 `dataChanged` | 低 | 长列表滚动帧率 | 数据与顺序不变 |

## 三、收益汇总

| 阶段 | 累计体积 | 相对现状 |
|---|---|---|
| 现状 | 198 MB | — |
| P0 | 152–158 MB | −21% |
| P1 | 140–146 MB | −27% |
| P2 | 104–110 MB | −46% |
| P3/P4 附带（LTO、Rust strip） | 98–104 MB | −48% |

启动：冷启动 −20~30%，首帧 −15%。运行时：日志 IO −90%，glass/frost 帧耗时 −20~30%，idle CPU −30%。

## 四、回归验证（每项四关）

1. **视觉不变**：`BINEASYTIER_SNAPSHOT_QML=v2` / `BINEASYTIER_SNAPSHOT_DETAIL=1`，固定 1280×672 / 固定 DPI / 固定主题，像素 diff 阈值 0；矩阵 3 材质 × 2 壳 × 2 语言 × 关键页面。
2. **功能不变**：`ctest` 41 套全绿（重点 `tst_daemon_client`、`tst_sqlite_repository`、`tst_system_tray_manager`、`tst_tray_message_bus`、`tst_vpn_runtime_service`、`tst_snapshot_pages`）。
3. **依赖审计**：`dumpbin /dependents` + payload 白名单比对；`QML_IMPORT_TRACE=1` 无缺失模块告警。
4. **行为冒烟**：启动 → 连 daemon → 三材质 → 双壳 → 托盘菜单/气泡/双击唤醒 → 开机自启 → 单实例二次启动 → `settings3.json` / `bineasytier.db` 迁移 → 中文路径导入导出。

## 五、执行顺序

1. P0-1 + P0-2 + 更新检查延后（0.5–1 天，收益 30 MB，风险最低）
2. P4 日志批写 + 模糊缓存（1–2 天，直接改善卡顿）
3. P1 依赖裁剪（按迁移方案 S1–S5）
4. P2 ICU 单独排期（工具链切换 + 全量编码回归）
