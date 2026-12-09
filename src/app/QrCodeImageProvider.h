/**
 * @file QrCodeImageProvider.h
 * @brief 分享配置二维码的 QML 图像源
 *
 * QML 侧用法：
 * @code
 * Image {
 *     source: "image://qr/" + encodeURIComponent(url)
 *     sourceSize: Qt.size(192, 192)
 * }
 * @endcode
 *
 * 设计要点：
 * - URL 一律经 percent-encoding 后拼进 source：`bin://` 内含 `:` 与 `/`，
 *   不编码的话 QUrl 的 path 解析会把它们当路径分隔符，id 语义产生歧义
 * - 二维码固定黑白配色：扫码识别依赖高对比度，跟主题亮暗无关
 * - 输入超出 QR byte 模式容量（版本 40，2953 字节）时返回空 QImage，
 *   QML 侧经 status === Image.Error 显示降级文案
 */
#pragma once

#include <QQuickImageProvider>

namespace bineasytier {

class QrCodeImageProvider : public QQuickImageProvider {
public:
    QrCodeImageProvider();

    /**
     * @brief 把 id 解码为文本并渲染二维码
     * @param id            percent-encoded 的分享文本（UTF-8）
     * @param size          返回实际图像尺寸，可为空
     * @param requestedSize QML sourceSize 给出的期望尺寸；宽高取较小值做边长，
     *                      未指定时用默认值
     * @return 二维码 QImage（含静区、纯白底）；无法编码时为空图像
     */
    QImage requestImage(const QString &id, QSize *size,
                        const QSize &requestedSize) override;
};

} // namespace bineasytier
