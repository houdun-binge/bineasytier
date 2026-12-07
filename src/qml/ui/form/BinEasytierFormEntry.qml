/*
 * 表单字段入口
 *
 * 输入仍是 ViewModel 的字段元数据（key / title / type / placeholder / options / from / to ...），
 * 输出是对应类型的控件。类型 → 组件的映射集中在本文件的 kindMap 里，
 * 新增字段类型只需加一行映射，不必改调用方。
 *
 * 过渡说明：列表类字段（stringList / serverList / proxyNetworkList）暂时仍指向尚未替换的
 * 旧渲染器，待列表组件重写完成后一并切到 Bin 系列。
 */
import QtQuick
import QtQuick.Layouts
import BinEasyTier

Loader {
    id: root

    /* 字段元数据，来自 ConfigEditorViewModel 的 formSections */
    required property var field

    /* 是否可用：页面按字段间联动规则覆盖 */
    property bool fieldEnabled: true

    Layout.fillWidth: true

    /* 类型 → 组件映射 */
    readonly property var kindMap: ({
        switch: switchEntry,
        textField: textEntry,
        password: secretEntry,
        comboBox: choiceEntry,
        spinBox: numberEntry,
        filePath: pathEntry,
        keyActions: keyEntry,
        stringList: legacyStringList,
        serverList: legacyServerList,
        proxyNetworkList: legacySubnetList
    })

    sourceComponent: root.kindMap[root.field.type] ?? null

    Component {
        id: switchEntry
        BinEasytierToggleEntry {
            field: root.field
            enabled: root.fieldEnabled
        }
    }

    Component {
        id: textEntry
        BinEasytierTextEntry {
            field: root.field
            enabled: root.fieldEnabled
        }
    }

    Component {
        id: secretEntry
        BinEasytierSecretEntry {
            field: root.field
            enabled: root.fieldEnabled
        }
    }

    Component {
        id: choiceEntry
        BinEasytierChoiceEntry {
            field: root.field
            enabled: root.fieldEnabled
        }
    }

    Component {
        id: numberEntry
        BinEasytierNumberEntry {
            field: root.field
            enabled: root.fieldEnabled
        }
    }

    Component {
        id: pathEntry
        BinEasytierPathEntry {
            field: root.field
            enabled: root.fieldEnabled
        }
    }

    Component {
        id: keyEntry
        BinEasytierKeyActions {
            field: root.field
        }
    }

    // ---- 过渡：列表类字段，待列表组件重写后替换 ----
    Component {
        id: legacyStringList
        FormStringList {
            field: root.field
            enabled: root.fieldEnabled
        }
    }

    Component {
        id: legacyServerList
        FormServerList {
            field: root.field
            enabled: root.fieldEnabled
        }
    }

    Component {
        id: legacySubnetList
        FormProxyNetworkList {
            field: root.field
            enabled: root.fieldEnabled
        }
    }
}
