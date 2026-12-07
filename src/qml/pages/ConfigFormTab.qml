/*
 * 配置编辑器的单个页签内容（基础 / 高级共用）
 *
 * 两个页签除「取哪一批卡片」和标题文案外完全一致：滚动区 + 区块标题 +
 * 按元数据渲染的卡片分组 + 字段分发。原先两段约 60 行的结构在页面里各写一遍，
 * 改渲染细节必须记得改两处，因此抽成独立组件，由页面按 tabKey 实例化两次。
 *
 * 元数据全部来自 ConfigEditorViewModel.formSections（CONSTANT）：
 *   section.tab        归属页签（basic / advanced）
 *   section.cardTitle  卡片标题（可缺省）
 *   section.fields     字段清单，交给 BinEasytierFormEntry 按 type 分发
 *
 * 标题文案由调用方以参数传入而非在此写 qsTr：QML 的翻译上下文是文件名，
 * 把文案留在原页面里才不会让既有 .ts 条目失配。
 */
import QtQuick
import QtQuick.Layouts
import BinEasyTier

BinEasytierScrollView {
    id: root

    /* 归属页签：basic / advanced */
    required property string tabKey

    /* 区块标题（由调用方 qsTr 后传入） */
    property string heading: ""

    /* 是否在末尾显示当前配置实例名 */
    property bool showInstanceName: false

    contentWidth: availableWidth
    clip: true

    /* 按页签 key 过滤元数据分组 */
    function sectionsFor(key) {
        const sections = ConfigEditorViewModel.formSections
        const picked = []
        for (let i = 0; i < sections.length; ++i) {
            if (sections[i].tab === key)
                picked.push(sections[i])
        }
        return picked
    }

    /*
     * 字段间联动禁用（纯 UI 逻辑，按 key 特判）：
     * - ipv4 仅在 DHCP 关闭时可编辑
     * - 白名单输入框仅在白名单开关开启时可编辑
     */
    function fieldEnabled(key) {
        if (key === "ipv4")
            return !ConfigEditorViewModel.dhcp
        if (key === "foreignNetworkWhitelist")
            return ConfigEditorViewModel.enableForeignNetworkWhitelist
        return true
    }

    ColumnLayout {
        width: root.availableWidth
        spacing: BinEasytierTheme.spaceMd

        BinEasytierLabel {
            Layout.topMargin: BinEasytierTheme.spaceLg
            Layout.leftMargin: BinEasytierTheme.spaceLg
            Layout.bottomMargin: BinEasytierTheme.spaceMd
            text: root.heading
            font.pixelSize: 14
            font.bold: true
            color: BinEasytierTheme.foreground
        }

        Repeater {
            model: root.sectionsFor(root.tabKey)

            delegate: Card {
                id: formCard

                required property var modelData

                Layout.fillWidth: true
                Layout.leftMargin: BinEasytierTheme.spaceMd
                Layout.rightMargin: BinEasytierTheme.spaceMd
                contentSpacing: BinEasytierTheme.spaceSm
                // 加粗标题由 Card 内置渲染（元数据未提供时不显示）
                title: formCard.modelData.cardTitle

                Repeater {
                    model: formCard.modelData.fields

                    delegate: BinEasytierFormEntry {
                        required property var modelData

                        field: modelData
                        fieldEnabled: root.fieldEnabled(modelData.key)
                    }
                }
            }
        }

        // 底部占位：内容不满时把卡片留在顶部，不随容器拉伸
        Item { Layout.fillHeight: true }

        BinEasytierLabel {
            Layout.leftMargin: BinEasytierTheme.spaceLg
            visible: root.showInstanceName
            text: ConfigEditorViewModel.currentInstanceName
            font: FontHelper.smallFont
            color: BinEasytierTheme.mutedForeground
        }

        Item { Layout.preferredHeight: BinEasytierTheme.spaceLg }
    }
}
