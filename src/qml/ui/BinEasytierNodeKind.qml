/*
 * 在线节点类别语义
 *
 * 「这台节点是什么」与「链路怎么走」是两件事，原先只展示后者（直连/中转/服务器），
 * 用户节点与公共服务器节点混在同一张列表里，滚到中段就分不清谁是谁。
 * 类别键由 NodeInfoModel 下发（local / user / server），本单例集中维护
 * 文案、图标与配色，避免分段标题和行内标签两处各写一份漂移。
 *
 * 配色只用于「类别识别」，不参与健康度表达：
 *   本机   → 弱前景（它是自己，不需要强调）
 *   用户   → primary（与我同一侧的真实设备）
 *   服务器 → accent（基础设施，公共入口与中继）
 * 延迟的绿/橙/红与链路的直连/中转仍由 Theme.qml 的状态色表达，两套色不重叠。
 */
pragma Singleton

import QtQuick
import BinEasyTier

QtObject {
    readonly property string local: "local"
    readonly property string user: "user"
    readonly property string server: "server"

    /* 分段标题文案（完整称呼） */
    function title(kind) {
        if (kind === server)
            return qsTr("服务器节点")
        if (kind === local)
            return qsTr("本机")
        return qsTr("用户节点")
    }

    /* 行内标签文案（短称呼） */
    function badgeText(kind) {
        if (kind === server)
            return qsTr("服务器")
        if (kind === local)
            return qsTr("本机")
        return qsTr("用户")
    }

    /* 分段标题右侧的一句话说明 */
    function description(kind) {
        if (kind === server)
            return qsTr("公共入口与中继")
        if (kind === local)
            return qsTr("本机虚拟地址")
        return qsTr("其他设备")
    }

    /* 类别图标：填充风格与 server.svg 一致，缩到 12px 仍可辨认 */
    function iconSource(kind) {
        if (kind === server)
            return "qrc:/icons/server.svg"
        if (kind === local)
            return "qrc:/icons/home.svg"
        return "qrc:/icons/user.svg"
    }

    function tint(kind) {
        if (kind === server)
            return BinEasytierTheme.accent
        if (kind === local)
            return BinEasytierTheme.mutedForeground
        return BinEasytierTheme.primary
    }
}
