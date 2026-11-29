## 版本发行说明 —— BinEasyTier 1.0.0（基于上游 QtEasyTier 3.3.0）

### 主要更新内容

1. 主线版本 UI 改为使用 SWB-QML-UI 库
2. 优化部分 UI 显示动效
3. 支持手动设置亮色暗色主题
4. 新增国际化语言支持，现支持 **简中** / **繁中** / **English**
5. 修复子网代理运行协议设置不生效的问题
6. 实例配置->高级设置->默认加密协议改为 TCP，与上游对齐
7. 初始节点、监听地址、代理子网等列表设置项支持修改已经添加的项
8. DDE 版本全部 UI 组件采用 DTK 组件库进行重写，带来更加原汁原味的体验
9. DDE 托盘插件限制最大高度，使用滚动条展示更多内容
10. Daemon 使用 C++ Boost.Asio 库进行重构，更加稳定高效
11. 一些其他的修复与优化

### Windows 安装包

`package/windows/package.nsi` 是 NSIS 3 安装脚本，`build_installer.sh` 封装了完整编译流程：

```bash
cd package/windows
./build_installer.sh 1.0.0
# 产物：dist/bineasytier_v1.0.0_windows_amd64_setup.exe
```

安装包行为：

- 图形化安装向导：欢迎 → 许可协议 → 组件选择 → 安装目录 → 安装进度 → 完成
- 默认为所有用户安装到 `C:\Program Files\BinEasyTier`（需管理员权限）
- 写入注册表：应用信息键、`App Paths\BinEasyTier.exe`、控制面板「程序和功能」卸载项（含安装体积）
- 创建开始菜单项与桌面快捷方式（桌面快捷方式可在组件页取消）
- 安装完成后注册并启动 `binet-daemon.sock` 后台守护服务
- 卸载时先停止并移除服务再删除文件，避免 `binet-daemon.exe` 被占用；同时清理注册表与快捷方式
- 覆盖升级时自动停止旧服务并沿用原安装目录

依赖：`makensis`（MSYS2 下 `pacman -S mingw-w64-ucrt-x86_64-nsis`）。

单文件便携版仍可用 `7z.sfx` + payload 方式生成，二者互不影响。
