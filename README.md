# BinEasyTier

BinEasyTier 是一个基于 Qt 6 / C++ 的 [EasyTier](https://github.com/EasyTier/EasyTier) 桌面客户端，围绕 EasyTier 的去中心化组网能力提供图形化配置、运行监控与节点管理，帮助用户把跨网络设备的安全通信配置变成点几下鼠标的事。

<p align="center">
  <a href="https://wenwu.me"><img src="official-site.png" alt="官网：wenwu.me" width="720"></a>
  <br>
  <sub><b>官网 <a href="https://wenwu.me">wenwu.me</a></b> · 项目介绍 · 在线使用文档 · 安装命令一键复制</sub>
</p>

![总览页：统计卡、配置卡片与筛选](/assets/docs/readme.png)

![运行状态页：实时流量曲线与分段节点列表](/assets/docs/detail.png)

> 完整使用文档：[官网在线文档](https://wenwu.me/bineasytier/docs) · [Wiki](docs/wiki/首页.md)：快速开始 · 功能指南 · 服务器端部署 · 常见问题 · 构建与开发

## 核心特性

BinEasyTier 在 EasyTier 之上重新设计了整个客户端界面与交互，主要特性如下：

### 组网与配置

- **节点完全自管**：不自带任何公共节点数据源，节点全部由使用者自行维护，开箱即纯净
- **配置分享链接 `bin://`**：配置导出/导入链接前缀为 `bin://`（同时接受 `bineasytier://`），解码过程增加去空白、去引号等容错处理，复制粘贴更省心
- **节点延迟测速**：收藏节点页支持一键 TCP 测速，并发测试全部节点并按延迟着色展示，选节点不再靠猜
- **总览式首页**：侧边栏为「图标 + 文字」导航，首页为统计卡（运行中/已停止/配置总数）+ 配置卡片网格；卡片带配置特征标签（私有/低延迟/KCP/静态 IP 等，最多 3 个，其余折成 +N），直接提供运行/停止/查看详情与右键菜单
- **配置筛选与搜索**：总览页支持按关键字（名称 / 虚拟 IP / 主机名）、运行状态和特征标签三类条件组合筛选，标签芯片带数量且只列出当前配置里实际出现的标签；筛选即时生效，顶部显示「筛出 N 个 / 共 M 个」并支持一键清除
- **新建网络向导**：四步引导（模式选择 → 基本参数 → 对等节点 → 确认启动），快速加入、自建网络、TOML 导入三条路径直达，创建后可一键启动；参数步内置「高级」折叠区，可直接填 IPv6、出口节点、自定义路由与代理子网
- **紧凑实例列表**：详情页左栏每个配置压成一行——状态点 + 名称 + IP/节点/延迟副行 + 右侧圆形启停按钮，悬浮才出现重命名/删除
- **运行详情可视化**：运行状态页内置实时流量面板，RX/TX 双曲线随心跳滚动刷新（约 3 分钟历史），展示当前速率与累计收发量；本机虚拟 IP 一键复制
- **在线节点分段**：节点列表按「本机 → 用户节点 → 服务器节点」分段，每段带类别图标、段名与段内计数，段首注明该类别含义（本机虚拟地址 / 公共入口与中转）；每行左侧有类别色条与类别徽标，用户节点额外显示 TCP/UDP/P2P/Relay 链路类型；行内还带 NAT 类型（取 daemon 的 UDP 探测结果，未探测到时留空）；「段内按延迟」开关只重排段内顺序，类别顺序始终稳定，一眼就能分清哪台是自己的设备、哪个是公共入口
- **底部状态栏增强**：后端连接时状态栏显示呼吸绿点，断连时整条状态栏转红告警并提供一键「重新连接」按钮

### 界面与主题

- **三款界面主题，一键切换**：侧边栏底部「材质」行循环切换，选择自动持久化
  - **简洁**：经典实底配色，朴素清爽
  - **柔光玻璃**：表面半透明 + 底层主题色斑经高斯模糊铺满窗口，卡片加玻璃描边与顶部高光线，色块感柔和
  - **清透磨砂**：更清透的雾面质感——表面透明度更高，色斑更淡更匀（掺中性白雾斑），模糊更重，整体呈均匀磨砂雾面
- **明暗主题三态**：跟随系统 / 亮色 / 暗色，半透明材质在两种色系下分别调参保证文字对比度
- **BinEasytierUI v2 设计系统**：自研 token 化主题引擎（`BinEasytierTheme`：色板 / 间距 / 圆角 / 字阶 / 动效）+ 全套 Bin* 控件（按钮、开关、下拉、菜单、对话框、滚动条等 17 个），无边框窗口壳支持自绘标题栏、双击最大化与 Windows 11 圆角
- **奶油暖调配色**：奶油底 + 暖黑文字 + 低饱和青绿强调，卡片柔和投影与 14px 圆角，明暗两套色板同步，长时间挂机不刺眼

### 体验与工程

- **完整三语支持**：简体中文 / 繁體中文 / English 翻译全覆盖（565 条，零缺失），切换即时生效
- **自动检查更新**：应用内检测新版本并引导下载（更新源指向 Gitee Release）；设置页同时显示客户端、后端服务与内核三个版本，后端版本读自 `bineasytier-daemon --version`
- **系统托盘**：托盘图标 + 消息分发，支持开机自启与 `--autostart` 静默启动
- **独立品牌标识**：全新应用图标与命名，全局组件（含后台 daemon 服务名 `bineasytier-daemon.sock`）全部独立命名，可与其它 EasyTier 客户端共存不冲突
- **质量保障**：45 项自动化测试（单元 / ViewModel / QML 冒烟 / 布局探针 / 快照抓帧），深浅主题 × 三材质六组快照验收；在线节点分段另有 11 个契约用例锁死类别判定与段序

## 功能一览

- 网络实例配置管理：创建、重命名、删除、导入和导出配置
- 一键启动/停止：从配置列表直接控制指定网络实例
- 运行状态查看：实时流量曲线（RX/TX）、按延迟排序的节点列表、单节点收发统计、运行日志和后端连接状态
- 安全模式支持：零信任架构，E2EE、Noise 握手、凭据验证等功能提升网络安全性
- 收藏节点管理：维护常用节点信息，支持批量测速
- 便携部署：支持打包为单文件 exe，点击即用

## 下载安装

前往 [Gitee Releases](https://gitee.com/Ru_Liu/bineasytier/releases) 下载最新版本：

- **Windows 安装版**：`bineasytier_v1.2.6_windows_amd64_setup.exe`（推荐，含安装向导）
- **Windows 便携版**：`BinEasyTier-1.2.6.exe`（单文件，免安装，双击解压即用）
- **Linux（deb）**：`bineasytier_v1.2.6_linux_amd64.deb` / `bineasytier_v1.2.6_linux_arm64.deb`（Ubuntu 22.04+ / Debian 12+ / Deepin 23，**包内自带 Qt 6.8 运行时**，不要求系统装 Qt）

```bash
# Linux 安装（首次启动会通过 pkexec 注册并启动 bineasytier-daemon.service）
sudo apt install ./bineasytier_v1.2.6_linux_amd64.deb
# 卸载（同时停止并移除 daemon 服务）
sudo apt remove bineasytier
```

已安装用户可在应用内「设置 → 检查更新」直接升级。

## 最近更新（v1.2.6）

- **对话框散架真根因修复**：对话框基座改为按子项隐式尺寸聚合，导出 URL / 导入配置 / 剪贴板确认等全部弹窗不再内容溢出或贴底，并自动居中
- **悬浮提示气泡**：实例列表与收藏操作按钮的气泡按内容自适应、自动避让窗口边缘，不再压在图标上
- **滚动条修复**：补回自定义滚动条的定位绑定，滚动条正常贴在右 / 下边缘按比例显示，设置页左上角不再漏出 4×4 残点
- **数据接管容错**：上一代 `binet.db` 连同 `-wal` / `-shm` 整体接管为 `bineasytier.db`；0 字节的残骸库不再挡住宿旧库接管
- **更新提示按钮**：清单缺本平台安装包时，「前往下载」直接打开发布页，不再把发布页 HTML 当安装包下载
- **daemon 加固**：命名管道 ACL 收紧至当前用户，内核 FFI 依赖下载增加 SHA-256 校验
- **新增 Linux 桌面版**：提供 amd64 / arm64 的 `.deb`，自带 Qt 运行时，支持 Ubuntu 22.04+、Debian 12+、Deepin 23；画面与 Windows 版同一套共享前端

## 技术栈

- CMake 3.16+
- Qt 6.8+（QML / Qt Quick）
- BinEasytierUI v2：自研 token 化 QML 设计系统与控件库（`src/qml/ui/`）
- C++ 20
- SQLite
- OpenSSL
- Boost.Asio（Daemon 构建时需要）

## 目录结构

```text
src/
├── main.cpp                         应用入口
├── app/                             应用装配层（AppServices、QML singleton 注册）
├── core/                            应用核心层（UI 与基础服务之间的桥接）
│   ├── settings/                    设置持久化（settings3.json，原子写入）
│   ├── viewmodels/                  暴露给 QML 的 ViewModel / Model
│   └── nettools/                    节点测速等网络工具服务
├── config/                          配置结构、TOML 序列化、校验、bin:// URL 编解码、daemon 载荷
├── sqlite_repository/               SQLite repository
├── daemon_service/                  daemon IPC、JSON-RPC 和 API 封装
├── system_tray/                     系统托盘与消息分发
├── log/                             日志基础设施
├── platform/                        平台相关实现（自启动、daemon 注册、字体）
└── qml/                             QML UI
    ├── MainV2.qml                   主窗口（无边框壳，唯一共享前端入口）
    ├── components/                  页面级共用组件（侧边栏、卡片、向导等）
    ├── pages/                       业务页面
    └── ui/                          BinEasytierUI v2（theme 主题 token / controls 控件 / shell 窗口壳 / primitives 基元）
translations/                        三语翻译源（.ts），经 lupdate/lrelease 内嵌进可执行文件
tests/                               45 项自动化测试（含页面快照工具 tst_snapshot_pages）
tools/                               开发脚本（翻译回填、继承审计等）
package/windows/                     安装包脚本（Inno Setup 为主，保留 NSIS 旧脚本）
scripts/                             Linux 服务器一键部署脚本等
```

更完整的开发说明见 [CONTRIBUTING.md](CONTRIBUTING.md)，发布流程见 [RELEASE.md](RELEASE.md)。

## 构建要求

请确保本机已安装：

- CMake 3.16 或更新版本
- 支持 C++20 的 C++ 编译器
- Qt 6.8 或更新版本，包含 `Core`、`Sql`、`Network`、`Test`、`Quick`、`Widgets`、`Concurrent`、`Svg`、`QuickDialogs2`、`QuickEffects`
- OpenSSL 库
- `git`，用于默认构建 `bineasytier-daemon`

默认构建会克隆并编译 `bineasytier-daemon`（基于 EasyTier daemon，服务名已独立为 `bineasytier-daemon.sock`），因此需要可用网络。如果只想构建前端或进行离线验证，可以关闭后端构建。

Windows 当前仅适配 MinGW64(UCRT) 构建，不面向 MSVC / Visual Studio 生成器做兼容。

## 构建与运行

```bash
cmake -B build -S .
cmake --build build -j
./build/Output/BinEasyTier
```

所有可执行文件和库会输出到 `build/Output/`。

### Windows 依赖安装

Windows 下推荐使用 MSYS2 工具安装必要依赖（UCRT）：

打开 MSYS2 UCRT 终端，执行以下命令：

```bash
pacman -S  mingw-w64-ucrt-x86_64-gcc \
           mingw-w64-ucrt-x86_64-cmake \
           mingw-w64-ucrt-x86_64-ninja \
           mingw-w64-ucrt-x86_64-qt6-base \
           mingw-w64-ucrt-x86_64-qt6-declarative \
           mingw-w64-ucrt-x86_64-qt6-svg \
           mingw-w64-ucrt-x86_64-qt6-tools \
           mingw-w64-ucrt-x86_64-openssl \
           mingw-w64-ucrt-x86_64-boost \
           git
```

**您还需要将 MSYS2 UCRT 安装目录添加到环境变量 `PATH` 中**。

### 测试

```bash
cd build && ctest --output-on-failure
```

页面快照工具支持显式指定材质与主题，便于视觉回归：

```bash
BINEASYTIER_SNAPSHOT_DIR=/tmp/snap BINEASYTIER_SNAPSHOT_MATERIAL=frost BINEASYTIER_SNAPSHOT_THEME=dark \
    ./build/Output/tst_snapshot_pages.exe
```

### 单文件打包（Windows）

构建完成后，可用 `windeployqt` 收集运行时依赖，再用 7-Zip SFX 打包为单文件 exe：

```bash
cd build/Output
windeployqt BinEasyTier.exe
# 归正 qt.conf：windeployqt 会写入开发机构建目录的绝对 QmlImports 路径
../../package/windows/fix_qtconf.bat .
# 补齐 Qt 第三方依赖 DLL 后，用 7z.sfx + config.txt 打包
```

`package/windows/qt.conf` 是发布用的规范模板（`[Paths] Prefix = .`），任何一次重新部署后都应以它为准，避免把开发机绝对路径带进发布包。

## Linux 服务器端一键部署

在 Linux 服务器上执行一条命令即可完成 EasyTier 节点部署（把 `网络名` / `密钥` 换成自己的）。

国内服务器（Gitee 直连）：

```bash
wget -O et-deploy.sh "https://gitee.com/Ru_Liu/bineasytier/raw/master/scripts/easytier-server-deploy.sh" && sudo bash et-deploy.sh -n 网络名 -s 密钥
```

海外服务器（GitHub 直连）：

```bash
wget -O et-deploy.sh "https://raw.githubusercontent.com/houdun-binge/bineasytier/master/scripts/easytier-server-deploy.sh" && sudo bash et-deploy.sh -n 网络名 -s 密钥
```

也支持交互式部署、加速通道、指定内核版本与卸载（自动探测架构、下载内核、生成 TOML 配置、注册 systemd 服务）：

```bash
# 交互式部署
sudo bash scripts/easytier-server-deploy.sh

# 非交互式（指定网络名/密钥；所有下载源失败时可手动指定加速通道兜底）
sudo bash scripts/easytier-server-deploy.sh \
    -n <网络名称> -s <网络密钥> \
    -p https://gh-proxy.org/

# 指定内核版本 / 卸载
sudo bash scripts/easytier-server-deploy.sh -v 2.6.4
sudo bash scripts/easytier-server-deploy.sh --uninstall
```

脚本特性：

- **下载源多样化，自动回退**：Gitee Release（国内直连）→ GitHub 本仓库镜像 → EasyTier 官方 GitHub → 内置加速通道池（gh-proxy.org / ghfast.top 等自动轮询），全程无需手动干预
- **GitHub 资产镜像**：内核压缩包同步托管于本仓库 Gitee 与 GitHub Release（`server-bin-v2.6.4`），双平台任意一侧可用
- **完整性校验**：脚本内嵌官方 SHA256 校验和，下载后强制比对，防篡改
- 自动探测 CPU 架构（x86_64 / aarch64 / armv7 / riscv64 / loongarch64），缺失 `unzip` / `curl` 时自动安装
- 安装目录 `/opt/easytier`，配置文件 `/opt/easytier/config/*.conf`，与 EasyTier 官方一键脚本目录结构一致
- 服务名 `easytier-server`，不与官方脚本的 `easytier` / `easytier@<名称>` 服务冲突，可共存
- 重复执行只升级内核、保留已有配置；支持多配置文件同时启动

部署完成后在 BinEasyTier 客户端收藏节点中添加 `tcp://<服务器公网IP>:11010` 即可接入。

## 配置分享链接格式

```
bin://<base64url 编码的配置数据>
```

- `bin://` 为本项目默认前缀（同时接受 `bineasytier://`）
- 支持前后空白、包裹引号、链接内部空白等常见粘贴容错

## 开源许可

本项目依据 **Apache License 2.0** 开源分发，详见 [LICENSE](LICENSE)；第三方组件清单见 [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md)。

历史说明：v1.2.6 及更早版本按 GNU LGPL-3.0 声明发布，v1.2.7 起改用 Apache-2.0。

### 第三方组件

| 组件 | 许可证 | 说明 |
|---|---|---|
| [EasyTier](https://github.com/EasyTier/EasyTier) | LGPL-3.0 | 内核与服务端能力（`easytier_ffi.dll`，独立进程使用） |
| [WinDivert](https://reqrypt.org/windivert.html) | GPL-3.0 / 商业双许可 | Windows 数据包捕获驱动（`WinDivert64.sys`，随包分发） |
| [Qt](https://www.qt.io/) | LGPL-3.0 / 商业双许可 | 跨平台应用框架（动态链接） |
| [SWB-QML-UI](ThirdParty/SWB-QML-UI/) | MIT | QML 组件库（见其目录内 LICENSE） |
| [qrcodegen](https://www.nayuki.io/page/qr-code-generator-library) | MIT | 二维码生成 |
| [toml++](https://github.com/marzer/tomlplusplus) | MIT | TOML 解析 |

各组件以独立文件随安装包分发、按各自许可授权；Apache-2.0 仅约束本项目代码。

感谢 EasyTier 与 Qt 的开源贡献。
