# BinEasyTier

BinEasyTier 是一个基于 **Qt 6 / C++20** 的 [EasyTier](https://github.com/EasyTier/EasyTier) 桌面客户端。它把 EasyTier 的去中心化组网能力包装成图形化配置、运行监控与节点管理，让「跨网络设备的安全通信」变成点几下鼠标的事。

![总览页：统计卡、配置卡片与筛选](https://gitee.com/Ru_Liu/bineasytier/raw/master/assets/docs/readme.png)

![运行状态页：实时流量曲线与分段节点列表](https://gitee.com/Ru_Liu/bineasytier/raw/master/assets/docs/detail.png)

## 它和其它 EasyTier 客户端有什么不同

| 关注点 | BinEasyTier 的做法 |
|---|---|
| 节点来源 | 完全自管，不自带任何公共节点列表，开箱即纯净 |
| 界面 | 自研 BinEasytierUI v2 设计系统（token 化主题 + 18 个控件 + 无边框窗口壳），不是套壳的原生控件 |
| 材质 | 简洁 / 柔光玻璃 / 清透磨砂三档，明暗主题各有一套配色 |
| 节点识别 | 在线节点按「本机 → 用户节点 → 服务器节点」分段，类别色条 + 徽标 + 段内计数 |
| 后端 | 独立守护进程 `bineasytier-daemon`，服务名与数据文件全部独立命名，可与其它客户端共存 |
| 打包 | Windows 提供安装版与单文件便携版，Qt 运行时已内置，目标机无需装 Qt |

## 主要能力

**组网与配置**

- 四步新建向导（模式 → 基本参数 → 对等节点 → 确认启动），快速加入 / 自建网络 / TOML 导入三条路径
- 配置导入导出、`bin://` 分享链接（复制粘贴带容错）
- 配置卡片带特征标签（私有 / 低延迟 / KCP / 静态 IP，最多 3 个），支持关键字 + 状态 + 标签三条件组合筛选
- 一键启动 / 停止，紧凑实例列表，悬浮显示重命名与删除

**运行监控**

- 实时流量面板：RX/TX 双曲线约 3 分钟滚动历史，展示当前速率与累计收发量
- 在线节点分段：本机 / 用户节点 / 服务器节点三段，段首带图标、名称、段内计数与说明
- 每行显示类别徽标、链路类型（TCP / UDP / P2P / Relay）、延迟与单节点收发流量
- 「段内按延迟」开关只重排段内顺序，类别顺序始终稳定
- 本机虚拟 IP 一键复制、运行日志导出

**体验**

- 三语界面：简体中文 / 繁體中文 / English，切换即时生效
- 系统托盘常驻，关闭窗口不退出；支持开机自启与 `--autostart` 静默启动
- 应用内检查更新（更新源指向 Gitee Release）
- 底部状态栏显示后端连接状态，断连整条转红并提供「重新连接」

## 平台

| 平台 | 状态 | 说明 |
|---|---|---|
| Windows 10 / 11 x64 | 官方构建 | 仅适配 MinGW64(UCRT) 工具链，不面向 MSVC |
| Linux / Deepin | 可自行构建 | 提供独立的 DTK 界面树（`BUILD_WITH_DDE=ON`）；Deepin 另有托盘插件 |
| macOS | 未支持 | 无构建配置 |

## 从这里开始

| 页面 | 内容 |
|---|---|
| [快速开始](快速开始) | 选版本、装服务、创建或加入第一个网络 |
| [功能指南](功能指南) | 配置管理、运行状态、节点收藏、日志与设置逐项说明 |
| [配置分享链接](配置分享链接) | `bin://` 链接的格式、容错与安全注意 |
| [服务器端部署](服务器端部署) | Linux 服务器一条命令搭中转节点 |
| [常见问题](常见问题) | 后端未连接、daemon 装不上、节点显示异常等 |
| [构建与开发](构建与开发) | 依赖、CMake 选项、编译、测试、打包 |
| [版本与更新](版本与更新) | 版本号规则、更新源、Release 资产 |
| [参与贡献](参与贡献) | 代码规范、模块边界、测试与翻译要求 |

## 下载与许可

- 安装版：`bineasytier_vX.Y.Z_windows_amd64_setup.exe`（推荐，含安装向导）
- 便携版：`BinEasyTier-X.Y.Z.exe`（单文件，双击解压即用）

全部版本见 [Gitee Releases](https://gitee.com/Ru_Liu/bineasytier/releases)。

本项目以 **GNU Lesser General Public License v3.0（LGPL-3.0）** 分发。内核与服务端能力来自 [EasyTier](https://github.com/EasyTier/EasyTier)（MIT），界面框架为 [Qt](https://www.qt.io/)（LGPL-3.0 / 商业双许可）。
