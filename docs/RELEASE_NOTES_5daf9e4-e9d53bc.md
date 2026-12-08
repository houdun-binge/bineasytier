# 变更说明（5daf9e4..e9d53bc）

> 推送范围：Gitee `5daf9e4..e9d53bc`，共 4 个提交，47 个文件，+1376 / -509。
> 基线：Windows 平台 ctest 42/42 全绿；快照视觉验收（亮色磨砂 4 页 + 深色玻璃 4 页）通过。

---

## 1. 98e67b6 feat(ui): BinEasytierUI v2 转正为唯一共享前端，修复 CI 测试基线

**核心变化**：MainV2.qml 成为唯一入口，旧 Main.qml 删除。

- `src/main.cpp`：删除 `BINEASYTIER_UI_V2` 编译分支，默认加载 `qrc:/BinEasyTier/MainV2.qml`
- `src/qml/Main.qml`：删除（-118 行，v2 转正）
- `src/qml/MainV2.qml` / `src/core/viewmodels/AppState.h`：版本标识同步
- `CMakeLists.txt`：入口配置同步

**CI / 服务文件（qtet 残留收尾）**

- `package/{linux,deepin}/binet-daemon.service → bineasytier-daemon.service`（修复 deb 打包 cp 断链）
- `.cnb/*.yml` 流水线变量 `QTET_VERSION → BINEASYTIER_VERSION`（exports 声明改名自洽）

**测试基线修复**

- `tests/QmlSmokeSupport.h` 新增 `isOffscreenPlatform()`
- 4 个 QML 冒烟测试（main_window / page_container / credential_dialog / new_network_wizard）在 offscreen 平台显式 `QSKIP`——offscreen 下 QML 场景图渲染路径 SEGFAULT 与业务无关，真实 Windows 平台全绿
- `tests/tst_snapshot_pages.cpp`：快照基线改跑 MainV2.qml

**文档**

- `docs/REWRITE_PARITY.md` 重写为迁移归档 + 接口冻结基线（-126 行净瘦身）
- README / AGENTS / CONTRIBUTING / wiki 多处措辞同步 v2 转正

## 2. d01b891 chore: 移除误入库的 ctest 临时目录

- 删除误提交的 `Testing/Temporary/*`（ctest 运行产物）
- `.gitignore` 补 `/build/`、`/Testing/`

## 3. d6d38ed perf: 启动与运行时三项优化

1. **更新检查延后 2s**（`src/app/AppServices.cpp`）：启动窗口期不再抢主线程，QTimer 挂在 settingsViewModel 生命周期上避免悬空
2. **日志批写**（`SqliteLogTap.{h,cpp}` + `LogRepository.{h,cpp}`）：
   - SqliteLogTap 重写为 QObject + 有界队列，跨线程记录经 `QMetaObject::invokeMethod` QueuedConnection 收敛到主线程（原直用 QSqlDatabase 连接非法）
   - 32 条满批或 200ms 兜底触发；`insertLogs` 单事务 WAL 提交 + 单次裁剪 + 单次信号
   - 已知取舍：崩溃前 ≤200ms 尾批可能丢失（头文件已标注）
3. **模糊纹理缓存**（`BinEasytierWindow.qml`）：ShaderEffectSource live:false 静帧缓存玻璃背景（详见下方第 4 项——该子项已回退）

**附带**：`docs/OPTIMIZATION_PLAN.md` 新增，记录 P0–P4 体积/性能优化路线（P1 依赖裁剪 ~12MB、P2 ICU 剥离 36.5MB、P3 懒初始化/QML AOT/LTO 均未执行，留待后续版本）。

## 4. e9d53bc revert(perf): 回退模糊纹理缓存

- 模糊缓存实测回归：ShaderEffectSource `live:false` 对隐藏源（visible:false）在窗口未渲染/布局未稳的时序下采样到空纹理，深色玻璃色斑丢失，多次显式调度不可靠
- `BinEasytierWindow.qml` 恢复 MultiEffect 直连 `glassAmbient`（`git checkout 98e67b6 --`）
- `docs/OPTIMIZATION_PLAN.md` 标注该项回退原因，d6d38ed 实际生效的优化为更新检查延后 + 日志批写两项

---

## 附：范围内部署说明（c641220，属上一推送段末尾，一并列出）

节点行显示 NAT 类型、设置页显示后端与内核版本、新建向导补高级折叠区（`InstanceInfoDecoder` / `NodeInfoModel` / `SettingsViewModel` / `NewNetworkWizard.qml` / `NodeInfoRow.qml` 及对应翻译与测试）。

## 遗留事项

| 项 | 状态 |
|---|---|
| P1 依赖裁剪（~12MB 静态库 + 17.7MB 样式） | 未执行，方案在 `docs/OPTIMIZATION_PLAN.md` |
| P2 ICU 剥离（36.5MB，需切 Qt 工具链） | 未执行，风险最高 |
| P3 懒初始化 / QML AOT / LTO | 未执行 |
| 模糊纹理缓存 | 已回退，待找到可靠的静帧采样时序方案再启用 |
| 已发布 1.2.1 payload 内旧静态库/样式残留 | 无法回改，下版按新打包脚本自然消失 |
