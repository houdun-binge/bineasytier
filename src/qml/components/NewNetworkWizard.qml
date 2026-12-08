/*
 * 新建网络四步向导（一期 B-2）
 *
 * 流程：模式选择 → 基本参数 → 节点选择 → 确认汇总。
 * 数据面全部复用现有 ViewModel，零后端改动：
 *   createConfig() 建实例 → ConfigEditorViewModel 写字段 → save() 落库 → 可选立即启动。
 * 「导入配置」不在向导内展开：发出 importChosen() 由调用方拉起既有导入对话框。
 */
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import BinEasyTier

BinEasytierDialog {
    id: wizard

    signal importChosen()
    signal created(string instanceName)

    readonly property int stepCount: 4
    property int step: 0
    property string mode: ""            // "quick" | "create"
    property bool touched: false        // step1 出错前不红字
    property bool autoStart: true

    // 收集的字段（step 间往返不丢）
    property string displayName: ""
    property string networkName: ""
    property string networkSecret: ""
    property string hostname: ""
    property bool useDhcp: true
    property string virtualIp: ""
    property var peers: []              // [{uri, publicKey}]
    property bool latencyFirst: false
    property bool privateMode: false
    property bool enableEncryption: true

    // 高级项（默认折叠）：向导只放最常改的几项，其余开关仍在配置页「高级设置」页签
    property bool advancedOpen: false
    property bool enableIpv6: true
    property string exitNodesText: ""
    property string routesText: ""
    property string proxyCidrsText: ""

    /* 各步校验：通过才允许下一步 */
    function stepValid() {
        if (step === 0)
            return mode !== ""
        if (step === 1) {
            if (networkName.trim() === "" || networkSecret.trim() === "")
                return false
            if (!useDhcp && virtualIp.trim() === "")
                return false
            if (!useDhcp && virtualIp.trim() !== ""
                    && !/^\d{1,3}(\.\d{1,3}){3}\/\d{1,2}$/.test(virtualIp.trim()))
                return false
        }
        return true
    }

    function resetWizard() {
        step = 0
        mode = ""
        touched = false
        displayName = ""
        networkName = ""
        networkSecret = ""
        hostname = ""
        useDhcp = true
        virtualIp = ""
        peers = []
        latencyFirst = false
        privateMode = false
        enableEncryption = true
        autoStart = true
        advancedOpen = false
        enableIpv6 = true
        exitNodesText = ""
        routesText = ""
        proxyCidrsText = ""
        peersInput.clear()
    }

    /* 高级项输入：空格 / 英文逗号 / 中文逗号 / 分号都当分隔符，去重保序 */
    function splitList(text) {
        const out = []
        const parts = text.split(/[\s,，;；]+/)
        for (let i = 0; i < parts.length; ++i) {
            const value = parts[i].trim()
            if (value !== "" && out.indexOf(value) < 0)
                out.push(value)
        }
        return out
    }

    /* 确认页摘要：只列真正改过的项，默认值不占版面 */
    function advancedSummary() {
        const parts = []
        if (!enableIpv6)
            parts.push(qsTr("IPv6 关闭"))
        const exits = splitList(exitNodesText).length
        const routes = splitList(routesText).length
        const cidrs = splitList(proxyCidrsText).length
        if (exits > 0)
            parts.push(qsTr("出口节点 %1").arg(exits))
        if (routes > 0)
            parts.push(qsTr("路由 %1").arg(routes))
        if (cidrs > 0)
            parts.push(qsTr("代理子网 %1").arg(cidrs))
        return parts.length === 0 ? qsTr("默认") : parts.join(" · ")
    }

    /* peers 文本框 → [{uri, publicKey}]，支持每行 "uri 公钥" 或纯 uri */
    function collectPeers() {
        const list = []
        const lines = peersInput.text.split("\n")
        for (let i = 0; i < lines.length; ++i) {
            let line = lines[i].trim()
            if (line === "" || line.startsWith("#"))
                continue
            let publicKey = ""
            const sp = line.indexOf(" ")
            if (sp > 0) {
                publicKey = line.slice(sp + 1).trim()
                line = line.slice(0, sp).trim()
            }
            list.push({ uri: line, publicKey: publicKey })
        }
        peers = list
    }

    function finish() {
        // 建实例（重名等失败返回 ""，错误由列表模型统一提示）
        const instanceName = NetworkPageViewModel.createConfig()
        if (instanceName === "")
            return false

        const ed = ConfigEditorViewModel
        ed.displayName = displayName.trim()
        ed.networkName = networkName.trim()
        ed.networkSecret = networkSecret.trim()
        ed.hostname = hostname.trim()
        ed.dhcp = useDhcp
        ed.ipv4 = useDhcp ? "" : virtualIp.trim()
        ed.servers = peers
        ed.latencyFirst = latencyFirst
        ed.privateMode = privateMode
        ed.enableEncryption = enableEncryption

        // 高级项：空输入等价于「不设置」，不要传空串覆盖
        ed.enableIpv6 = enableIpv6
        ed.exitNodes = splitList(exitNodesText)
        ed.customRoutes = splitList(routesText)
        const cidrs = splitList(proxyCidrsText)
        const networks = []
        for (let i = 0; i < cidrs.length; ++i)
            networks.push({ cidr: cidrs[i], mappedCidr: "", allow: [] })
        ed.proxyNetworks = networks

        ed.save()

        if (autoStart)
            NetworkPageViewModel.startConfig(instanceName)

        wizard.created(instanceName)
        wizard.resetWizard()
        wizard.close()
        return true
    }

    preferredWidth: 560
    title: qsTr("新建网络")
    closePolicy: Popup.CloseOnEscape

    onClosed: resetWizard()

    contentItem: ColumnLayout {
        spacing: 0

        // ============ 步骤指示器 ============
        RowLayout {
            Layout.fillWidth: true
            Layout.topMargin: 4
            Layout.bottomMargin: BinEasytierTheme.spaceLg
            spacing: 0

            Repeater {
                model: wizard.stepCount

                delegate: RowLayout {
                    id: stepDot
                    required property int index
                    spacing: 6

                    Rectangle {
                        Layout.preferredWidth: 22
                        Layout.preferredHeight: 22
                        radius: 11
                        color: wizard.step >= stepDot.index ? BinEasytierTheme.primary : BinEasytierTheme.border
                        opacity: wizard.step === stepDot.index ? 1.0 : (wizard.step > stepDot.index ? 0.75 : 0.5)

                        BinEasytierLabel {
                            anchors.centerIn: parent
                            text: stepDot.index + 1
                            font.pixelSize: 11
                            color: BinEasytierTheme.primaryForeground
                        }
                    }

                    BinEasytierLabel {
                        text: [qsTr("模式"), qsTr("参数"), qsTr("节点"), qsTr("确认")][stepDot.index]
                        font.pixelSize: 12
                        color: wizard.step === stepDot.index ? BinEasytierTheme.foreground : BinEasytierTheme.mutedForeground
                    }

                    Item {
                        Layout.preferredWidth: 14
                        Layout.preferredHeight: 1
                        visible: stepDot.index < wizard.stepCount - 1

                        Rectangle {
                            anchors.verticalCenter: parent.verticalCenter
                            width: 14
                            height: 1
                            color: wizard.step > stepDot.index ? BinEasytierTheme.primary : BinEasytierTheme.border
                        }
                    }
                }
            }
        }

        // ============ 步骤内容 ============
        StackLayout {
            Layout.fillWidth: true
            currentIndex: wizard.step

            // ---- Step 0：模式选择 ----
            ColumnLayout {
                spacing: BinEasytierTheme.spaceSm

                WizardModeCard {
                    iconText: "⚡"
                    title: qsTr("快速加入")
                    subtitle: qsTr("加入已有的 EasyTier 网络，只需网络名与密钥")
                    selected: wizard.mode === "quick"
                    onChosen: wizard.mode = "quick"
                }

                WizardModeCard {
                    iconText: "🛠"
                    title: qsTr("自建网络")
                    subtitle: qsTr("创建自己的虚拟网络，可自定义网段与节点")
                    selected: wizard.mode === "create"
                    onChosen: wizard.mode = "create"
                }

                WizardModeCard {
                    iconText: "📥"
                    title: qsTr("导入配置")
                    subtitle: qsTr("从 TOML 文件或 URL 导入完整配置，无需向导")
                    selected: false
                    onChosen: {
                        wizard.importChosen()
                        wizard.resetWizard()
                        wizard.close()
                    }
                }
            }

            // ---- Step 1：基本参数 ----
            ColumnLayout {
                spacing: BinEasytierTheme.spaceSm

                ColumnLayout {
                    spacing: 4
                    BinEasytierLabel { text: qsTr("配置名称"); font.pixelSize: 13 }
                    BinEasytierTextField {
                        Layout.fillWidth: true
                        placeholderText: qsTr("在本应用中显示的名字，如\"我的局域网\"")
                        text: wizard.displayName
                        onTextEdited: wizard.displayName = displayText
                    }
                }

                ColumnLayout {
                    spacing: 4
                    BinEasytierLabel { text: qsTr("网络名称"); font.pixelSize: 13 }
                    BinEasytierTextField {
                        Layout.fillWidth: true
                        placeholderText: qsTr("EasyTier 网络标识，加入方须一致")
                        text: wizard.networkName
                        onTextEdited: wizard.networkName = displayText
                        error: wizard.networkName.trim() === "" && wizard.touched
                    }
                }

                ColumnLayout {
                    spacing: 4
                    BinEasytierLabel { text: qsTr("网络密钥"); font.pixelSize: 13 }
                    BinEasytierTextField {
                        Layout.fillWidth: true
                        placeholderText: qsTr("同网络名 + 密钥的设备才能加入")
                        text: wizard.networkSecret
                        onTextEdited: wizard.networkSecret = displayText
                        error: wizard.networkSecret.trim() === "" && wizard.touched
                    }
                }

                ColumnLayout {
                    spacing: 4
                    BinEasytierLabel { text: qsTr("主机名"); font.pixelSize: 13 }
                    BinEasytierTextField {
                        Layout.fillWidth: true
                        placeholderText: qsTr("选填，留空自动生成")
                        text: wizard.hostname
                        onTextEdited: wizard.hostname = displayText
                    }
                }

                RowLayout {
                    Layout.topMargin: BinEasytierTheme.spaceXs

                    BinEasytierLabel {
                        text: qsTr("自动分配 IP (DHCP)")
                        font.pixelSize: 13
                    }
                    Item { Layout.fillWidth: true }
                    BinEasytierSwitch {
                        checked: wizard.useDhcp
                        onToggled: wizard.useDhcp = checked
                        Accessible.name: qsTr("自动分配 IP")
                    }
                }

                ColumnLayout {
                    spacing: 4
                    BinEasytierLabel { text: qsTr("本机虚拟 IP"); font.pixelSize: 13 }
                    BinEasytierTextField {
                        Layout.fillWidth: true
                        placeholderText: qsTr("如 10.144.144.1/24")
                        text: wizard.virtualIp
                        onTextEdited: wizard.virtualIp = displayText
                        enabled: !wizard.useDhcp
                        error: !wizard.useDhcp
                               && wizard.virtualIp.trim() !== ""
                               && !/^\d{1,3}(\.\d{1,3}){3}\/\d{1,2}$/.test(wizard.virtualIp.trim())
                    }
                }

                // ---- 高级（默认折叠）----
                // 只放新建时最常改的几项；传输协议、P2P、安全模式等仍在
                // 配置页「高级设置」页签里，避免向导变成第二张设置表
                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.topMargin: BinEasytierTheme.spaceXs
                    spacing: BinEasytierTheme.spaceXs

                    AbstractButton {
                        Layout.fillWidth: true
                        implicitHeight: 32
                        hoverEnabled: true
                        onClicked: wizard.advancedOpen = !wizard.advancedOpen
                        Accessible.name: qsTr("高级设置")

                        background: Rectangle {
                            radius: BinEasytierTheme.radiusSm
                            color: parent.hovered
                                   ? BinEasytierTheme.withAlpha(BinEasytierTheme.foreground, 0.05)
                                   : "transparent"
                        }

                        contentItem: RowLayout {
                            spacing: BinEasytierTheme.spaceXs

                            BinEasytierLabel {
                                text: qsTr("高级")
                                font.pixelSize: 13
                                color: BinEasytierTheme.foreground
                            }
                            BinEasytierLabel {
                                text: qsTr("IPv6 · 出口节点 · 自定义路由 · 代理子网")
                                font.pixelSize: 11
                                color: BinEasytierTheme.mutedForeground
                                elide: Text.ElideRight
                                Layout.fillWidth: true
                            }
                            BinEasytierLabel {
                                text: wizard.advancedOpen ? qsTr("收起") : qsTr("展开")
                                font.pixelSize: 11
                                color: BinEasytierTheme.primary
                            }
                        }
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        visible: wizard.advancedOpen
                        spacing: BinEasytierTheme.spaceXs

                        RowLayout {
                            BinEasytierLabel {
                                text: qsTr("启用 IPv6")
                                font.pixelSize: 13
                            }
                            Item { Layout.fillWidth: true }
                            BinEasytierSwitch {
                                checked: wizard.enableIpv6
                                onToggled: wizard.enableIpv6 = checked
                                Accessible.name: qsTr("启用 IPv6")
                            }
                        }

                        BinEasytierLabel {
                            text: qsTr("以下留空即不设置；多个值用空格或逗号分隔。")
                            font.pixelSize: 11
                            color: BinEasytierTheme.mutedForeground
                            wrapMode: Text.WordWrap
                            Layout.fillWidth: true
                        }

                        ColumnLayout {
                            spacing: 4
                            BinEasytierLabel { text: qsTr("出口节点"); font.pixelSize: 13 }
                            BinEasytierTextField {
                                Layout.fillWidth: true
                                placeholderText: qsTr("如 10.126.126.1")
                                text: wizard.exitNodesText
                                onTextEdited: wizard.exitNodesText = displayText
                            }
                        }

                        ColumnLayout {
                            spacing: 4
                            BinEasytierLabel { text: qsTr("自定义路由"); font.pixelSize: 13 }
                            BinEasytierTextField {
                                Layout.fillWidth: true
                                placeholderText: qsTr("如 192.168.10.0/24")
                                text: wizard.routesText
                                onTextEdited: wizard.routesText = displayText
                            }
                        }

                        ColumnLayout {
                            spacing: 4
                            BinEasytierLabel { text: qsTr("代理子网"); font.pixelSize: 13 }
                            BinEasytierTextField {
                                Layout.fillWidth: true
                                placeholderText: qsTr("如 192.168.1.0/24（映射与放行协议在配置页设置）")
                                text: wizard.proxyCidrsText
                                onTextEdited: wizard.proxyCidrsText = displayText
                            }
                        }
                    }
                }
            }

            // ---- Step 2：节点选择 ----
            ColumnLayout {
                spacing: BinEasytierTheme.spaceSm

                BinEasytierLabel {
                    text: qsTr("对等节点")
                    font.pixelSize: BinEasytierTheme.fontH3
                }

                BinEasytierLabel {
                    text: qsTr("可跳过：之后在配置页随时添加。每行一条 peer URI，可空格分隔公钥，# 开头为注释。")
                    font.pixelSize: 12
                    color: BinEasytierTheme.mutedForeground
                    wrapMode: Text.WordWrap
                    Layout.fillWidth: true
                }

                BinEasytierTextArea {
                    id: peersInput
                    objectName: "peersInput"

                    Layout.fillWidth: true
                    Layout.preferredHeight: 140
                    placeholderText: qsTr("tcp://public.easytier.top:11010")
                    wrapMode: TextEdit.NoWrap
                    font.pixelSize: 13
                }
            }

            // ---- Step 3：确认汇总 ----
            ColumnLayout {
                spacing: BinEasytierTheme.spaceSm

                WizardSummaryRow { rowLabel: qsTr("模式"); rowValue: wizard.mode === "quick" ? qsTr("快速加入") : qsTr("自建网络") }
                WizardSummaryRow { rowLabel: qsTr("配置名称"); rowValue: wizard.displayName || "—" }
                WizardSummaryRow { rowLabel: qsTr("网络名称"); rowValue: wizard.networkName || "—" }
                WizardSummaryRow { rowLabel: qsTr("网络密钥"); rowValue: wizard.networkSecret === "" ? "—" : "••••••" }
                WizardSummaryRow { rowLabel: qsTr("IP 分配"); rowValue: wizard.useDhcp ? qsTr("DHCP 自动") : (wizard.virtualIp || "—") }
                WizardSummaryRow { rowLabel: qsTr("对等节点"); rowValue: wizard.peers.length === 0 ? qsTr("无") : qsTr("%1 条").arg(wizard.peers.length) }
                WizardSummaryRow { rowLabel: qsTr("高级"); rowValue: wizard.advancedSummary() }

                RowLayout {
                    Layout.topMargin: BinEasytierTheme.spaceSm

                    BinEasytierLabel { text: qsTr("创建后立即启动"); font.pixelSize: 13 }
                    Item { Layout.fillWidth: true }
                    BinEasytierSwitch {
                        checked: wizard.autoStart
                        onToggled: wizard.autoStart = checked
                        Accessible.name: qsTr("创建后立即启动")
                    }
                }
            }
        }
    }

    footer: DialogButtonBox {
        BinEasytierButton {
            text: qsTr("取消")
            variant: "ghost"
            onClicked: wizard.reject()
        }

        BinEasytierButton {
            text: qsTr("上一步")
            variant: "outline"
            visible: wizard.step > 0 && wizard.step < wizard.stepCount
            onClicked: wizard.step -= 1
        }

        BinEasytierButton {
            text: wizard.step === wizard.stepCount - 1 ? qsTr("创建网络") : qsTr("下一步")
            enabled: wizard.stepValid()
            onClicked: {
                if (wizard.step === 0)
                    wizard.touched = false
                if (wizard.step === 1)
                    wizard.touched = true
                if (wizard.step === 2)
                    wizard.collectPeers()
                if (wizard.step === wizard.stepCount - 1) {
                    wizard.finish()
                } else {
                    wizard.step += 1
                }
            }
        }
    }

    /* ============ 内部组件 ============ */

    component WizardModeCard: AbstractButton {
        id: modeCard

        property bool selected: false
        property string iconText: ""
        property string title: ""
        property string subtitle: ""

        Layout.fillWidth: true
        implicitHeight: 64
        hoverEnabled: true

        // 不复用 AbstractButton.toggled()：那是基类信号，重新声明会与 virtual 冲突
        signal chosen()

        background: Rectangle {
            radius: BinEasytierTheme.radius
            color: modeCard.selected ? BinEasytierTheme.withAlpha(BinEasytierTheme.primary, 0.1)
                  : modeCard.hovered ? BinEasytierTheme.surfaceHover : BinEasytierTheme.popover
            border.width: modeCard.selected ? 1 : 0
            border.color: BinEasytierTheme.primary
        }

        contentItem: RowLayout {
            spacing: BinEasytierTheme.spaceSm

            BinEasytierLabel { text: modeCard.iconText; font.pixelSize: 20 }

            ColumnLayout {
                spacing: 2

                BinEasytierLabel {
                    text: modeCard.title
                    font.pixelSize: 14
                    color: modeCard.selected ? BinEasytierTheme.primary : BinEasytierTheme.foreground
                }
                BinEasytierLabel {
                    text: modeCard.subtitle
                    font.pixelSize: 12
                    color: BinEasytierTheme.mutedForeground
                    elide: Text.ElideRight
                    Layout.fillWidth: true
                }
            }

            Item { Layout.fillWidth: true }

            Rectangle {
                visible: modeCard.selected
                width: 16; height: 16; radius: 8
                color: BinEasytierTheme.primary
                BinEasytierLabel { anchors.centerIn: parent; text: "✓"; font.pixelSize: 10; color: BinEasytierTheme.primaryForeground }
            }
        }

        onClicked: modeCard.chosen()
        Accessible.name: modeCard.title
    }

    component WizardSummaryRow: RowLayout {
        id: summaryRow

        property string rowLabel: ""
        property string rowValue: ""

        BinEasytierLabel {
            text: summaryRow.rowLabel
            font.pixelSize: 13
            color: BinEasytierTheme.mutedForeground
            Layout.preferredWidth: 88
        }
        BinEasytierLabel {
            text: summaryRow.rowValue
            font.pixelSize: 13
            elide: Text.ElideRight
            Layout.fillWidth: true
        }
    }
}
