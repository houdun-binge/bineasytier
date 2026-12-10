# 第三方组件声明（Third-Party Notices）

BinEasyTier 本项目代码以 [Apache License 2.0](LICENSE) 分发。以下第三方组件以独立文件随安装包分发，按其各自许可授权，本项目不修改其许可。

| 组件 | 版本 | 许可证 | 用途 | 来源 |
|---|---|---|---|---|
| EasyTier（easytier_ffi.dll） | 2.6.4 | LGPL-3.0 | 去中心化组网内核（独立进程加载） | https://github.com/EasyTier/EasyTier |
| WinDivert（WinDivert64.sys / Packet.dll） | 2.2 | GPL-3.0 或商业双许可 | Windows 数据包捕获与注入驱动 | https://reqrypt.org/windivert.html |
| Qt 6 | 6.8+ | LGPL-3.0 / 商业双许可 | 应用框架（动态链接） | https://www.qt.io/ |
| SWB-QML-UI | — | MIT | QML UI 组件库 | 见 `ThirdParty/SWB-QML-UI/`（含 LICENSE） |
| qr-code-generator（qrcodegen） | — | MIT | 分享链接二维码生成 | https://github.com/nayuki/QR-Code-generator |
| toml++ | — | MIT | 实例配置 TOML 解析 | https://github.com/marzer/tomlplusplus |

## WinDivert 分发说明

WinDivert 采用 GPL-3.0 与商业许可双许可模式。本安装包按 **GPL-3.0** 路径免费分发其运行时文件（`WinDivert64.sys`）。依据其许可要求，对应源码可在官方仓库获取：
https://reqrypt.org/windivert-source.html

`WinDivert64.sys` 作为独立驱动文件与本项目可执行文件在存储/分发介质上分离（mere aggregation），不构成单一衍生作品。

## EasyTier LGPL-3.0 合规说明

`easytier_ffi.dll` 以独立动态库形式加载于独立守护进程（`bineasytier-daemon.exe`），符合 LGPL 对「可独立替换的组件」要求；其源码可在上游仓库获取（见上表）。对 LGPL 组件本身的修改请遵循 LGPL-3.0 并向上游贡献。

---

*以上信息以各组件官方仓库最新声明为准。*
