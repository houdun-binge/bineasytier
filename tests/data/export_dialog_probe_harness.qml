/*
 * 导出 URL 对话框抓帧载体：挂一个 ConfigUrlExportDialog 实例，
 * 打开动作由测试侧控制，用于复核分享二维码渲染与超长降级提示。
 */
import QtQuick
import BinEasyTier

Window {
    id: win

    width: 620
    height: 900
    visible: true
    color: BinEasytierTheme.background

    // 抓帧主题：测试侧经 context property snapshotTheme 传 "light"/"dark"，缺省跟随系统
    Component.onCompleted: {
        if (typeof snapshotTheme !== "undefined" && snapshotTheme !== "")
            BinEasytierTheme.mode = snapshotTheme
    }

    ConfigUrlExportDialog {
        id: exportDialog

        objectName: "exportDialog"
    }
}
