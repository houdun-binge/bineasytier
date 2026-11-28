import QtQuick

QtObject {
    property bool darkMode: false

    // BinEasyTier 奶油主题（暖调浅色 + 低饱和青绿强调）
    // 修改记录见仓库根 ThirdParty/SWB-QML-UI/PATCHES.md
    property color primary:             darkMode ? "#6fbfad" : "#2e7d6e"
    property color primaryForeground:   darkMode ? "#14211e" : "#fffdf9"
    property color secondary:           darkMode ? "#2a251e" : "#f1ece2"
    property color secondaryForeground: darkMode ? "#f0eae0" : "#2c2823"
    property color accent:              darkMode ? "#2f2a22" : "#efe9dd"
    property color accentForeground:    darkMode ? "#f0eae0" : "#2c2823"
    property color background:          darkMode ? "#191612" : "#faf7f1"
    property color popover:             darkMode ? "#221e18" : "#fffdf9"
    property color foreground:          darkMode ? "#f0eae0" : "#2c2823"
    property color mutedForeground:     darkMode ? "#a2988a" : "#8a8175"
    property color border:              darkMode ? "#33f0eae0" : "#e7dfd2"
    property color destructive:         darkMode ? "#e0705f" : "#c0503f"
    property color destructiveForeground: darkMode ? "#1a1210" : "#ffffff"
    property color ring:                darkMode ? "#6fbfad" : "#2e7d6e"

    // 卡片柔和投影底色（由 Card 组件以低透明度叠加，无需模糊特效）
    property color shadow:              darkMode ? "#000000" : "#6b5540"

    // Derived feedback colors. Keep the formulas in sync with SwbStyle,
    // which uses them to detect whether a palette customized these tokens.
    property color primaryHover:       withAlpha(primary, 0.8)
    property color secondaryHover:     Qt.darker(secondary, 1.05)
    property color accentHover:        Qt.darker(accent, 1.08)
    property color destructiveBg:      withAlpha(destructive, 0.1)
    property color destructiveBgHover: withAlpha(destructive, 0.2)
    property color focusRing:          withAlpha(ring, 0.5)

    function withAlpha(c, a) {
        return Qt.rgba(c.r, c.g, c.b, a)
    }
}
