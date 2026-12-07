# BinEasyTier 对 SWB-QML-UI 的本地修改记录

上游来源：<https://github.com/xxmzwf/SWB-QML-UI>（MIT License，作者 xxmzwf）。
本目录是 vendored 副本，升级上游时请对照本文件重新套用以下修改。

## 目录裁剪（非代码修改）

- 删除 `examples/`、`assets/`（截图）与 `docs/` 目录；`SWB_BUILD_EXAMPLES` 嵌入时本就默认关闭。
- `docs/CONTROLS.md`、`docs/CONTROLS-Chinese.md`、`docs/README-Chinese.md` 提升到库根目录。

## 新增文件（上游不存在）

- `assets/theme.qrc` + `assets/sun.svg` + `assets/moon.svg`：SwbTheme 明暗切换专属图标
  （取自上游 `examples/assets/icons/`，BinEasyTier 侧边栏主题切换按钮使用），
  资源前缀 `/swb/theme`（即 `qrc:/swb/theme/sun.svg`）。
  注意：上游原有的 `assets/`（截图）已被裁剪删除，现目录为 BinEasyTier 新建的图标资源目录。
  该 qrc 由宿主根 `CMakeLists.txt` 加入 `BinEasyTier` 源列表经 AUTORCC 编译，
  未改动库自身的 `components/CMakeLists.txt`。

## CMakeLists.txt 补丁

1. **Qt 版本要求 6.10 → 6.8**：`qt_standard_project_setup(REQUIRES 6.8)`。
   宿主仓库（BinEasyTier）及其 CI 基于 Qt 6.8；库内版本敏感 API
   （`Popup.popupType` 等）自 Qt 6.8 起可用，上游仅声明未测试 6.8。
   注意：`T.ContextMenu` 附加属性在 aqt 6.8.3 构建中实际不存在
   （"Non-existent attached object"），相关控件已按下方源码补丁改写。
2. **QT_PATH 默认值**：上游默认硬编码 Windows 路径 `D:/Code/Libs/Qt/...` 并无条件追加到
   `CMAKE_PREFIX_PATH`；改为默认为空，且仅在路径存在时追加。
3. **移除 QuickVectorImage 组件**：`find_package` 与 `target_link_libraries(SwbControls)`
   不再引用 `QuickVectorImage` / `QuickVectorImageHelpers`（配合下方 SwbIconLabel 源码补丁）。
4. **移除 QuickEffects 组件**：库根 `find_package(Qt6 REQUIRED COMPONENTS Quick QuickEffects)`
   改为仅 `Quick`，`target_link_libraries(SwbControls)` 移除 `Qt6::QuickEffects`
   （aqt 默认归档与 deepin crimson 源的 Qt 6.8 均不含 Qt6QuickEffects 开发配置）。

## 源码补丁

- **`components/SwbIconLabel.qml`**：移除 `import QtQuick.VectorImage(.Helpers)`、
  `useCurveRenderer`/`hasExplicitIconColor` 属性与 `vectorIconComponent`（CurveRenderer 路径），
  SVG 图标统一经 `IconImage`（QtQuick.Controls.impl，随 QtQuick 标配）按 DPR 栅格化渲染。
  原实现中 VectorImage 仅服务"Windows 且图标未着色"的分支，其余平台本就走 IconImage/IconLabel。
- **`components/SwbProgressBar.qml`**：移除 `import QtQuick.Effects`、`MultiEffect`
  渲染块与仅为遮罩服务的 `progressMask`（layer 纹理），indeterminate 扫掠动画源
  （本身已带圆角 + `clip: true`）改为直接显示。
- **六个文本控件（SwbTextField / SwbSearchField / SwbTextArea / SwbSpinBox /
  SwbDoubleSpinBox / SwbComboBox）**：`T.ContextMenu.menu` 附加属性挂载编辑菜单
  改为"普通 Menu 子对象 + TapHandler（右键）popup()"——该附加属性在 aqt 6.8.3
  构建中不存在（Non-existent attached object），整控件连带加载失败；`popup()`
  无参在光标处弹出，与附加属性行为一致。SwbTextField/SwbSearchField/SwbTextArea
  随之移除仅剩此用途的 `import QtQuick.Templates as T`。
- **六个文本控件（SwbTextField / SwbSearchField / SwbTextArea / SwbSpinBox /
  SwbDoubleSpinBox / SwbComboBox）的内置右键菜单改为懒创建**：原实现让每个文本控件
  常驻一份 `SwbTextEditingContextMenu`（`SwbMenu` + 7 个 `SwbMenuItem`，每项还带
  3 个 `Canvas` 手绘图标），配置编辑器这类一次建出上百个输入控件的页面要为此付出
  很大的内存代价（宿主实测：把运行状态页日志 `SwbTextArea` 上的常驻菜单去掉后，
  该页堆内存下降约 30MB）。现改为
  `Loader { active: false; sourceComponent: SwbTextEditingContextMenu { … } }`，
  右键 `TapHandler` 首次触发时才置 `active = true` 再 `popup()`，只有真正用过右键
  菜单的控件才承担这份开销。注意 `SwbSpinBox` / `SwbDoubleSpinBox` / `SwbComboBox`
  的菜单挂在 `contentItem` 内部，原先写的是 `editor: parent`，内联组件里 `parent`
  不再指向 contentItem，已改为显式 id（`valueInput` / `editField`）。
- **`components/SwbTextEditingContextMenu.qml`**：七个文本编辑动作
  （`UndoAction`/`RedoAction`/`CutAction`/`CopyAction`/`PasteAction`/`DeleteAction`/
  `SelectAllAction`）为 Qt 6.9 才引入 QtQuick.Controls.impl 的类型，Qt 6.8 上报
  `RedoAction is not a type`，导致菜单连同所有文本控件整体加载失败。改为普通
  `Action` 直调编辑器既有 API（`undo/redo/cut/copy/paste/remove/selectAll` 与
  `canUndo/canRedo/canPaste/selectedText/selectionStart/selectionEnd`，Qt 5 起即有，
  TextInput 与 TextArea 通用），`icon.name` 保留以驱动 Canvas 手绘图标；菜单项文案
  为中文 qsTr 源串（vendored 库不纳入宿主 .ts 翻译体系）。

## 宿主构建接线（记录，不在本目录内）

- 宿主根 `CMakeLists.txt`：`add_subdirectory(ThirdParty/SWB-QML-UI)`，并（仅非 DDE 构建）
  `target_link_libraries(BinEasyTier PRIVATE SwbControls SwbControlsplugin)`。
  `find_package(Qt6 ...)` 不要求 `QuickEffects`（SWB 补丁后零依赖，且 aqt 默认归档与
  crimson 均无此组件开发配置）。
- **静态集成**（按上游 README Option 1 的静态变体）：宿主在 `add_subdirectory` 之前
  `set(BUILD_SHARED_LIBS OFF)`，SwbControls 与自动生成的 QML 插件均成为静态库，
  编译产物全部链入可执行文件——部署不再携带 `libSwbControls.so`，
  打包脚本对 `*.a` 的既有跳过规则即覆盖静态库产物。
  静态集成必须同时链接 `SwbControlsplugin`（QML 插件与类型注册），否则模块加载即失败。
- QML 侧直接 `import SwbControls`，模块资源位于 `qrc:/qt/qml/SwbControls`，
  引擎默认路径即可解析。
- 运行时 QML 依赖仅 QtQuick / QtQuick.Controls(.Basic/.impl) / QtQuick.Layouts——
  均为发行版标配/常规拆包，无 addon 依赖；打包 deb 无需额外 VectorImage /
  QuickEffects 依赖（见"源码补丁"）。

## 品牌主题补丁：奶油暖调 + 青绿强调（BinEasyTier v1.1）

为对齐 LightTier 式的「轻盈、克制」视觉，在库内统一改调色板，应用侧无需逐页改色：

- `components/SwbPalette.qml`：**浅色与暗色两套色值全部替换**为奶油暖调
  - 浅色：底 `#faf7f1`、卡片/弹层 `#fffdf9`、边框 `#e7dfd2`、文字 `#2c2823`、
    次要文字 `#8a8175`、强调（primary）青绿 `#2e7d6e`
  - 暗色：底 `#191612`、卡片 `#221e18`、边框 `#33f0eae0`、文字 `#f0eae0`、
    强调薄荷 `#6fbfad`
  - 新增 `shadow` token（卡片投影底色：浅色暖棕 `#6b5540` / 暗色黑）
  - 派生色公式（primaryHover/secondaryHover/focusRing 等）保持与上游一致，
    以保证 `SwbStyle` 的自定义检测逻辑不变
- `components/SwbTheme.qml`：
  - 透传 `shadow`
  - `radius: 10 → 14`，`radiusSm: radius - 3`
  - `animationDuration: 150 → 180`（过渡更缓，配合轻盈观感）
- 宿主侧 `src/qml/components/Card.qml` 用两层低透明度圆角矩形叠加出柔和投影
  （`theme.withAlpha(theme.shadow, ...)`），**不引入 QtQuick.Effects 依赖**；
  宿主 `src/qml/components/Theme.qml` 的状态色同步降饱和
  （绿 `#4f9d69` / 橙 `#d08a3e` / 红 `#c9553f` / 蓝 `#4a7fa5`）。

## 间距节奏补丁：4pt 刻度 + 卡片三档内边距

为让各页面垂直节奏统一，在库里补一套间距 token，宿主页面只从刻度取值：

- `components/SwbTheme.qml` 新增：
  - `spaceXs/Sm/Md/Lg/Xl/2Xl` = 4 / 8 / 12 / 16 / 20 / 28（4pt 网格）
  - `cardPaddingTight/cardPadding/cardPaddingRoomy` = 14 / 16 / 20（卡片内边距三档）
- `components/SwbStyle.qml`：以上 token 全部透传，保留单实例覆盖能力
- 宿主 `src/qml/components/Card.qml`：
  - 新增 `density`（`"tight"` / `"base"` / `"roomy"`），内边距随档位取 14 / 16 / 20
  - `contentSpacing` 默认改为 `-1`，表示「跟随档位」：tight 8 / base 12 / roomy 16；
    显式赋值（含 `0`）时以显式值为准，保持旧页面兼容
- 页面侧取用规则：卡片之间 `spaceMd/spaceLg`，卡片内元素 `spaceSm/spaceMd`，
  页面四周留白 `spaceLg`，主面板用 `roomy`、常规卡 `base`、列表行与内嵌小块 `tight`

## 页签指示条改用品牌强调色

`components/SwbTabButton.qml` 的 `line` 变体指示条底色由 `theme.foreground`
改为 `theme.primary`：默认黑/白粗条在米色底上过重，换成青绿强调色后与
选中文字、侧边栏胶囊保持同一套语义。
- **`components/SwbStyle.qml`**：补上缺失的 `shadow` 令牌（`property color shadow: palette.shadow`）。
  SwbStyle 本应逐项镜像 SwbTheme 的颜色令牌，但唯独漏了 `shadow`——宿主 Card 组件
  以 `theme.shadow`（SwbStyle 实例）读取时拿到 `undefined`，`Qt.rgba(undefined.r, …)`
  绑定报错，Rectangle 颜色回退为默认纯白且不透明：亮色主题下卡片外圈是白环
  （与米白底色几乎同色，看不出来），暗色主题下成为刺眼的 3px 纯白描边。
  上游文件未改动此问题，属宿主实测发现的缺陷。
