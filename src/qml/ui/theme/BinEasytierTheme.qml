/*
 * BinEasytierTheme v2 — BinEasytierUI v2 设计系统 token 单例
 *
 * 三层 token：
 *   1. palette  语义色板（明 / 暗 / 跟随系统）
 *   2. metrics  间距 / 圆角 / 字号 / 控件高度 / 动效时长
 *   3. helper   withAlpha / adaptive 等工具函数
 *
 * 兼容性：语义色与间距沿用 SwbTheme 命名（primary/background/spaceSm …），
 * 页面从 SwbTheme 迁到 BinEasytierTheme 时 token 名不需要翻译，只需换前缀。
 * v2 新增：status 成功/警告/信息三态色、elevation 阴影、typography 字阶、
 * sidebar 专属表面色、focusRingWidth 动效曲线。
 *
 * 主题模式 mode："system" 跟随系统 / "light" / "dark"，
 * 由主壳绑定 SettingsViewModel.themeMode，控件内部一律读 darkMode。
 */
pragma Singleton

import QtQuick

QtObject {
    id: root

    // ==================== 主题模式 ====================
    /* "system" | "light" | "dark" */
    property string mode: "system"
    readonly property bool systemDark: Application.styleHints.colorScheme === Qt.Dark
    readonly property bool darkMode: mode === "dark" || (mode === "system" && systemDark)

    readonly property var _light: LightPalette {}
    readonly property var _dark: DarkPalette {}
    readonly property var palette: darkMode ? _dark : _light

    // ==================== 材质模式 ====================
    /* "classic" 简洁实底 | "glass" 柔光玻璃 | "frost" 清透磨砂，
       由主壳绑定 SettingsViewModel.uiMaterial。
       glass/frost 同属半透明材质族：background/surface/sidebar/popover 四个
       表面 token 透明化，窗口底层铺 BinEasytierGlassAmbient 模糊氛围层，
       控件无需逐个感知材质；两者仅透明度、色斑形态与模糊强度不同。 */
    property string materialMode: "classic"
    readonly property bool frost: materialMode === "frost"
    readonly property bool glass: materialMode !== "classic"

    // ==================== 语义色（沿用 SwbTheme 命名） ====================
    readonly property color primary:               palette.primary
    readonly property color primaryForeground:     palette.primaryForeground
    readonly property color primaryHover:          palette.primaryHover
    readonly property color secondary:             palette.secondary
    readonly property color secondaryForeground:   palette.secondaryForeground
    readonly property color secondaryHover:        palette.secondaryHover
    readonly property color accent:                palette.accent
    readonly property color accentForeground:      palette.accentForeground
    readonly property color accentHover:           palette.accentHover
    /* 半透明材质下四个表面透明化（frost 比 glass 更清透），classic 下与色板原值一致 */
    readonly property color background: glass ? withAlpha(palette.background,
                                              frost ? palette.frostBgAlpha : palette.glassBgAlpha)
                                             : palette.background
    readonly property color surface:   glass ? withAlpha(palette.surface,
                                              frost ? palette.frostSurfaceAlpha : palette.glassSurfaceAlpha)
                                            : palette.surface
    readonly property color sidebar:   glass ? withAlpha(palette.sidebar,
                                              frost ? palette.frostBgAlpha : palette.glassBgAlpha)
                                            : palette.sidebar
    readonly property color popover:   glass ? withAlpha(palette.popover,
                                              frost ? palette.frostPopoverAlpha : palette.glassPopoverAlpha)
                                            : palette.popover
    /* 材质专属：卡片顶部高光线与加强描边（classic 下无人消费） */
    readonly property color glassSheen:  frost ? palette.frostSheen  : palette.glassSheen
    readonly property color glassBorder: frost ? palette.frostBorder : palette.glassBorder
    readonly property color surfaceHover:          palette.surfaceHover
    readonly property color sidebarHover:          palette.sidebarHover
    readonly property color sidebarActive:         palette.sidebarActive
    readonly property color foreground:            palette.foreground
    readonly property color mutedForeground:       palette.mutedForeground
    readonly property color faintForeground:       palette.faintForeground
    readonly property color border:                palette.border
    readonly property color strongBorder:          palette.strongBorder
    readonly property color destructive:           palette.destructive
    readonly property color destructiveForeground: palette.destructiveForeground
    readonly property color destructiveBg:         palette.destructiveBg
    readonly property color destructiveBgHover:    palette.destructiveBgHover
    readonly property color ring:                  palette.ring
    readonly property color focusRing:             palette.focusRing
    readonly property color shadow:                palette.shadow
    readonly property color track:                 palette.track
    readonly property color handleColor:           palette.handleColor

    // ==================== v2 新增：状态三态色 ====================
    readonly property color statusSuccess:       palette.statusSuccess
    readonly property color statusSuccessBg:     palette.statusSuccessBg
    readonly property color statusWarning:       palette.statusWarning
    readonly property color statusWarningBg:     palette.statusWarningBg
    readonly property color statusInfo:          palette.statusInfo
    readonly property color statusInfoBg:        palette.statusInfoBg
    /* 兼容旧页面名：运行=绿 过渡=橙 错误=红 */
    readonly property color statusGreen:         statusSuccess
    readonly property color statusOrange:        statusWarning
    readonly property color statusRed:           destructive

    // ==================== metrics：圆角 ====================
    readonly property int radius:    12
    readonly property int radiusSm:  8
    readonly property int radiusMd:  10
    readonly property int radiusLg:  16
    readonly property int radiusXl:  20
    readonly property int radiusFull: 999

    // ==================== metrics：字号字阶 ====================
    readonly property int fontSize:        13
    readonly property int fontSizeSm:      12
    readonly property int fontSizeXs:      11
    readonly property int fontSizeCaption: 10
    readonly property int fontBody:        13
    readonly property int fontH3:          14
    readonly property int fontH2:          16
    readonly property int fontH1:          19
    readonly property int fontDisplay:     24
    readonly property int fontWeight:      Font.Medium

    // ==================== metrics：间距 ====================
    readonly property int spaceXs:  4
    readonly property int spaceSm:  8
    readonly property int spaceMd:  12
    readonly property int spaceLg:  16
    readonly property int spaceXl:  20
    readonly property int space2Xl: 28

    // ==================== metrics：控件尺寸 ====================
    readonly property int controlHeight:    34
    readonly property int controlHeightSm:  28
    readonly property int controlHeightLg:  40
    readonly property int iconSize:         16
    readonly property int handleSize:       14
    readonly property int trackThickness:   4
    readonly property int focusRingWidth:   3

    // ==================== metrics：卡片 ====================
    readonly property int cardPaddingTight: 14
    readonly property int cardPadding:      16
    readonly property int cardPaddingRoomy: 20

    // ==================== metrics：动效 ====================
    readonly property int durationFast:   120
    readonly property int durationNormal: 200
    readonly property int durationSlow:   320
    readonly property int animationDuration: durationNormal
    readonly property var easing: Easing.OutCubic
    readonly property var easingEmphasized: Easing.OutBack

    // ==================== v2 新增：elevation 阴影 ====================
    /* 多层阴影用 MultiEffect 或逐层矩形时按此取值 */
    readonly property int elevation1Blur: 10
    readonly property int elevation1Offset: 2
    readonly property int elevation2Blur: 24
    readonly property int elevation2Offset: 4
    readonly property int elevation3Blur: 40
    readonly property int elevation3Offset: 8

    // ==================== helper ====================
    function withAlpha(c, a) { return Qt.rgba(c.r, c.g, c.b, a) }

    /* 按当前色系取值：color: BinEasytierTheme.adaptive("#fff", "#111") */
    function adaptive(light, dark) { return darkMode ? dark : light }

    // ==================== 色板（内部组件） ====================
    component LightPalette: QtObject {
        readonly property color primary:               "#4f6af5"
        readonly property color primaryForeground:     "#ffffff"
        readonly property color primaryHover:          "#3f57e0"
        readonly property color secondary:             "#eef0f4"
        readonly property color secondaryForeground:   "#1a1d21"
        readonly property color secondaryHover:        "#e4e7ed"
        readonly property color accent:                "#10a88a"
        readonly property color accentForeground:      "#ffffff"
        readonly property color accentHover:           "#0d8f75"
        readonly property color background:            "#f5f6f8"
        readonly property color surface:               "#ffffff"
        readonly property color surfaceHover:          "#f2f4f7"
        readonly property color sidebar:               "#eef0f4"
        readonly property color sidebarHover:          "#e4e7ed"
        readonly property color sidebarActive:         "#dde2ea"
        readonly property color popover:               "#ffffff"
        readonly property color foreground:            "#191c20"
        readonly property color mutedForeground:       "#69707c"
        readonly property color faintForeground:       "#98a0ab"
        readonly property color border:                "#1e000000"
        readonly property color strongBorder:          "#33000000"
        readonly property color destructive:           "#e5484d"
        readonly property color destructiveForeground: "#ffffff"
        readonly property color destructiveBg:         "#1ae5484d"
        readonly property color destructiveBgHover:    "#2ee5484d"
        readonly property color ring:                  "#804f6af5"
        readonly property color focusRing:             "#4f6af5"
        readonly property color shadow:                "#26000000"
        readonly property color track:                 "#1a000000"
        readonly property color handleColor:           "#ffffff"
        readonly property color statusSuccess:         "#2ea653"
        readonly property color statusSuccessBg:       "#1a2ea653"
        readonly property color statusWarning:         "#dd8b08"
        readonly property color statusWarningBg:       "#1add8b08"
        readonly property color statusInfo:            "#3b82c4"
        readonly property color statusInfoBg:          "#1a3b82c4"
        // ---- 柔光玻璃参数（仅 glass 材质消费） ----
        readonly property real glassBgAlpha:      0.80
        readonly property real glassSurfaceAlpha: 0.72
        readonly property real glassPopoverAlpha: 0.88
        readonly property color glassSheen:       "#59ffffff"
        readonly property color glassBorder:      "#3d1a1d21"
        readonly property color glassBlob3:       "#8b5cf6"
        // ---- 清透磨砂参数（仅 frost 材质消费）：比柔光玻璃更透、色斑更淡更匀 ----
        readonly property real frostBgAlpha:      0.62
        readonly property real frostSurfaceAlpha: 0.55
        readonly property real frostPopoverAlpha: 0.84
        readonly property color frostSheen:       "#4dffffff"
        readonly property color frostBorder:      "#2e1a1d21"
    }

    component DarkPalette: QtObject {
        readonly property color primary:               "#6d86ff"
        readonly property color primaryForeground:     "#0e1220"
        readonly property color primaryHover:          "#8298ff"
        readonly property color secondary:             "#232830"
        readonly property color secondaryForeground:   "#e6e9ee"
        readonly property color secondaryHover:        "#2b313b"
        readonly property color accent:                "#2ec9a7"
        readonly property color accentForeground:      "#08160f"
        readonly property color accentHover:           "#48d6b6"
        readonly property color background:            "#121418"
        readonly property color surface:               "#1a1e24"
        readonly property color surfaceHover:          "#232830"
        readonly property color sidebar:               "#171b21"
        readonly property color sidebarHover:          "#212730"
        readonly property color sidebarActive:         "#2a313c"
        readonly property color popover:               "#20252d"
        readonly property color foreground:            "#e6e9ee"
        readonly property color mutedForeground:       "#9aa2ae"
        readonly property color faintForeground:       "#6d7581"
        readonly property color border:                "#21ffffff"
        readonly property color strongBorder:          "#38ffffff"
        readonly property color destructive:           "#f2555a"
        readonly property color destructiveForeground: "#1c090a"
        readonly property color destructiveBg:         "#24f2555a"
        readonly property color destructiveBgHover:    "#3af2555a"
        readonly property color ring:                  "#996d86ff"
        readonly property color focusRing:             "#8298ff"
        readonly property color shadow:                "#59000000"
        readonly property color track:                 "#2bffffff"
        readonly property color handleColor:           "#e6e9ee"
        readonly property color statusSuccess:         "#3ecf70"
        readonly property color statusSuccessBg:       "#243ecf70"
        readonly property color statusWarning:         "#f0a12f"
        readonly property color statusWarningBg:       "#24f0a12f"
        readonly property color statusInfo:            "#5ba2dd"
        readonly property color statusInfoBg:          "#245ba2dd"
        // ---- 柔光玻璃参数（仅 glass 材质消费） ----
        readonly property real glassBgAlpha:      0.76
        readonly property real glassSurfaceAlpha: 0.66
        readonly property real glassPopoverAlpha: 0.86
        readonly property color glassSheen:       "#80ffffff"
        readonly property color glassBorder:      "#42e6e9ee"
        readonly property color glassBlob3:       "#7c5cf0"
        // ---- 清透磨砂参数（仅 frost 材质消费）：比柔光玻璃更透、色斑更淡更匀 ----
        readonly property real frostBgAlpha:      0.58
        readonly property real frostSurfaceAlpha: 0.48
        readonly property real frostPopoverAlpha: 0.82
        readonly property color frostSheen:       "#66ffffff"
        readonly property color frostBorder:      "#38e6e9ee"
    }
}
