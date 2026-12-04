/*
 * 节点收藏页冒烟测试的载体
 *
 * 页面在空库上只会渲染空状态，行 delegate 不会实例化。这里先经 ViewModel 插入
 * 两个节点（一个带公钥一个不带），让列表真正渲染出两行，从而覆盖行内的
 * 状态点、安全标记、测速结果占位与三个行内动作按钮。
 */
import QtQuick
import BinEasyTier

Window {
    width: 900
    height: 700
    visible: false

    FavoriteNodesPage {
        objectName: "favoritesPage"
        anchors.fill: parent

        Component.onCompleted: {
            FavoriteNodeViewModel.addNode("测试节点甲", "tcp://127.0.0.1:11010", "PUBKEY")
            FavoriteNodeViewModel.addNode("测试节点乙", "tcp://127.0.0.1:11011", "")
        }
    }
}
