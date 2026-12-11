# BinEasyTier 1.2.6

v1.2.5 的修复版，并首次提供 Linux 桌面版——根治「对话框散架 / 内容溢出 / 位置贴底」问题，并包含悬浮提示修复与 daemon 安全加固。本包为对已发布 v1.2.6 的替换更新，包含全部修复。

## 修复

- **对话框散架真根因**（覆盖此前 `Popup.Window` 方案）：对话框基座 `contentItem` 为纯 `Item`，不聚合子项隐式尺寸，导致弹窗高度恒为最小值（76px），内容溢出渲染、居中按残值计算贴底。现 `contentItem` 以 `childrenRect` 聚合子项隐式尺寸，弹窗高度精确包裹内容；基座回归 `Popup.Item` + 无边框自绘壳，避免原生窗口双重标题。导出 URL、导入配置、剪贴板导入确认等全部对话框一并修复。
- **弹窗自动居中**：C++ 定位器按真实内容尺寸计算位置，弹窗始终居中于父窗口；窗口缩放、换屏后重新定位仍保持居中。
- **更新提示按钮语义**：清单里没有本平台安装包时，弹窗主按钮文案是「前往下载」，但旧实现仍按下载处理，会把发布页 HTML 存成安装包再问要不要运行；现在改为直接打开发布页。
- **数据接管容错**：`bineasytier.db` 存在但为 0 字节（创建时被打断的残骸）时，不再被当成有效库挡住宿旧 `binet.db` 接管。
- **滚动容器滚动条**：自定义 `ScrollBar` 替换模板默认实例时丢了定位/尺寸绑定，滚动条一直停在控件左上角（8×8）、既看不到也拖不动，设置页还会漏出一个 4×4 残点；现已补回绑定，滚动条贴右/下边缘按内容比例显示。
- **旧库接管补全**：上一代 `binet.db` 接管为 `bineasytier.db` 时连同 `-wal`/`-shm` 一起搬迁，异常退出后最近一次写入不会再落在旧 WAL 里丢失。
- **悬浮提示气泡**：实例列表与收藏操作按钮的 `ToolTip` 直接继承模板基类，缺少 `implicitWidth/implicitHeight`，气泡恒为 0×0，文字裸飘并压住按钮图标。现补齐隐式尺寸，并按锚点居中、贴窗口边缘自动夹取，顶边空间不足时翻转到下方显示。

## 改进

- **daemon 安全加固**：命名管道 ACL 收紧至当前用户；内核 FFI 依赖下载增加 SHA-256 校验。
- **发布工程**：新增版本同步脚本与发布资产一致性校验，CI 发布前自动比对 `update.json` 与实际产物体积/校验和。

## 其他

- README / Wiki 的文档入口与截图改为相对路径，GitHub 与 Gitee 双平台自适应渲染
- 清理文档与 daemon 拉取地址中的历史命名残留

## 升级说明

- v1.2.5 / v1.2.6 用户直接覆盖安装即可；配置与分享链接格式不变，旧链接可正常扫码/粘贴导入
- 客户端「检查更新」会自动收到 1.2.6 提示

## Linux 版（新增）

- 提供 `.deb` 安装包：`bineasytier_v1.2.6_linux_amd64.deb` / `..._linux_arm64.deb`
- 支持 Ubuntu 22.04+、Debian 12+、Deepin 23；**包内自带 Qt 6.8.3 运行时**（`/opt/bineasytier`），不要求系统安装 Qt 6.8
- 安装：`sudo apt install ./bineasytier_v1.2.6_linux_amd64.deb`，随后从应用菜单启动；首次运行会通过 pkexec 注册并启动 `bineasytier-daemon.service`
- 托盘依赖桌面环境的 StatusNotifier 支持（DDE/Deepin 原生可用；GNOME 需装 AppIndicator 扩展）
- 卸载：`sudo apt remove bineasytier`（会同时停止并移除 daemon 服务）

## 下载

| 包 | 说明 |
|---|---|
| `bineasytier_v1.2.6_windows_amd64_setup.exe` | 安装版（推荐，含安装向导、卸载入口与开机自启） |
| `BinEasyTier-1.2.6.exe` | 便携版（单文件，免安装，双击解压即用） |
| `bineasytier_v1.2.6_linux_amd64.deb` | Linux 安装版（amd64，自带 Qt 运行时） |
| `bineasytier_v1.2.6_linux_arm64.deb` | Linux 安装版（arm64，自带 Qt 运行时） |

45 项自动化测试 Windows + offscreen 双基线全绿。
