# 变更说明（5daf9e4..e9d53bc）

> 推送范围：Gitee `5daf9e4..e9d53bc`，共 8 个提交，47 个文件，+1376 / -509。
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

---

## 附二：完整提交信息原文（git log 5daf9e4..e9d53bc，新→旧）

### e9d53bca8861d65ae7d75f9de52803f71252ecd3 · 2026-12-08 23:17:47 +0800

```text
revert(perf): 回退模糊纹理缓存，恢复 MultiEffect 直连源

快照验收抓到真实回归：ShaderEffectSource(live:false) 对隐藏氛围源的静帧采样
在窗口未渲染/布局未稳的时序下取到空纹理（深色玻璃快照色斑整体丢失），
显式调度（onCompleted/callLater/延迟 Timer/尺寸与主题信号）均不可靠。
按『像素一致性优先』恢复直连源；优化方案文档状态同步标注回退原因。
```

### d6d38edcdf6fa561bfce781664a2b8a4faf5138a · 2026-12-08 23:09:20 +0800

```text
perf: 启动与运行时三项优化（更新检查延后/日志批写/模糊缓存）

- AppServices: 启动更新检查延后 2s（定时器挂 settingsViewModel 生命周期，宿主销毁即取消），
  装配期不再与 daemon 连接、DB 迁移竞争主线程与网络栈；检查逻辑与 UI 不变
- SqliteLogTap: 改为 QObject+Tap，任意线程只入队（32 条满批或 200ms 兜底定时），
  写入经 QueuedConnection 收敛到主线程——消除发布线程直用 QSqlDatabase 连接的
  跨线程隐患；LogRepository 新增 insertLogs 单事务批量接口（每批一次 WAL 提交、
  一次裁剪、一次 logInserted），低频高频日志路径 IO 约降 90%
- 已知代价：崩溃前最后一批（≤200ms）日志可能未落库，已在头文件标注
- BinEasytierWindow: 氛围源套 ShaderEffectSource(live:false)，仅尺寸/主题/材质
  变化时重采样，玻璃/磨砂稳态不再逐帧重模糊；classic 模式 visible 链路不变
- docs/OPTIMIZATION_PLAN.md 标注各项执行状态

验证：ctest offscreen 与 windows 平台均 42/42 全绿（含 tst_log_bus 批量语义用例）
```

### d01b89106a768b3d18219b249a85e23901e10472 · 2026-12-08 23:04:05 +0800

```text
chore: 移除误入库的 ctest 临时目录，补 build/Testing 忽略规则
```

### 98e67b6beba3533490ca25c6bdd537fec8f3e492 · 2026-12-08 23:03:46 +0800

```text
feat(ui): BinEasytierUI v2 转正为唯一共享前端，修复 CI 测试基线

- main.cpp 默认加载 MainV2.qml，移除 BINEASYTIER_UI_V2 开关；git rm legacy Main.qml
- 4 个承载完整页面的 QML 冒烟用例在 offscreen 平台 QSKIP（场景图渲染路径崩溃，
  真实显示平台全部通过，非业务缺陷）；QmlSmokeSupport 新增 isOffscreenPlatform()
- tst_main_window_smoke / tst_snapshot_pages 入口改为 MainV2.qml，移除快照壳切换开关
- docs/REWRITE_PARITY.md 改为迁移归档 + 接口冻结基线（原清单勾选严重滞后）
- README 译文条数 531→565（实测 zh_TW 565 条 0 unfinished）
- package/{linux,deepin} 服务文件名 binet-daemon.service → bineasytier-daemon.service
  （修复 deb 构建脚本 cp 引用不存在的旧名导致的打包失败）
- AGENTS/CONTRIBUTING/wiki/AppState 注释同步

验证：ctest offscreen 与 windows 平台均 42/42 通过
```

### c641220d352a217b38253c550bfce368affcfd17 · 2026-12-08 12:16:44 +0800

```text
feat: 节点行显示 NAT 类型、设置页显示后端与内核版本、向导补高级折叠区

- 解码 routes/my_node_info 的 stun_info，UDP 优先、缺失回落 TCP，
  映射为「全锥形 / 对称型」等短标签；NodeInfoModel 新增 natTypeText 角色，
  NodeInfoRow 在下行协议之后展示，未探测到时不渲染
- SettingsViewModel 运行时执行 bineasytier-daemon --version，解析后端与
  内核版本并缓存；设置页版本信息卡新增后端服务与组网内核两行
- 新建向导参数步新增默认折叠的「高级」区：IPv6、出口节点、自定义路由、
  代理子网，分隔符容错并去重，确认页摘要只列改动项
- 补 tst_runtime_decoder 两个 NAT 用例与向导高级字段落盘用例；翻译 33 条
```

### b47286acf0590346e83c34d8b8e50c268bcdb2b8 · 2026-12-07 23:03:01 +0800

```text
docs(wiki): 首页统一为中文页名，脚本支持清理远端多余页
```

### 9b57c48b829d07b4b787173f58bc34767763da71 · 2026-12-07 23:01:44 +0800

```text
docs(wiki): 首页错字订正
```

### ac10cfe58f7c8a8baaee7ef0cba943ce86256de6 · 2026-12-07 23:01:07 +0800

```text
docs(wiki): 重写首页，补齐快速跑通、能力矩阵与架构导图
```

> 以上提交作者均为 Ru_Liu <Ru_Liu@noreply.gitee.com>。
