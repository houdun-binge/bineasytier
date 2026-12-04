/*
 * 数值格式化
 *
 * 字节量与速率的显示文本在流量面板、节点行、底部工具栏各需要一次，
 * 原先在运行状态页里写了一份、又被 delegate 借用（跨组件调用页面根的函数）。
 * 提成单例后各处统一，单位进位规则只有一处定义。
 */
pragma Singleton

import QtQuick

QtObject {
    /* 字节数转为人类可读文本（B/KB/MB/GB/TB），百位以上不留小数 */
    function bytes(value) {
        const units = ["B", "KB", "MB", "GB", "TB"]
        let v = Math.max(0, value)
        let i = 0
        while (v >= 1024 && i < units.length - 1) {
            v /= 1024
            i++
        }
        if (i === 0)
            return Math.round(v) + " " + units[i]
        return (v >= 100 ? v.toFixed(0) : v.toFixed(1)) + " " + units[i]
    }

    /* 字节速率（末尾带 /s） */
    function rate(bytesPerSec) {
        return bytes(bytesPerSec) + "/s"
    }
}
