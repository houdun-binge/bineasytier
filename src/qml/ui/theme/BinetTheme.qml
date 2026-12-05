/*
 * BinetTheme v2 — BinetUI v2 设计系统 token 单例
 *
 * 三层 token：
 *   1. palette  语义色板（明 / 暗 / 跟随系统）
 *   2. metrics  间距 / 圆角 / 字号 / 控件高度 / 动效时长
 *   3. helper   withAlpha / adaptive 等工具函数
 *
 * 兼容性：语义色与间距沿用 SwbTheme 命名（primary/background/spaceSm …），
 * 页面从 SwbTheme 迁到 BinetTheme 时 token 名不需要翻译，只需换前缀。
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
    readonly property color background:            palette.background
    readonly property color surface:               palette.surface
    readonly property color surfaceHover:          palette.surfaceHover
    readonly property color sidebar:               palette.sidebar
    readonly property color sidebarHover:          palette.sidebarHover
    readonly property color sidebarActive:         palette.sidebarActive
    readonly property color popover:               palette.popover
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

    /* 按当前色系取值：color: BinetTheme.adaptive("#fff", "#111") */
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
        readonly property color border:                "#0000001e"
        readonly property color strongBorder:          "#00000033"
        readonly property color destructive:           "#e5484d"
        readonly property color destructiveForeground: "#ffffff"
        readonly property color destructiveBg:         "#e5484d1a"
        readonly property color destructiveBgHover:    "#e5484d2e"
        readonly property color ring:                  "#4f6af580"
        readonly property color focusRing:             "#4f6af5"
        readonly property color shadow:                "#00000026"
        readonly property color track:                 "#0000001a"
        readonly property color handleColor:           "#ffffff"
        readonly property color statusSuccess:         "#2ea653"
        readonly property color statusSuccessBg:       "#2ea6531a"
        readonly property color statusWarning:         "#dd8b08"
        readonly property color statusWarningBg:       "#dd8b081a"
        readonly property color statusInfo:            "#3b82c4"
        readonly property color statusInfoBg:          "#3b82c41a"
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
        readonly property color border:                "#ffffff21"
        readonly property color strongBorder:          "#ffffff38"
        readonly property color destructive:           "#f2555a"
        readonly property color destructiveForeground: "#1c090a"
        readonly property color destructiveBg:         "#f2555a24"
        readonly property color destructiveBgHover:    "#f2555a3a"
        readonly property color ring:                  "#6d86ff99"
        readonly property color focusRing:             "#8298ff"
        readonly property color shadow:                "#00000059"
        readonly property color track:                 "#ffffff2b"
        readonly property color handleColor:           "#e6e9ee"
        readonly property color statusSuccess:         "#3ecf70"
        readonly property color statusSuccessBg:       "#3ecf7024"
        readonly property color statusWarning:         "#f0a12f"
        readonly property color statusWarningBg:       "#f0a12f24"
        readonly property color statusInfo:            "#5ba2dd"
        readonly property color statusInfoBg:          "#5ba2dd24"
    }
}
