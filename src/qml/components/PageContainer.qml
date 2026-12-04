/* @brief 页面容器组件：通过懒加载管理页面生命周期，并在切换时仅保留当前页实例 */
import QtQuick
import BinEasyTier

/*
 * 页面容器
 *
 * 只有一个 Loader，切页时旧页立即销毁、新页进场带轻微位移与缩放。
 * 页面清单放在 pageComponent() 里按需读取：数组在调用时才构造，
 * 因此不会在 Component 尚未创建时求值。
 */
Item {
    id: root

    /* 当前页面索引：0=网络 1=节点收藏 2=日志 3=设置 */
    property int currentIndex: 0

    readonly property int slideOffset: 36
    readonly property real inactiveScale: 0.985

    /* 索引 -> 页面 Component，越界返回 null（Loader 随即清空） */
    function pageComponent(pageIndex) {
        const pages = [networkPageComponent, favoriteNodesPageComponent,
                       logPageComponent, settingsPageComponent]
        return pages[pageIndex] ?? null
    }

    /* 进场初始姿态：透明、略小、下沉；切页与动画重启共用 */
    function resetPose() {
        pageLoader.opacity = 0
        pageLoader.scale = root.inactiveScale
        pageOffset.y = root.slideOffset
    }

    Component {
        id: networkPageComponent
        NetworkPage {
            anchors.fill: parent
        }
    }

    Component {
        id: favoriteNodesPageComponent
        FavoriteNodesPage {
            anchors.fill: parent
        }
    }

    Component {
        id: logPageComponent
        LogPage {
            anchors.fill: parent
        }
    }

    Component {
        id: settingsPageComponent
        SettingsPage {
            anchors.fill: parent
        }
    }

    Loader {
        id: pageLoader
        objectName: "pageLoader"
        anchors.fill: parent
        sourceComponent: root.pageComponent(root.currentIndex)
        transformOrigin: Item.Center
        transform: Translate {
            id: pageOffset
        }

        // 换页时先把姿态重置掉，避免新页在「已就位」状态闪一帧
        onSourceComponentChanged: root.resetPose()
        onLoaded: enterAnimation.restart()

        // 首帧姿态在这里落定，不依赖 sourceComponent 初始赋值是否发变更信号
        Component.onCompleted: root.resetPose()
    }

    SequentialAnimation {
        id: enterAnimation

        ScriptAction { script: root.resetPose() }

        ParallelAnimation {
            NumberAnimation {
                target: pageLoader
                property: "opacity"
                to: 1
                duration: 160
                easing.type: Easing.OutQuad
            }

            NumberAnimation {
                target: pageLoader
                property: "scale"
                to: 1
                duration: 260
                easing.type: Easing.OutCubic
            }

            NumberAnimation {
                target: pageOffset
                property: "y"
                to: 0
                duration: 270
                easing.type: Easing.OutBack
                easing.overshoot: 0.55
            }
        }
    }
}
