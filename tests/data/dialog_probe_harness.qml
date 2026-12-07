/*
 * 对话框抓帧载体：BinEasytierInputDialog 与 BinEasytierConfirmDialog 各挂一个实例，
 * 打开动作由测试侧控制，用于复核 footer 按钮的主题化视觉。
 */
import QtQuick
import BinEasyTier

Window {
    id: win

    width: 560
    height: 420
    visible: true
    color: BinEasytierTheme.background

    // 抓帧主题：测试侧经 context property snapshotTheme 传 "light"/"dark"，缺省跟随系统
    Component.onCompleted: {
        if (typeof snapshotTheme !== "undefined" && snapshotTheme !== "")
            BinEasytierTheme.mode = snapshotTheme
    }

    BinEasytierInputDialog {
        id: inputDialog

        objectName: "inputDialog"
        title: qsTr("重命名配置")
        placeholderText: qsTr("请输入新的配置名称")
    }

    BinEasytierConfirmDialog {
        id: confirmDialog

        objectName: "confirmDialog"
        title: qsTr("删除配置")
        question: qsTr("确定要删除配置「demo-office」吗？此操作不可撤销。")
    }
}
