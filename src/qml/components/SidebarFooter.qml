/* @brief 侧边栏底部区：语言切换行、明暗主题切换行与语言选择弹出菜单 */
import QtQuick
import QtQuick.Layouts
import BinEasyTier

/*
  自包含的底部区组件：直接读写 SettingsViewModel / LanguageController 两个
  应用级单例，主题三态循环（auto → light → dark）在此发起，经 NOTIFY 回推
  后由 Sidebar 的 onThemeModeChanged 统一生效。
*/
ColumnLayout {
    id: footer

    spacing: 0

    // 当前主题模式：auto=跟随系统（默认）/ light / dark
    readonly property string themeMode: SettingsViewModel.themeMode

    /*
      主题模式：auto=跟随系统（默认）/ light / dark。
      数据源为 SettingsViewModel.themeMode（持久化到 settings3.json，启动时自动恢复）；
      切换按钮只写 ViewModel。
    */
    SidebarRow {
        Layout.topMargin: 2
        iconSource: footer.themeMode === "auto" ? ""
                  : BinEasytierTheme.darkMode ? "qrc:/swb/theme/moon.svg"
                  : "qrc:/swb/theme/sun.svg"
        letterText: "A"
        label: footer.themeMode === "auto" ? qsTr("主题：自动")
             : footer.themeMode === "light" ? qsTr("主题：亮色")
             : qsTr("主题：暗色")
        muted: true
        rowHeight: 34
        onClicked: {
            // 三态循环写入 ViewModel：持久化 + NOTIFY 回推
            SettingsViewModel.themeMode = footer.themeMode === "auto" ? "light"
                                       : footer.themeMode === "light" ? "dark"
                                       : "auto"
        }
    }

    // 界面材质行：三态循环（简洁 → 柔光玻璃 → 清透磨砂 → 简洁），
    // 写 ViewModel 持久化，主壳监听 uiMaterialChanged 同步到 BinEasytierTheme.materialMode
    SidebarRow {
        iconSource: ""
        letterText: "M"
        label: SettingsViewModel.uiMaterial === "glass" ? qsTr("材质：柔光玻璃")
             : SettingsViewModel.uiMaterial === "frost" ? qsTr("材质：清透磨砂")
             : qsTr("材质：简洁")
        muted: true
        rowHeight: 34
        onClicked: {
            SettingsViewModel.uiMaterial = SettingsViewModel.uiMaterial === "classic" ? "glass"
                                         : SettingsViewModel.uiMaterial === "glass" ? "frost"
                                         : "classic"
        }
    }

    // 语言切换：点击弹出菜单，四选一（跟随系统/简体/繁體/English），
    // 当前语言以 "✓" 后缀标记；写入经 LanguageController→SettingsViewModel 持久化，
    // 生效（换翻译器 + retranslate）由控制器监听设置变化统一完成。
    SidebarRow {
        iconSource: "qrc:/icons/language.svg"
        label: qsTr("语言")
        muted: true
        rowHeight: 34
        onClicked: languageMenu.popup()
    }

    // 语言选择菜单：条目来自 LanguageController.availableLanguages（label 随翻译更新），
    // 不用 MenuItem 的 checkable（交互会打断 checked 绑定），改以文本 ✓ 后缀标记当前项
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
}
