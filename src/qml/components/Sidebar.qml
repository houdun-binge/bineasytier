/* @brief 侧边栏导航：图标 + 文字的分组导航（总览式布局），选中项以强调色胶囊高亮 */
import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.impl
import BinEasyTier

// 侧边栏导航：品牌区 + "导航" 分组 + 图标文字项 + 底部语言/主题区（SidebarFooter）
// 通过 currentIndex 控制选中项，itemClicked 信号通知外部切换页面
/* @brief 侧边栏根容器：品牌、导航项组、弹簧与底部区 */
Rectangle {
    id: root

    color: BinEasytierTheme.background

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
      底部区只写 ViewModel，经 NOTIFY 回推本属性后统一在 onThemeModeChanged 生效。
      BinEasytierTheme.darkMode 默认绑定 Application.styleHints.colorScheme，系统深浅色
      变化会实时生效；但手动赋值会打断该绑定，故仅显式选择时覆盖，
      切回 auto 时通过 applyThemeMode() 重建响应式绑定恢复跟随。
    */
    property string themeMode: SettingsViewModel.themeMode
    onThemeModeChanged: applyThemeMode()

    /* 界面材质：glass=柔光玻璃（默认）/ frost=清透磨砂 / classic=简洁实底。
       与主题模式同样经由本组件统一同步到 BinEasytierTheme（v1/v2 主壳共用），
       ViewModel 值变化后 NOTIFY 回推生效。 */
    readonly property string uiMaterial: SettingsViewModel.uiMaterial
    onUiMaterialChanged: applyMaterialMode()
    Component.onCompleted: {
        applyThemeMode()
        applyMaterialMode()
    }

    /* 导航项被点击时发出，外部按索引切换对应页面 */
    signal itemClicked(int index)

    /* 应用当前主题模式：v2 主题引擎以 mode("system"/"light"/"dark") 驱动，
       auto 即跟随系统；不再直写 darkMode（v2 中为只读派生属性） */
    function applyThemeMode() {
        BinEasytierTheme.mode = themeMode === "light" ? "light"
                        : themeMode === "dark" ? "dark" : "system"
    }

    /* 应用当前材质模式：BinEasytierTheme.materialMode("classic"/"glass"/"frost") 驱动
       表面 token 透明化与窗口氛围模糊层显隐 */
    function applyMaterialMode() {
        BinEasytierTheme.materialMode = uiMaterial === "glass" ? "glass"
                                : uiMaterial === "frost" ? "frost" : "classic"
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
                source: "qrc:/icons/bineasytier.png"
                sourceSize.width: 26
                sourceSize.height: 26
                fillMode: Image.PreserveAspectFit
                smooth: true
            }

            BinEasytierLabel {
                Layout.fillWidth: true
                text: qsTr("BinEasyTier")
                font.pixelSize: 14
                font.bold: true
                color: BinEasytierTheme.foreground
                elide: Text.ElideRight
            }
        }

        // 分组标题
        BinEasytierLabel {
            Layout.leftMargin: 18
            Layout.bottomMargin: 8
            text: qsTr("导航")
            font.pixelSize: 11
            color: BinEasytierTheme.mutedForeground
        }

        // 导航项：图标 + 文字，选中项强调色胶囊
        Repeater {
            model: root.navItems

            delegate: SidebarRow {
                required property var modelData
                required property int index

                iconSource: modelData.iconSource
                label: modelData.label
                active: root.currentIndex === index
                onClicked: root.itemClicked(index)
            }
        }

        // 弹簧占位，把底部区推到最下
        Item { Layout.fillHeight: true }

        // 语言切换与明暗主题三态循环（auto → light → dark），见 SidebarFooter
        SidebarFooter {
            Layout.fillWidth: true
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
