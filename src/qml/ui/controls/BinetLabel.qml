/*
 * BinetLabel v2 — 文本标签
 *
 * variant: "default" | "muted" | "faint" | "title" | "subtitle"
 * title/subtitle 预设字号字重，其余跟随外部 font 设置。
 */
import QtQuick
import BinEasyTier

Text {
    id: control

    property string variant: "default"

    readonly property bool isTitle: variant === "title"
    readonly property bool isSubtitle: variant === "subtitle"

    color: variant === "muted" ? BinetTheme.mutedForeground
         : variant === "faint" ? BinetTheme.faintForeground
         : BinetTheme.foreground

    font.pixelSize: isTitle ? BinetTheme.fontH1
                  : isSubtitle ? BinetTheme.fontSizeSm
                  : BinetTheme.fontSize
    font.weight: isTitle ? Font.DemiBold : Font.Medium
    renderType: Text.QtRendering
    renderTypeQuality: Text.HighQuality
}
