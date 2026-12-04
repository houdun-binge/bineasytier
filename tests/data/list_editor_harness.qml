/*
 * 列表编辑器冒烟测试的载体
 *
 * 三个编辑器各塞两行数据：delegate 只有模型非空时才实例化，
 * 角色绑定（uri / publicKey / cidr / mappedCidr / allow / value）也就此求值。
 * 第二行刻意留空 publicKey 与 allow，覆盖「无公钥不加【安全】标记」与
 * 「协议归一化回落到全选」两条分支。
 */
import QtQuick
import BinEasyTier

Window {
    width: 640
    height: 600
    visible: false

    ServerListItem {
        objectName: "serverEditor"
        width: 480

        Component.onCompleted: {
            model.append({ uri: "tcp://example.com:11010", publicKey: "PUBKEY" })
            model.append({ uri: "tcp://example.com:11011", publicKey: "" })
        }
    }

    ProxyNetworkListItem {
        objectName: "proxyEditor"
        width: 480
        y: 160

        Component.onCompleted: {
            model.append({ cidr: "192.168.1.0/24", mappedCidr: "", allow: "tcp,udp" })
            model.append({ cidr: "10.0.0.0/8", mappedCidr: "10.1.0.0/16", allow: "" })
        }
    }

    EditableList {
        objectName: "stringEditor"
        width: 480
        y: 360
        itemKey: "value"
        addDialogTitle: qsTr("添加监听地址")

        Component.onCompleted: {
            model.append({ value: "0.0.0.0:11010" })
            model.append({ value: "127.0.0.1:11010" })
        }
    }
}
