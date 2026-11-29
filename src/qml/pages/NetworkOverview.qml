/* @brief 网络总览页：统计概览卡 + 配置卡片网格，点卡片进入配置详情 */
import QtQuick
import QtQuick.Controls
import QtQuick.Controls.impl
import QtQuick.Layouts
import BinEasyTier
import SwbControls

// 网络总览：顶部统计（运行中/已停止/配置总数）+ 「我的网络」配置卡片网格
// 与详情页（左列表 + 右详情）通过 NetworkPage 的 overviewMode 切换
/* @brief 总览页根容器，向上抛出进入详情、新建、导入与卡片级操作 */
Item {
    id: root

    /* 进入某个配置的详情页 */
    signal openConfigRequested(string instanceName)
    /* 新建配置 */
    signal createRequested()
    /* 从文件 / URL 导入 */
    signal importRequested()
    /* 卡片内联启停 */
    signal startRequested(string instanceName)
    signal stopRequested(string instanceName)
    /* 卡片右键菜单：重命名 / 删除 */
    signal renameRequested(string instanceName, string labelText)
    signal deleteRequested(string instanceName, string labelText)

    Theme { id: appTheme }

    /* 卡片网格列数：宽屏 3 列，常规 2 列 */
    readonly property int columnCount: width > 1000 ? 3 : 2
    /* 卡片高度与网格间距 */
    readonly property int cardHeight: 178
    readonly property int gridSpacing: SwbTheme.spaceMd

    /* 状态色：运行=绿，过渡=橙，错误=红，停止=灰 */
    function stateColor(runState, running) {
        if (runState === 4)
            return appTheme.statusRed
        if (runState === 1 || runState === 3)
            return appTheme.statusOrange
        if (running)
            return appTheme.statusGreen
        return SwbTheme.mutedForeground
    }

    /* 状态文案 */
    function stateText(runState, running, isExternal) {
        if (isExternal)
            return qsTr("运行中 · 外部")
        if (runState === 1)
            return qsTr("启动中")
        if (runState === 3)
            return qsTr("停止中")
        if (runState === 4)
            return qsTr("运行错误")
        if (running)
            return qsTr("运行中")
        return qsTr("已停止")
    }

    /* 配置特征标签：模型给稳定键名，这里映射成可翻译文案 */
    function tagLabel(key) {
        switch (key) {
        case "private":      return qsTr("私有")
        case "public":       return qsTr("公开")
        case "latencyFirst": return qsTr("低延迟")
        case "staticIp":     return qsTr("静态 IP")
        case "kcp":          return "KCP"
        case "quic":         return "QUIC"
        case "exitNode":     return qsTr("出口节点")
        case "noTun":        return qsTr("免 TUN")
        case "p2pOff":       return qsTr("P2P 关闭")
        case "p2pOnly":      return qsTr("仅 P2P")
        case "unencrypted":  return qsTr("未加密")
        }
        return key
    }

    /* 卡片最多展示 3 个标签，其余折成 +N */
    readonly property int maxTags: 3

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: SwbTheme.spaceXl
        spacing: SwbTheme.spaceLg

        // ==================== 标题行 ====================
        RowLayout {
            Layout.fillWidth: true
            spacing: SwbTheme.spaceSm

            SwbLabel {
                text: qsTr("总览")
                font.pixelSize: 22
                font.bold: true
                color: SwbTheme.foreground
            }

            SwbLabel {
                Layout.alignment: Qt.AlignBottom
                Layout.bottomMargin: 3
                text: qsTr("集中管理所有网络配置")
                font.pixelSize: 12
                color: SwbTheme.mutedForeground
            }

            Item { Layout.fillWidth: true }

            SwbButton {
                variant: "outline"
                text: qsTr("导入")
                onClicked: root.importRequested()
            }

            SwbButton {
                text: qsTr("新建配置")
                onClicked: root.createRequested()
            }
        }

        // ==================== 统计概览 ====================
        RowLayout {
            Layout.fillWidth: true
            spacing: SwbTheme.spaceMd

            /* 运行中 */
            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 82
                radius: SwbTheme.radius
                color: SwbTheme.popover
                border.width: 1
                border.color: SwbTheme.border

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: SwbTheme.spaceLg
                    anchors.rightMargin: SwbTheme.spaceLg
                    spacing: SwbTheme.spaceMd

                    Rectangle {
                        Layout.alignment: Qt.AlignVCenter
                        width: 38
                        height: 38
                        radius: 12
                        color: SwbTheme.withAlpha(appTheme.statusGreen, 0.14)

                        IconImage {
                            anchors.centerIn: parent
                            source: "qrc:/icons/network-running.svg"
                            color: appTheme.statusGreen
                            sourceSize.width: 20
                            sourceSize.height: 20
                            width: 20
                            height: 20
                            fillMode: Image.PreserveAspectFit
                            smooth: true
                        }
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        Layout.alignment: Qt.AlignVCenter
                        spacing: 2

                        SwbLabel {
                            Layout.fillWidth: false
                            Layout.alignment: Qt.AlignLeft
                            horizontalAlignment: Text.AlignLeft
                            text: ConfigListModel.runningCount
                            font.pixelSize: 24
                            font.bold: true
                            color: SwbTheme.foreground
                        }

                        SwbLabel {
                            Layout.fillWidth: false
                            Layout.alignment: Qt.AlignLeft
                            horizontalAlignment: Text.AlignLeft
                            text: qsTr("运行中")
                            font.pixelSize: 11
                            color: SwbTheme.mutedForeground
                        }
                    }
                }
            }

            /* 已停止 */
            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 82
                radius: SwbTheme.radius
                color: SwbTheme.popover
                border.width: 1
                border.color: SwbTheme.border

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: SwbTheme.spaceLg
                    anchors.rightMargin: SwbTheme.spaceLg
                    spacing: SwbTheme.spaceMd

                    Rectangle {
                        Layout.alignment: Qt.AlignVCenter
                        width: 38
                        height: 38
                        radius: 12
                        color: SwbTheme.withAlpha(SwbTheme.mutedForeground, 0.12)

                        IconImage {
                            anchors.centerIn: parent
                            source: "qrc:/icons/stop.svg"
                            color: SwbTheme.mutedForeground
                            sourceSize.width: 18
                            sourceSize.height: 18
                            width: 18
                            height: 18
                            fillMode: Image.PreserveAspectFit
                            smooth: true
                        }
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        Layout.alignment: Qt.AlignVCenter
                        spacing: 2

                        SwbLabel {
                            Layout.fillWidth: false
                            Layout.alignment: Qt.AlignLeft
                            horizontalAlignment: Text.AlignLeft
                            text: Math.max(0, ConfigListModel.count - ConfigListModel.runningCount)
                            font.pixelSize: 24
                            font.bold: true
                            color: SwbTheme.foreground
                        }

                        SwbLabel {
                            Layout.fillWidth: false
                            Layout.alignment: Qt.AlignLeft
                            horizontalAlignment: Text.AlignLeft
                            text: qsTr("已停止")
                            font.pixelSize: 11
                            color: SwbTheme.mutedForeground
                        }
                    }
                }
            }

            /* 配置总数 */
            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 82
                radius: SwbTheme.radius
                color: SwbTheme.popover
                border.width: 1
                border.color: SwbTheme.border

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: SwbTheme.spaceLg
                    anchors.rightMargin: SwbTheme.spaceLg
                    spacing: SwbTheme.spaceMd

                    Rectangle {
                        Layout.alignment: Qt.AlignVCenter
                        width: 38
                        height: 38
                        radius: 12
                        color: SwbTheme.withAlpha(appTheme.statusBlue, 0.14)

                        IconImage {
                            anchors.centerIn: parent
                            source: "qrc:/icons/net.svg"
                            color: appTheme.statusBlue
                            sourceSize.width: 19
                            sourceSize.height: 19
                            width: 19
                            height: 19
                            fillMode: Image.PreserveAspectFit
                            smooth: true
                        }
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        Layout.alignment: Qt.AlignVCenter
                        spacing: 2

                        SwbLabel {
                            Layout.fillWidth: false
                            Layout.alignment: Qt.AlignLeft
                            horizontalAlignment: Text.AlignLeft
                            text: ConfigListModel.count
                            font.pixelSize: 24
                            font.bold: true
                            color: SwbTheme.foreground
                        }

                        SwbLabel {
                            Layout.fillWidth: false
                            Layout.alignment: Qt.AlignLeft
                            horizontalAlignment: Text.AlignLeft
                            text: qsTr("配置总数")
                            font.pixelSize: 11
                            color: SwbTheme.mutedForeground
                        }
                    }
                }
            }
        }

        // ==================== 我的网络 ====================
        // 直接铺在页面底色上（不套外层卡片），让白色配置卡自己形成层次
        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true

            ColumnLayout {
                anchors.fill: parent
                spacing: SwbTheme.spaceMd

                // 分组头部：数量 + 新建入口
                RowLayout {
                    Layout.fillWidth: true
                    Layout.leftMargin: 4
                    Layout.rightMargin: 4
                    spacing: SwbTheme.spaceSm

                    SwbLabel {
                        text: qsTr("我的网络")
                        font.pixelSize: 14
                        font.bold: true
                        color: SwbTheme.foreground
                    }

                    SwbLabel {
                        // 有筛选时给出「筛出 X / 共 Y」，避免用户误以为配置丢失
                        text: ConfigFilterProxyModel.hasActiveFilter
                              ? qsTr("筛出 %1 个 / 共 %2 个").arg(ConfigFilterProxyModel.count).arg(ConfigListModel.count)
                              : qsTr("共 %1 个配置").arg(ConfigListModel.count)
                        font.pixelSize: 11
                        color: ConfigFilterProxyModel.hasActiveFilter
                               ? SwbTheme.primary
                               : SwbTheme.mutedForeground
                    }

                    Item { Layout.fillWidth: true }

                    SwbButton {
                        variant: "ghost"
                        text: qsTr("+ 新建配置")
                        onClicked: root.createRequested()
                    }
                }

                // ==================== 筛选条 ====================
                // 搜索 + 运行状态芯片（标签芯片在下一行）；三类条件互相取交集
                RowLayout {
                    Layout.fillWidth: true
                    Layout.leftMargin: 4
                    Layout.rightMargin: 4
                    spacing: SwbTheme.spaceSm
                    visible: ConfigListModel.count > 0

                    SwbSearchField {
                        id: searchField

                        Layout.preferredWidth: 250
                        Layout.alignment: Qt.AlignVCenter
                        placeholderText: qsTr("搜索名称 / 虚拟 IP / 主机名")
                        // 单向同步：控件 → 代理，避免归一化后的值回写造成光标跳动
                        onTextChanged: ConfigFilterProxyModel.searchText = text
                    }

                    // 运行状态芯片组（与日志页筛选条同一套视觉）
                    Row {
                        Layout.alignment: Qt.AlignVCenter
                        spacing: SwbTheme.spaceXs

                        Repeater {
                            model: [
                                { label: qsTr("全部"), value: "all" },
                                { label: qsTr("运行中"), value: "running" },
                                { label: qsTr("已停止"), value: "stopped" }
                            ]

                            delegate: Rectangle {
                                id: stateChip

                                required property var modelData

                                readonly property bool selected: ConfigFilterProxyModel.stateFilter === modelData.value

                                width: stateChipText.implicitWidth + 22
                                height: 30
                                radius: SwbTheme.radiusSm
                                color: selected
                                       ? SwbTheme.withAlpha(SwbTheme.primary, 0.12)
                                       : (stateChipHover.hovered ? SwbTheme.withAlpha(SwbTheme.foreground, 0.05)
                                                                 : "transparent")

                                Behavior on color {
                                    ColorAnimation { duration: SwbTheme.animationDuration }
                                }

                                HoverHandler {
                                    id: stateChipHover
                                    cursorShape: Qt.PointingHandCursor
                                }

                                TapHandler {
                                    onTapped: ConfigFilterProxyModel.stateFilter = stateChip.modelData.value
                                }

                                SwbLabel {
                                    id: stateChipText
                                    anchors.centerIn: parent
                                    text: stateChip.modelData.label
                                    font.pixelSize: 12
                                    color: stateChip.selected ? SwbTheme.primary : SwbTheme.mutedForeground
                                }
                            }
                        }
                    }

                    Item { Layout.fillWidth: true }


                    // 一键清除：只有存在筛选条件时出现
                    SwbButton {
                        Layout.alignment: Qt.AlignVCenter
                        visible: ConfigFilterProxyModel.hasActiveFilter
                        variant: "ghost"
                        text: qsTr("清除")
                        onClicked: {
                            searchField.clear()
                            ConfigFilterProxyModel.clearFilters()
                        }
                    }
                }

                // ==================== 标签芯片行 ====================
                // 只列出当前配置集合里实际出现过的标签，带数量；与搜索、状态筛选取交集。
                // 直接放在 ColumnLayout 下的 Row：Flickable / Flow 包一层都会让子项的命中测试失效。
                // 标签数量通常很少，超宽时由 clip 截断，不引入滚动。
                Row {
                    id: tagRow

                    Layout.fillWidth: true
                    Layout.leftMargin: 4
                    Layout.rightMargin: 4
                    Layout.preferredHeight: 28
                    spacing: SwbTheme.spaceXs
                    clip: true
                    visible: ConfigListModel.count > 0 && ConfigFilterProxyModel.tagFacets.length > 0

                    // 「全部标签」承接取消标签筛选的语义
                    Rectangle {
                        id: allTagChip

                        readonly property bool selected: ConfigFilterProxyModel.tagFilter === ""

                        width: allTagText.implicitWidth + 22
                        height: 28
                        radius: SwbTheme.radiusSm
                        color: selected
                               ? SwbTheme.withAlpha(SwbTheme.primary, 0.12)
                               : (allTagHover.hovered ? SwbTheme.withAlpha(SwbTheme.foreground, 0.05)
                                                      : "transparent")

                        Behavior on color {
                            ColorAnimation { duration: SwbTheme.animationDuration }
                        }

                        HoverHandler {
                            id: allTagHover
                            cursorShape: Qt.PointingHandCursor
                        }

                        TapHandler {
                            onTapped: ConfigFilterProxyModel.tagFilter = ""
                        }

                        SwbLabel {
                            id: allTagText
                            anchors.centerIn: parent
                            text: qsTr("全部标签")
                            font.pixelSize: 12
                            color: allTagChip.selected ? SwbTheme.primary : SwbTheme.mutedForeground
                        }
                    }

                    Repeater {
                        model: ConfigFilterProxyModel.tagFacets

                        delegate: Rectangle {
                            id: tagChip

                            required property var modelData

                            readonly property bool selected: ConfigFilterProxyModel.tagFilter === modelData.key

                            width: tagChipText.implicitWidth + 22
                            height: 28
                            radius: SwbTheme.radiusSm
                            color: selected
                                   ? SwbTheme.withAlpha(SwbTheme.primary, 0.12)
                                   : (tagChipHover.hovered ? SwbTheme.withAlpha(SwbTheme.foreground, 0.05)
                                                           : "transparent")

                            Behavior on color {
                                ColorAnimation { duration: SwbTheme.animationDuration }
                            }

                            HoverHandler {
                                id: tagChipHover
                                cursorShape: Qt.PointingHandCursor
                            }

                            TapHandler {
                                onTapped: {
                                    // 再次点击同一标签视为取消
                                    ConfigFilterProxyModel.tagFilter = tagChip.selected ? "" : tagChip.modelData.key
                                }
                            }

                            SwbLabel {
                                id: tagChipText
                                anchors.centerIn: parent
                                text: root.tagLabel(tagChip.modelData.key) + " " + tagChip.modelData.count
                                font.pixelSize: 12
                                color: tagChip.selected ? SwbTheme.primary : SwbTheme.mutedForeground
                            }
                        }
                    }
                }

                // 空态引导
                ColumnLayout {
                    visible: ConfigListModel.count === 0
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    spacing: SwbTheme.spaceMd

                    Item { Layout.fillHeight: true }

                    Rectangle {
                        Layout.alignment: Qt.AlignHCenter
                        width: 56
                        height: 56
                        radius: 18
                        color: SwbTheme.withAlpha(SwbTheme.primary, 0.10)

                        IconImage {
                            anchors.centerIn: parent
                            source: "qrc:/icons/net-page.svg"
                            color: SwbTheme.primary
                            sourceSize.width: 26
                            sourceSize.height: 26
                            width: 26
                            height: 26
                            fillMode: Image.PreserveAspectFit
                            smooth: true
                        }
                    }

                    SwbLabel {
                        Layout.alignment: Qt.AlignHCenter
                        text: qsTr("还没有网络配置")
                        font.pixelSize: 15
                        font.bold: true
                        color: SwbTheme.foreground
                    }

                    SwbLabel {
                        Layout.alignment: Qt.AlignHCenter
                        text: qsTr("新建配置或从文件 / URL 导入，即可开始组网")
                        font.pixelSize: 12
                        color: SwbTheme.mutedForeground
                        horizontalAlignment: Text.AlignHCenter
                    }

                    SwbButton {
                        Layout.alignment: Qt.AlignHCenter
                        text: qsTr("新建配置")
                        onClicked: root.createRequested()
                    }

                    Item { Layout.fillHeight: true }
                }

                // 筛选无匹配空态（与「还没有网络配置」区分开）
                ColumnLayout {
                    visible: ConfigListModel.count > 0 && ConfigFilterProxyModel.count === 0
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    spacing: SwbTheme.spaceSm

                    Item { Layout.fillHeight: true }

                    SwbLabel {
                        Layout.alignment: Qt.AlignHCenter
                        text: qsTr("没有匹配的配置")
                        font.pixelSize: 14
                        font.bold: true
                        color: SwbTheme.foreground
                    }

                    SwbLabel {
                        Layout.alignment: Qt.AlignHCenter
                        text: qsTr("换个关键字，或清除筛选条件")
                        font.pixelSize: 12
                        color: SwbTheme.mutedForeground
                    }

                    SwbButton {
                        Layout.alignment: Qt.AlignHCenter
                        Layout.topMargin: SwbTheme.spaceXs
                        variant: "outline"
                        text: qsTr("清除筛选")
                        onClicked: {
                            searchField.clear()
                            ConfigFilterProxyModel.clearFilters()
                        }
                    }

                    Item { Layout.fillHeight: true }
                }

                // 配置卡片网格
                GridView {
                    id: configGrid

                    // 有匹配才铺网格；无配置与无匹配分别走两套空态
                    visible: ConfigFilterProxyModel.count > 0
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    model: ConfigFilterProxyModel
                    // 格子等分容器宽度；delegate 再让出一段间距，保证卡间留白
                    cellWidth: Math.floor(width / root.columnCount)
                    cellHeight: root.cardHeight + root.gridSpacing

                    ScrollBar.vertical: SwbScrollBar {}

                    delegate: Rectangle {
                        id: configCard

                        required property string instanceName
                        required property string displayName
                        required property bool running
                        required property int runState
                        required property bool isExternal
                        required property string virtualIp
                        required property int nodeCount
                        required property int latencyMs
                        required property var tags

                        readonly property bool busy: runState === 1 || runState === 3
                        readonly property bool highlighted: running || busy || runState === 4
                        readonly property color accentColor: root.stateColor(runState, running)
                        readonly property string labelText: displayName || instanceName

                        width: configGrid.cellWidth - root.gridSpacing
                        height: configGrid.cellHeight - root.gridSpacing
                        radius: SwbTheme.radiusSm
                        // 运行中卡片铺一层极浅的状态色，和静止卡片拉开层次
                        color: highlighted
                               ? SwbTheme.withAlpha(accentColor, running ? 0.07 : 0.05)
                               : SwbTheme.popover
                        border.width: 1
                        border.color: highlighted ? SwbTheme.withAlpha(accentColor, 0.45)
                                                  : (cardHover.hovered ? SwbTheme.ring : SwbTheme.border)

                        Behavior on border.color {
                            ColorAnimation { duration: SwbTheme.animationDuration }
                        }
                        Behavior on color {
                            ColorAnimation { duration: SwbTheme.animationDuration }
                        }

                        HoverHandler {
                            id: cardHover
                            cursorShape: Qt.PointingHandCursor
                        }

                        TapHandler {
                            onTapped: root.openConfigRequested(configCard.instanceName)
                        }

                        // 右键 / 长按：重命名与删除（外部实例不提供）
                        TapHandler {
                            acceptedButtons: Qt.RightButton
                            onTapped: {
                                if (!configCard.isExternal)
                                    contextMenu.popup()
                            }
                        }

                        SwbMenu {
                            id: contextMenu

                            SwbMenuItem {
                                text: qsTr("查看详情")
                                onTriggered: root.openConfigRequested(configCard.instanceName)
                            }
                            SwbMenuItem {
                                text: qsTr("重命名")
                                onTriggered: root.renameRequested(configCard.instanceName, configCard.labelText)
                            }
                            SwbMenuItem {
                                text: qsTr("删除")
                                variant: "destructive"
                                onTriggered: root.deleteRequested(configCard.instanceName, configCard.labelText)
                            }
                        }

                        ColumnLayout {
                            anchors.fill: parent
                            anchors.margins: SwbTheme.spaceMd
                            spacing: 0

                            // 第一行：状态胶囊 + 节点/延迟
                            RowLayout {
                                Layout.fillWidth: true
                                spacing: SwbTheme.spaceSm

                                Rectangle {
                                    radius: height / 2
                                    height: 20
                                    width: statePillRow.implicitWidth + 14
                                    color: SwbTheme.withAlpha(configCard.accentColor, 0.14)

                                    Row {
                                        id: statePillRow
                                        anchors.centerIn: parent
                                        spacing: 5

                                        Rectangle {
                                            width: 6
                                            height: 6
                                            radius: 3
                                            anchors.verticalCenter: parent.verticalCenter
                                            color: configCard.accentColor
                                        }

                                        SwbLabel {
                                            anchors.verticalCenter: parent.verticalCenter
                                            text: root.stateText(configCard.runState, configCard.running,
                                                                 configCard.isExternal)
                                            font.pixelSize: 11
                                            color: configCard.accentColor
                                        }
                                    }
                                }

                                Item { Layout.fillWidth: true }

                                // 运行中展示节点数与最快延迟
                                SwbLabel {
                                    visible: configCard.running
                                    text: {
                                        let parts = []
                                        if (configCard.nodeCount > 1)
                                            parts.push(qsTr("%1 节点").arg(configCard.nodeCount))
                                        if (configCard.latencyMs >= 0)
                                            parts.push(qsTr("%1 ms").arg(configCard.latencyMs))
                                        return parts.join(" · ")
                                    }
                                    font.pixelSize: 11
                                    color: SwbTheme.mutedForeground
                                }
                            }

                            // 第二行：配置名称
                            SwbLabel {
                                Layout.fillWidth: true
                                Layout.topMargin: SwbTheme.spaceSm
                                text: configCard.labelText
                                font.pixelSize: 16
                                font.bold: true
                                color: SwbTheme.foreground
                                elide: Text.ElideRight
                            }

                            // 第三行：虚拟 IP 或状态说明
                            SwbLabel {
                                Layout.fillWidth: true
                                Layout.topMargin: 2
                                text: {
                                    if (configCard.running && configCard.virtualIp !== "")
                                        return qsTr("虚拟 IP  %1").arg(configCard.virtualIp)
                                    if (configCard.isExternal)
                                        return qsTr("daemon 中运行的实例")
                                    return qsTr("未运行 · 点击卡片查看配置")
                                }
                                font.pixelSize: 11
                                color: SwbTheme.mutedForeground
                                elide: Text.ElideRight
                            }

                            // 第四行：配置特征标签（私有 / 低延迟 / KCP…），超出折成 +N
                            Row {
                                Layout.topMargin: SwbTheme.spaceSm
                                Layout.fillWidth: true
                                spacing: 6
                                visible: configCard.tags && configCard.tags.length > 0

                                Repeater {
                                    model: configCard.tags
                                                  ? configCard.tags.slice(0, root.maxTags)
                                                  : []

                                    delegate: Rectangle {
                                        required property string modelData

                                        height: 18
                                        width: tagText.implicitWidth + 14
                                        radius: 5
                                        color: SwbTheme.withAlpha(SwbTheme.mutedForeground, 0.10)

                                        SwbLabel {
                                            id: tagText
                                            anchors.centerIn: parent
                                            text: root.tagLabel(modelData)
                                            font.pixelSize: 10
                                            color: SwbTheme.mutedForeground
                                        }
                                    }
                                }

                                // 超出部分折叠提示
                                SwbLabel {
                                    anchors.verticalCenter: parent.verticalCenter
                                    visible: configCard.tags && configCard.tags.length > root.maxTags
                                    text: "+" + (configCard.tags ? configCard.tags.length - root.maxTags : 0)
                                    font.pixelSize: 10
                                    color: SwbTheme.mutedForeground
                                }
                            }

                            Item { Layout.fillHeight: true }

                            // 第四行：启停主操作 + 查看详情
                            RowLayout {
                                Layout.fillWidth: true
                                spacing: SwbTheme.spaceSm

                                SwbButton {
                                    // 外部实例由 daemon 直接管理，前端不提供启停
                                    visible: !configCard.isExternal
                                    enabled: !configCard.busy
                                    text: configCard.runState === 1 ? qsTr("启动中…")
                                        : configCard.runState === 3 ? qsTr("停止中…")
                                        : configCard.running ? qsTr("停止") : qsTr("运行")
                                    variant: configCard.running ? "destructive" : "primary"
                                    onClicked: {
                                        if (configCard.running)
                                            root.stopRequested(configCard.instanceName)
                                        else
                                            root.startRequested(configCard.instanceName)
                                    }
                                }

                                SwbButton {
                                    variant: "outline"
                                    text: qsTr("查看详情")
                                    onClicked: root.openConfigRequested(configCard.instanceName)
                                }

                                Item { Layout.fillWidth: true }
                            }
                        }
                    }
                }
            }
        }
    }

}
