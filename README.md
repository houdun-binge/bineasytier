# BinEasyTier

BinEasyTier 是一个基于 Qt 6 / C++ 的 EasyTier 桌面客户端，由 [QtEasyTier](https://gitee.com/qteasytier/qt-easy-tier) 二次开发而来的独立优化版本。它提供直观的图形界面，帮助用户轻松配置和管理虚拟网络，实现跨网络设备的安全通信。

![应用截图](/assets/docs/readme.png)

## 与上游 QtEasyTier 的主要差异

本版本为独立优化版本，主要改动：

- **无内置公共节点**：移除上游内置的公共节点数据源，节点完全由使用者自行管理，开箱即纯净
- **配置分享链接 `bin://`**：配置导出/导入链接前缀调整为 `bin://`（同时兼容上游的 `qtet://` 链接），解码过程增加去空白、去引号等容错处理，复制粘贴更省心
- **节点延迟测速**：收藏节点页支持一键 TCP 测速，并发测试全部节点并按延迟着色展示，选节点不再靠猜
- **一键复制虚拟 IP**：运行状态页可直接复制本机虚拟 IP
- **独立品牌标识**：全新应用图标与命名，全局组件（含后台 daemon 服务名 `binet-daemon.sock`）独立于上游，可与原版共存不冲突

## 功能特性

- 网络实例配置管理：创建、重命名、删除、导入和导出配置
- 一键启动/停止：从配置列表直接控制指定网络实例
- 运行状态查看：展示节点信息、运行日志和后端连接状态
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

## 配置分享链接格式

```
bin://<base64url 编码的配置数据>
```

- `bin://` 为本项目默认前缀
- 解码兼容上游 `qtet://` 前缀
- 支持前后空白、包裹引号、链接内部空白等常见粘贴容错

## 开源许可

本项目基于 [QtEasyTier](https://gitee.com/qteasytier/qt-easy-tier) 二次开发，依据 **GNU Lesser General Public License v3.0（LGPL-3.0）** 开源分发，详见 [LICENSE](LICENSE)。

本项目依赖的核心组件：

- [EasyTier](https://github.com/EasyTier/EasyTier) — 简单、去中心化的异地组网方案（MIT）
- [Qt](https://www.qt.io/) — 跨平台应用框架（LGPL-3.0 / 商业双许可）

感谢上游项目 QtEasyTier 与 EasyTier 的开源贡献，BinEasyTier 的存在离不开它们。
