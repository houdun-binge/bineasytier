# BinEasyTier

> 把 EasyTier 的去中心化组网，装进一个点得动、看得懂的桌面客户端。

`Qt 6.8` · `C++20` · `Windows 10 / 11 x64` · `Apache-2.0` · 当前版本 **v1.2.6**

![总览页：统计卡、配置卡片与筛选](../../assets/docs/readme.png)

![运行状态页：实时流量曲线与分段节点列表](../../assets/docs/detail.png)

BinEasyTier 是 [EasyTier](https://github.com/EasyTier/EasyTier) 的桌面客户端。EasyTier 用去中心化方式把分布在不同网络里的设备连成一张虚拟局域网，BinEasyTier 负责把这件事变成「填几个参数、点一下启动、看曲线和节点列表」的日常操作。

本 Wiki 与代码同步维护：这里写的每一项都能在界面上找到对应控件，每个命令都能在仓库里找到对应脚本，不收录尚未实现的规划功能。

## 三句话认识它

1. **节点完全自管。** 不自带任何公共节点列表，不预置任何第三方服务器地址。填什么就连什么，配置里没有的东西不会替你连。
2. **状态是看得见的。** 实时收发曲线、在线节点按类别分段、每个节点的链路类型与延迟、逐节点流量，都在运行状态页同一屏里。
3. **后端是独立的。** 组网由系统服务 `bineasytier-daemon` 承担，客户端通过命名管道 `bineasytier-daemon.sock` 与它通信。服务名、数据文件、安装路径全部独立命名，与 EasyTier 官方客户端或其它客户端同机共存不冲突。

## 核心能力

### 配置与组网

| 能力 | 说明 |
|---|---|
| 四步新建向导 | 模式选择 → 基本参数 → 对等节点 → 确认启动；快速加入、自建网络、TOML 导入三条路径，参数步带「高级」折叠区（IPv6 / 出口节点 / 路由 / 代理子网） |
| `bin://` 分享链接 | 一份配置压成一段可粘贴文本，导入端自动容错（去空白、去引号），不用来回对参数 |
| 配置特征标签 | 自动识别私有 / 低延迟 / KCP / 静态 IP 等特征，卡片最多显示 3 个，其余折成 `+N` |
| 三条件组合筛选 | 关键字（名称 / 虚拟 IP / 主机名）+ 运行状态 + 特征标签，即时生效并显示「筛出 N 个 / 共 M 个」 |
| 一键启停与紧凑列表 | 详情页左栏一行一个实例：状态点 + 名称 + IP/节点/延迟，悬浮才露出重命名与删除 |
| 收藏节点测速 | 维护常用节点，一键并发 TCP 测速并按延迟着色，选入口不靠猜 |

### 运行监控

| 能力 | 说明 |
|---|---|
| 实时流量面板 | RX / TX 双曲线随心跳滚动，约 3 分钟历史，展示当前速率与累计收发量 |
| 在线节点分段 | 按「本机 → 用户节点 → 服务器节点」三段展示，段首带图标、段名、段内计数与该类别的含义 |
| 逐行节点信息 | 类别色条与徽标、链路类型（TCP / UDP / P2P / Relay）、NAT 类型、延迟、单节点收发流量 |
| 段内按延迟排序 | 开关只重排段内顺序，类别顺序始终稳定，不会因为延迟变化把本机混进服务器堆里 |
| 运维小工具 | 本机虚拟 IP 一键复制、临时节点密钥管理、运行日志导出 |

### 界面与体验

| 能力 | 说明 |
|---|---|
| 三档材质 | 简洁 / 柔光玻璃 / 清透磨砂，侧边栏底部循环切换并自动持久化 |
| 明暗三态 | 跟随系统 / 亮色 / 暗色；半透明材质在两种色系下分别调参，保证文字对比度 |
| 自研设计系统 | BinEasytierUI v2：token 化主题引擎（色板 / 间距 / 圆角 / 字阶 / 动效）+ 17 个基础控件 + 表单 / 基元 / 窗口壳三层组件（自绘标题栏、双击最大化、Windows 11 圆角） |
| 三语界面 | 简体中文 / 繁體中文 / English，切换即时生效，无需重启 |
| 常驻托盘 | 关窗只隐藏，托盘菜单可启停实例；支持开机自启与 `--autostart` 静默启动 |
| 应用内更新 | 检查新版本并引导下载，更新源指向 Gitee Release |

## 与其它 EasyTier 客户端的区别

| 关注点 | BinEasyTier 的做法 |
|---|---|
| 节点来源 | 完全自管，不带任何公共节点数据源，开箱即纯净 |
| 界面 | 自研设计系统与控件库，不是对原生控件的换色套壳 |
| 节点识别 | 在线节点按类别分段，色条 + 徽标 + 段内计数，一眼分清「自己的设备」与「公共入口」 |
| 后端隔离 | 独立守护进程与独立服务名，可与其它客户端同机共存 |
| 分发形态 | 安装版 + 单文件便携版，Qt 运行时已内置，目标机无需装 Qt 或 MSYS2 |

## 五分钟跑通

1. **下载**：从 [Gitee Releases](https://gitee.com/Ru_Liu/bineasytier/releases)（国内推荐）或 [GitHub Releases](https://github.com/houdun-binge/bineasytier/releases)（海外镜像）取安装包；Windows 用安装版 / 便携版，Linux 取对应架构的 `.deb`（自带 Qt 运行时）。
2. **装后端**：首次启动会提示安装系统服务 `bineasytier-daemon`，点「是」并允许 UAC 提权。
3. **建网络**：「网络配置」→「新建配置」，选模式、填网络名称与密钥（虚拟 IP 可留空走 DHCP）。
4. **启动**：向导最后一步勾选「创建后立即启动」，或回到卡片点运行。
5. **看状态**：进入实例详情 →「运行状态」，等对等节点握手完成，节点会各自落到对应分段。

完整步骤与每一步的界面说明见 [快速开始](快速开始)。

## 平台支持

| 平台 | 状态 | 说明 |
|---|---|---|
| Windows 10 / 11 x64 | 官方构建 | 安装版 + 便携版；仅适配 MinGW64(UCRT) 工具链，不面向 MSVC |
| Linux（Ubuntu 22.04+ / Debian 12+ / Deepin 23） | 官方构建 | 提供 amd64 / arm64 的 `.deb`，自带 Qt 6.8 运行时；Debian/Ubuntu 用共享前端，Deepin 另有 DTK 界面树（`BUILD_WITH_DDE=ON`）与托盘插件 |
| macOS | 未支持 | 无构建配置 |

## 文档导航

| 页面 | 你会在这里找到 |
|---|---|
| [快速开始](快速开始) | 选版本、装服务、创建或加入第一个网络 |
| [功能指南](功能指南) | 配置管理、运行状态、节点收藏、日志与设置逐项说明 |
| [配置分享链接](配置分享链接) | `bin://` 链接的格式、容错处理与安全注意 |
| [服务器端部署](服务器端部署) | 用一条命令在 Linux 服务器上搭中转节点 |
| [常见问题](常见问题) | 后端未连接、daemon 装不上、节点显示异常等 |
| [构建与开发](构建与开发) | 依赖安装、CMake 选项、编译、测试与打包 |
| [版本与更新](版本与更新) | 版本号来源、更新源、Release 资产命名 |
| [参与贡献](参与贡献) | 代码规范、模块边界、测试与翻译要求 |

## 下载

| 形态 | 文件名 | 适合场景 |
|---|---|---|
| 安装版 | `bineasytier_v1.2.6_windows_amd64_setup.exe` | 长期使用，带开始菜单项、卸载入口与开机自启 |
| 便携版 | `BinEasyTier-1.2.6.exe` | 临时机器或 U 盘，双击解压即用，不写安装记录 |

全部版本见 [Gitee Releases](https://gitee.com/Ru_Liu/bineasytier/releases) 与 [GitHub Releases](https://github.com/houdun-binge/bineasytier/releases)（资产同名）；已安装用户可在「设置 → 检查更新」直接升级。

## 技术栈与结构

```text
QML 界面层     MainV2.qml / pages / components / ui（theme · controls · shell · primitives）
     │  ViewModel 与 signal
核心层         core/（settings · viewmodels · nettools）
     │
基础服务       config（TOML / bin://）· sqlite_repository · daemon_service（JSON-RPC）· log · platform
     │  命名管道 bineasytier-daemon.sock
后端服务       bineasytier-daemon（基于 EasyTier，独立服务名）
```

- CMake 3.16+，Qt 6.8+（Core / Sql / Network / Test / Quick / Widgets / Concurrent / Svg / QuickDialogs2 / QuickEffects）
- C++20、SQLite、OpenSSL；构建 daemon 时需要 Boost.Asio
- 45 项自动化测试：单元、ViewModel、QML 冒烟、布局探针与快照抓帧；在线节点分段另有 11 个契约用例锁定类别判定与段序

## 许可与致谢

- 本项目以 **Apache License 2.0** 分发（v1.2.6 及更早版本为 LGPL-3.0），第三方组件清单见仓库 [THIRD_PARTY_NOTICES.md](https://gitee.com/Ru_Liu/bineasytier/blob/master/THIRD_PARTY_NOTICES.md)。
- 组网内核与服务端能力来自 [EasyTier](https://github.com/EasyTier/EasyTier)（LGPL-3.0）。
- 界面框架为 [Qt](https://www.qt.io/)（LGPL-3.0 / 商业双许可）。

---

卡住了？先看 [常见问题](常见问题)；仍未解决请到 [Issues](https://gitee.com/Ru_Liu/bineasytier/issues) 附上版本号与日志片段。

[快速开始](快速开始) · [功能指南](功能指南) · [配置分享链接](配置分享链接) · [服务器端部署](服务器端部署) · [常见问题](常见问题) · [构建与开发](构建与开发) · [版本与更新](版本与更新) · [参与贡献](参与贡献)
