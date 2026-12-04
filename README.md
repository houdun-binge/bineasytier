# BinEasyTier

BinEasyTier 是一个基于 Qt 6 / C++ 的 [EasyTier](https://github.com/EasyTier/EasyTier) 桌面客户端，围绕 EasyTier 的去中心化组网能力提供图形化配置、运行监控与节点管理，帮助用户把跨网络设备的安全通信配置变成点几下鼠标的事。

![应用截图](/assets/docs/readme.png)

![配置详情页](/assets/docs/detail.png)

## 核心特性

BinEasyTier 在 EasyTier 之上重新设计了整个客户端界面与交互，主要特性如下：

- **节点完全自管**：不自带任何公共节点数据源，节点全部由使用者自行维护，开箱即纯净
- **配置分享链接 `bin://`**：配置导出/导入链接前缀为 `bin://`（同时兼容旧版 `qtet://` 链接），解码过程增加去空白、去引号等容错处理，复制粘贴更省心
- **节点延迟测速**：收藏节点页支持一键 TCP 测速，并发测试全部节点并按延迟着色展示，选节点不再靠猜
- **总览式首页**：侧边栏改为「图标 + 文字」导航，首页为统计卡（运行中/已停止/配置总数）+ 白色配置卡片网格；卡片带配置特征标签（私有/低延迟/KCP/静态 IP 等，最多 3 个，其余折成 +N），直接提供运行/停止/查看详情与右键菜单，点卡片进入详情
- **配置筛选与搜索**：总览页支持按关键字（名称 / 虚拟 IP / 主机名）、运行状态和特征标签三类条件组合筛选，标签芯片带数量且只列出当前配置里实际出现的标签；筛选即时生效，顶部显示「筛出 N 个 / 共 M 个」并支持一键清除，配置多了也不用翻卡片找
- **紧凑实例列表**：详情页左栏每个配置压成一行——状态点 + 名称 + IP/节点/延迟副行 + 右侧圆形启停按钮，悬浮才出现重命名/删除
- **统一的卡片节奏**：日志、设置、节点收藏、运行状态四页按同一套卡片语言重排——标题 22 + 副标题、芯片式筛选条、开关分组分隔线、参数行左标签右控件、节点表格式单行列表
- **实例卡片升级**：运行中实例卡片以状态胶囊（运行中/启动中/已停止/错误）+ 两行布局展示虚拟 IP、节点数与最快节点延迟，延迟按绿/橙/红分级着色，运行中卡片带绿色描边
- **运行详情可视化**：运行状态页内置实时流量面板，RX/TX 双曲线随心跳滚动刷新（约 3 分钟历史），展示当前速率与累计收发量；节点列表支持按延迟排序，每个节点单独显示收发流量
- **底部状态栏增强**：后端连接时状态栏显示呼吸绿点，断连时整条状态栏转红告警并提供一键「重新连接」按钮
- **奶油暖调主题**：全套配色重制为奶油底 + 暖黑文字 + 低饱和青绿强调，卡片加柔和投影与 14px 圆角，明暗两套色板同步，长时间挂机不刺眼
- **一键复制虚拟 IP**：运行状态页可直接复制本机虚拟 IP
- **完整双语支持**：简体中文 / 繁體中文 / English 翻译全覆盖（447 条，零缺失）
- **独立品牌标识**：全新应用图标与命名，全局组件（含后台 daemon 服务名 `binet-daemon.sock`）全部独立命名，可与其它 EasyTier 客户端共存不冲突

## 功能一览

- 网络实例配置管理：创建、重命名、删除、导入和导出配置
- 一键启动/停止：从配置列表直接控制指定网络实例
- 运行状态查看：实时流量曲线（RX/TX）、按延迟排序的节点列表、单节点收发统计、运行日志和后端连接状态
- 安全模式支持：零信任架构，E2EE、Noise 握手、凭据验证等功能提升网络安全性
- 收藏节点管理：维护常用节点信息，支持批量测速
- 便携部署：支持打包为单文件 exe，点击即用

## 技术栈

- CMake 3.16+
- Qt 6.8+（QML / Qt Quick）
- SWB-QML-UI（内置的 shadcn 风格 QML 组件库，见 `ThirdParty/SWB-QML-UI`）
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
│   ├── viewmodels/                  暴露给 QML 的 ViewModel / Model
│   └── nettools/                    节点测速等网络工具服务
├── config/                          配置结构、TOML 序列化、校验、bin:// URL 编解码、daemon 载荷
├── sqlite_repository/               SQLite repository
├── daemon_service/                  daemon IPC、JSON-RPC 和 API 封装
├── system_tray/                     系统托盘与消息分发
├── log/                             日志基础设施
├── platform/                        平台相关实现（自启动、daemon 注册、字体）
└── qml/                             QML UI（UI 层）
```

更完整的开发说明见 [CONTRIBUTING.md](CONTRIBUTING.md)。

## 构建要求

请确保本机已安装：

- CMake 3.16 或更新版本
- 支持 C++20 的 C++ 编译器
- Qt 6.8 或更新版本，包含 `Core`、`Sql`、`Network`、`Test`、`Quick`、`Widgets`、`Concurrent`、`Svg`、`QuickDialogs2`、`QuickEffects`
- OpenSSL 库
- `git`，用于默认构建 `binet-daemon`

默认构建会克隆并编译 `binet-daemon`（基于 EasyTier daemon，服务名已独立为 `binet-daemon.sock`），因此需要可用网络。如果只想构建前端或进行离线验证，可以关闭后端构建。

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

### 单文件打包（Windows）

构建完成后，可用 `windeployqt` 收集运行时依赖，再用 7-Zip SFX 打包为单文件 exe：

```bash
cd build/Output
windeployqt BinEasyTier.exe
# 补齐 Qt 第三方依赖 DLL 后，用 7z.sfx + config.txt 打包
```

## Linux 服务器端一键部署

在 Linux 服务器上执行一条命令即可完成 EasyTier 节点部署（把 `网络名` / `密钥` 换成自己的）：

```bash
wget -O et-deploy.sh "https://gitee.com/Ru_Liu/binet/raw/master/scripts/easytier-server-deploy.sh" && sudo bash et-deploy.sh -n 网络名 -s 密钥
```

也支持交互式部署、GitHub 加速、指定内核版本与卸载（自动探测架构、下载内核、生成 TOML 配置、注册 systemd 服务）：

```bash
# 交互式部署
sudo bash scripts/easytier-server-deploy.sh

# 非交互式（指定网络名/密钥，走 GitHub 加速）
sudo bash scripts/easytier-server-deploy.sh \
    -n <网络名称> -s <网络密钥> \
    -p https://gh-proxy.org/

# 指定内核版本 / 卸载
sudo bash scripts/easytier-server-deploy.sh -v 2.6.4
sudo bash scripts/easytier-server-deploy.sh --uninstall
```

脚本特性：

- **国内直连可用**：默认从本仓库 Gitee Release 下载 EasyTier 内核（免加速、免代理），自动回退 GitHub 直连 / 加速代理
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

- `bin://` 为本项目默认前缀
- 解码兼容旧版 `qtet://` 前缀
- 支持前后空白、包裹引号、链接内部空白等常见粘贴容错

## 开源许可

本项目依据 **GNU Lesser General Public License v3.0（LGPL-3.0）** 开源分发，详见 [LICENSE](LICENSE)。

依赖与来源组件：

- [EasyTier](https://github.com/EasyTier/EasyTier) — 简单、去中心化的异地组网方案（MIT），本项目所对接的内核与服务端能力均由它提供
- [Qt](https://www.qt.io/) — 跨平台应用框架（LGPL-3.0 / 商业双许可）
- [SWB-QML-UI](ThirdParty/SWB-QML-UI) — 内置的 shadcn 风格 QML 组件库
- [QtEasyTier](https://gitee.com/qteasytier/qt-easy-tier) — 本项目早期版本的代码基座（LGPL-3.0）。当前版本在其基础上做了大量重构与重写，界面、交互与功能均已独立演进，仍按 LGPL-3.0 保留其原始版权声明与许可条款

感谢 EasyTier、Qt 与 QtEasyTier 的开源贡献。
