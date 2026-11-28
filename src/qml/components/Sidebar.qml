/* @brief 侧边栏导航：图标 + 文字的分组导航（总览式布局），选中项以强调色胶囊高亮 */
import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.impl
import BinEasyTier
import SwbControls

// 侧边栏导航：品牌区 + "导航" 分组 + 图标文字项 + 底部语言/主题
// 通过 currentIndex 控制选中项，itemClicked 信号通知外部切换页面
/* @brief 侧边栏根容器：品牌、导航项组、弹簧与语言/主题切换 */
Rectangle {
    id: root

    color: SwbTheme.background

    /* 当前选中项的索引，0=网络配置 1=节点收藏 2=日志 3=设置 */
    property int currentIndex: 0
    /*
      导航项清单：label 用 qsTr 字面量（可被 lupdate 收割），
      engine.retranslate() 会让数组绑定重求值实现语言即时切换。
    */
    readonly property var navItems: [
        { iconSource: "qrc:/icons/net-page.svg", label: qsTr("网络配置") },
        { iconSource: "qrc:/icons/favorites.svg", label: qsTr("节点收藏") },
        { iconSource: "qrc:/icons/log.svg", label: qsTr("日志") },
        { iconSource: "qrc:/icons/settings.svg", label: qsTr("设置") }
    ]

    /*
      主题模式：auto=跟随系统（默认）/ light / dark。
      数据源为 SettingsViewModel.themeMode（持久化到 settings3.json，启动时自动恢复）；
      切换按钮只写 ViewModel，经 NOTIFY 回推本属性后统一在 onThemeModeChanged 生效。
      SwbTheme.darkMode 默认绑定 Application.styleHints.colorScheme，系统深浅色
      变化会实时生效；但手动赋值会打断该绑定，故仅显式选择时覆盖，
      切回 auto 时通过 applyThemeMode() 重建响应式绑定恢复跟随。
    */
    property string themeMode: SettingsViewModel.themeMode
    onThemeModeChanged: applyThemeMode()
    Component.onCompleted: applyThemeMode()

    /* 导航项被点击时发出，外部按索引切换对应页面 */
    signal itemClicked(int index)

    /* 图标边长：行内导航图标 */
    readonly property int navIconSize: 17
    /* 图标栅格化倍率：按屏幕 DPR 渲染，避免放大后发虚 */
    readonly property real iconRatio: Screen.devicePixelRatio > 0 ? Screen.devicePixelRatio : 1

    /* 应用当前主题模式：auto 时重建对系统 colorScheme 的绑定，否则固定覆盖 */
    function applyThemeMode() {
        if (themeMode === "auto") {
            SwbTheme.darkMode = Qt.binding(function() {
                return Application.styleHints.colorScheme === Qt.Dark
            })
        } else {
            SwbTheme.darkMode = (themeMode === "dark")
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.topMargin: 14
        anchors.bottomMargin: 12
        spacing: 0

        // 品牌区：应用标识 + 名称
        RowLayout {
            Layout.leftMargin: 14
            Layout.rightMargin: 10
            Layout.bottomMargin: 18
            spacing: 8

            Image {
                Layout.alignment: Qt.AlignVCenter
                source: "qrc:/icons/binet.png"
                sourceSize.width: 26
                sourceSize.height: 26
                fillMode: Image.PreserveAspectFit
                smooth: true
            }

            SwbLabel {
                Layout.fillWidth: true
                text: qsTr("BinEasyTier")
                font.pixelSize: 14
                font.bold: true
                color: SwbTheme.foreground
                elide: Text.ElideRight
            }
        }

        // 分组标题
        SwbLabel {
            Layout.leftMargin: 18
            Layout.bottomMargin: 8
            text: qsTr("导航")
            font.pixelSize: 11
            color: SwbTheme.mutedForeground
        }

        // 导航项：图标 + 文字，选中项强调色胶囊
        Repeater {
            model: root.navItems

            delegate: Rectangle {
                id: navItem

                required property var modelData
                required property int index

                readonly property bool active: root.currentIndex === navItem.index

                Layout.fillWidth: true
                Layout.leftMargin: 10
                Layout.rightMargin: 10
                Layout.preferredHeight: 38
                radius: SwbTheme.radiusSm
                color: navItem.active ? SwbTheme.withAlpha(SwbTheme.primary, 0.10)
                     : navHover.hovered ? SwbTheme.withAlpha(SwbTheme.foreground, 0.05)
                     : "transparent"

                Behavior on color {
                    ColorAnimation { duration: SwbTheme.animationDuration }
                }

                HoverHandler {
                    id: navHover
                    cursorShape: Qt.PointingHandCursor
                }

                TapHandler {
                    onTapped: root.itemClicked(navItem.index)
                }

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 11
                    anchors.rightMargin: 8
                    spacing: 10

                    IconImage {
                        Layout.alignment: Qt.AlignVCenter
                        source: navItem.modelData.iconSource
                        color: navItem.active ? SwbTheme.primary : SwbTheme.mutedForeground
                        sourceSize.width: Math.ceil(root.navIconSize * root.iconRatio)
                        sourceSize.height: Math.ceil(root.navIconSize * root.iconRatio)
                        width: root.navIconSize
                        height: root.navIconSize
                        fillMode: Image.PreserveAspectFit
                        smooth: true
                        mipmap: false

                        Behavior on color {
                            ColorAnimation { duration: SwbTheme.animationDuration }
                        }
                    }

                    SwbLabel {
                        Layout.fillWidth: true
                        text: navItem.modelData.label
                        font.pixelSize: 13
                        font.weight: navItem.active ? Font.DemiBold : Font.Normal
                        color: navItem.active ? SwbTheme.primary : SwbTheme.foreground
                        elide: Text.ElideRight

                        Behavior on color {
                            ColorAnimation { duration: SwbTheme.animationDuration }
                        }
                    }
                }
            }
        }

        // 弹簧占位，把语言/主题切换按钮推到底部
        Item { Layout.fillHeight: true }

        // 语言切换：点击弹出菜单，四选一（跟随系统/简体/繁體/English），
        // 当前语言以 "✓" 后缀标记；写入经 LanguageController→SettingsViewModel 持久化，
        // 生效（换翻译器 + retranslate）由控制器监听设置变化统一完成。
        Rectangle {
            id: languageButton

            readonly property bool hovered: languageHover.hovered

            Layout.fillWidth: true
            Layout.leftMargin: 10
            Layout.rightMargin: 10
            Layout.preferredHeight: 34
            radius: SwbTheme.radiusSm
            color: languageHover.hovered ? SwbTheme.withAlpha(SwbTheme.foreground, 0.05)
                                         : "transparent"

            Behavior on color {
                ColorAnimation { duration: SwbTheme.animationDuration }
            }

            HoverHandler {
                id: languageHover
                cursorShape: Qt.PointingHandCursor
            }

            TapHandler {
                onTapped: languageMenu.popup()
            }

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 11
                anchors.rightMargin: 8
                spacing: 10

                IconImage {
                    Layout.alignment: Qt.AlignVCenter
                    source: "qrc:/icons/language.svg"
                    color: SwbTheme.mutedForeground
                    sourceSize.width: Math.ceil(root.navIconSize * root.iconRatio)
                    sourceSize.height: Math.ceil(root.navIconSize * root.iconRatio)
                    width: root.navIconSize
                    height: root.navIconSize
                    fillMode: Image.PreserveAspectFit
                    smooth: true
                    mipmap: false
                }

                SwbLabel {
                    Layout.fillWidth: true
                    text: qsTr("语言")
                    font.pixelSize: 13
                    color: SwbTheme.mutedForeground
                }
            }
        }

        // 明暗主题切换：auto → light → dark 循环；auto 跟随系统深浅色并实时变化。
        // auto 模式以大写字母 A 作为图标（不使用 svg），light/dark 分别为太阳/月亮。
        Rectangle {
            id: themeButton

            readonly property bool hovered: themeHover.hovered

            Layout.fillWidth: true
            Layout.leftMargin: 10
            Layout.rightMargin: 10
            Layout.topMargin: 2
            Layout.preferredHeight: 34
            radius: SwbTheme.radiusSm
            color: themeHover.hovered ? SwbTheme.withAlpha(SwbTheme.foreground, 0.05)
                                      : "transparent"

            Behavior on color {
                ColorAnimation { duration: SwbTheme.animationDuration }
            }

            HoverHandler {
                id: themeHover
                cursorShape: Qt.PointingHandCursor
            }

            TapHandler {
                onTapped: {
                    // 三态循环写入 ViewModel：持久化 + NOTIFY 回推 themeMode → applyThemeMode
                    SettingsViewModel.themeMode = root.themeMode === "auto" ? "light"
                                               : root.themeMode === "light" ? "dark"
                                               : "auto"
                }
            }

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 11
                anchors.rightMargin: 8
                spacing: 10

                // auto 模式显示字母 A，light/dark 显示太阳/月亮图标
                IconImage {
                    Layout.alignment: Qt.AlignVCenter
                    visible: root.themeMode !== "auto"
                    source: SwbTheme.darkMode ? "qrc:/swb/theme/moon.svg"
                                              : "qrc:/swb/theme/sun.svg"
                    color: SwbTheme.mutedForeground
                    sourceSize.width: Math.ceil(root.navIconSize * root.iconRatio)
                    sourceSize.height: Math.ceil(root.navIconSize * root.iconRatio)
                    width: root.navIconSize
                    height: root.navIconSize
                    fillMode: Image.PreserveAspectFit
                    smooth: true
                    mipmap: false
                }

                SwbLabel {
                    Layout.alignment: Qt.AlignVCenter
                    visible: root.themeMode === "auto"
                    Layout.preferredWidth: root.navIconSize
                    text: "A"
                    font.pixelSize: 15
                    font.bold: true
                    color: SwbTheme.mutedForeground
                    horizontalAlignment: Text.AlignHCenter
                }

                SwbLabel {
                    Layout.fillWidth: true
                    text: root.themeMode === "auto" ? qsTr("主题：自动")
                         : root.themeMode === "light" ? qsTr("主题：亮色")
                         : qsTr("主题：暗色")
                    font.pixelSize: 13
                    color: SwbTheme.mutedForeground
                    elide: Text.ElideRight
                }
            }
        }
    }

    // 语言选择菜单：条目来自 LanguageController.availableLanguages（label 随翻译更新），
    // 不用 MenuItem 的 checkable（交互会打断 checked 绑定），改以文本 ✓ 后缀标记当前项
    SwbMenu {
        id: languageMenu
        width: 170

        Repeater {
            model: LanguageController.availableLanguages

            delegate: SwbMenuItem {
                id: langItem

                required property var modelData

                text: modelData.label + (LanguageController.language === modelData.value ? "  ✓" : "")
                onTriggered: {
                    LanguageController.setLanguage(modelData.value)
                    languageMenu.close()
                }
            }
        }
    }

    // 右侧分隔线
    Rectangle {
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        anchors.right: parent.right
        width: 1
        color: SwbTheme.border
    }
}
