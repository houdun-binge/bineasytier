/*
 * BinEasytierSidebar — v2 侧边栏
 *
 * 品牌区 + 导航组（网络配置/节点收藏/日志/设置）+ 折叠开关 + 底部（主题三态循环、语言菜单）。
 * 主题只写 SettingsViewModel.themeMode；MainV2 负责 BinEasytierTheme.mode 跟随。
 * 语言切换走 LanguageController，条目随翻译热更新。
 */
import QtQuick
import QtQuick.Layouts
import BinEasyTier

Rectangle {
    id: root

    /* 0=网络配置 1=节点收藏 2=日志 3=设置 */
    property int currentIndex: 0
    property bool collapsed: false

    signal itemClicked(int index)

    color: BinEasytierTheme.sidebar

    /* 折叠宽度由本组件自己给：之前 MainV2 用 Layout.preferredWidth 写死 64/200，
       这里给 Behavior 也永远不会被触发。申明成隐式宽度后，外壳只跟随即可。 */
    readonly property int expandedWidth: 200
    readonly property int collapsedWidth: 64
    implicitWidth: collapsed ? collapsedWidth : expandedWidth
    Behavior on implicitWidth {
        NumberAnimation { duration: BinEasytierTheme.durationNormal; easing.type: BinEasytierTheme.easing }
    }

    readonly property var navItems: [
        { iconSource: "qrc:/icons/net-page.svg", label: qsTr("网络配置") },
        { iconSource: "qrc:/icons/favorites.svg", label: qsTr("节点收藏") },
        { iconSource: "qrc:/icons/log.svg", label: qsTr("日志") },
        { iconSource: "qrc:/icons/settings.svg", label: qsTr("设置") }
    ]

    readonly property string themeMode: SettingsViewModel.themeMode

    /* 界面材质：glass=柔光玻璃（默认）/ frost=清透磨砂 / classic=简洁实底。
       三态循环写 SettingsViewModel（持久化），MainV2 监听 uiMaterialChanged
       同步到 BinEasytierTheme.materialMode，与 v1 侧栏（SidebarFooter）行为一致。 */
    readonly property string uiMaterial: SettingsViewModel.uiMaterial

    ColumnLayout {
        anchors.fill: parent
        anchors.topMargin: 8
        anchors.bottomMargin: 10
        spacing: 0

        // ==================== 品牌区 ====================
        RowLayout {
            Layout.leftMargin: 12
            Layout.rightMargin: 10
            Layout.bottomMargin: 14
            spacing: 9

            Image {
                Layout.alignment: Qt.AlignVCenter
                source: "qrc:/icons/bineasytier.png"
                sourceSize.width: 26
                sourceSize.height: 26
                fillMode: Image.PreserveAspectFit
                smooth: true
            }

            BinEasytierLabel {
                text: qsTr("BinEasyTier")
                font.pixelSize: BinEasytierTheme.fontH3
                font.weight: Font.DemiBold
                visible: !root.collapsed
                elide: Text.ElideRight
                Layout.fillWidth: true
            }
        }

        // ==================== 导航项 ====================
        Repeater {
            model: root.navItems

            delegate: BinEasytierNavRow {
                required property var modelData
                required property int index

                Layout.fillWidth: true
                iconSource: modelData.iconSource
                label: modelData.label
                active: root.currentIndex === index
                collapsed: root.collapsed
                onClicked: root.itemClicked(index)
            }
        }

        Item { Layout.fillHeight: true }

        // ==================== 折叠开关 ====================
        BinEasytierNavRow {
            Layout.fillWidth: true
            iconSource: "qrc:/icons/panel-toggle.svg"
            label: root.collapsed ? qsTr("展开") : qsTr("收起")
            collapsed: root.collapsed
            onClicked: root.collapsed = !root.collapsed
            opacity: 0.7
        }

        // ==================== 底部区 ====================
        // 主题三态循环：auto → light → dark（写 SettingsViewModel，持久化）
        BinEasytierNavRow {
            Layout.fillWidth: true
            iconSource: root.themeMode === "dark" || (root.themeMode === "auto" && BinEasytierTheme.systemDark)
                        ? "qrc:/swb/theme/moon.svg" : "qrc:/swb/theme/sun.svg"
            label: root.themeMode === "auto" ? qsTr("主题：自动")
                 : root.themeMode === "light" ? qsTr("主题：亮色")
                 : qsTr("主题：暗色")
            collapsed: root.collapsed
            onClicked: {
                SettingsViewModel.themeMode = root.themeMode === "auto" ? "light"
                                           : root.themeMode === "light" ? "dark"
                                           : "auto"
            }
        }

        // 界面材质三态循环：简洁 → 柔光玻璃 → 清透磨砂 → 简洁
        BinEasytierNavRow {
            Layout.fillWidth: true
            iconSource: "qrc:/icons/material.svg"
            label: root.uiMaterial === "glass" ? qsTr("材质：柔光玻璃")
                 : root.uiMaterial === "frost" ? qsTr("材质：清透磨砂")
                 : qsTr("材质：简洁")
            collapsed: root.collapsed
            onClicked: {
                SettingsViewModel.uiMaterial = root.uiMaterial === "classic" ? "glass"
                                             : root.uiMaterial === "glass" ? "frost"
                                             : "classic"
            }
        }

        // 语言切换菜单
        BinEasytierNavRow {
            id: languageRow

            Layout.fillWidth: true
            iconSource: "qrc:/icons/language.svg"
            label: qsTr("语言")
            collapsed: root.collapsed
            onClicked: languageMenu.popup()
        }
    }

    BinEasytierMenu {
        id: languageMenu
        width: 170

        Repeater {
            model: LanguageController.availableLanguages

            delegate: BinEasytierMenuItem {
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
        color: BinEasytierTheme.border
    }
}
