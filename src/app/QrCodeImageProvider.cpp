/**
 * @file QrCodeImageProvider.cpp
 * @brief 分享配置二维码的 QML 图像源实现
 */
#include "app/QrCodeImageProvider.h"

#include <QUrl>

#include <qrcodegen.hpp>

#include <algorithm>
#include <new>
#include <stdexcept>

namespace bineasytier {
namespace {

/// 扫码识别要求的静区宽度（模块数），QR 规范推荐值
constexpr int kQuietZoneModules = 4;

/// QML 未指定 sourceSize 时的默认边长（像素）
constexpr int kDefaultSizePx = 240;

/// 黑模块颜色（不透明纯黑，保证扫码对比度）
constexpr QRgb kBlackRgb = 0xFF000000;
/// 底色（不透明纯白）
constexpr QRgb kWhiteRgb = 0xFFFFFFFF;

/**
 * @brief 把二维码矩阵放大为位图
 *
 * 每个模块取整数像素放大（边长 = 模块数 × scale），不留小数边界，
 * 最近邻放大天然无锯齿。静区直接由白底空出，不画任何模块。
 */
QImage renderQrMatrix(const qrcodegen::QrCode &qr, int sidePx)
{
    const int modules = qr.getSize();
    const int modulesWithQuiet = modules + kQuietZoneModules * 2;

    // 至少每模块 1 像素；requestedSize 小于矩阵时按 1 像素/模块绘制
    const int scale = std::max(1, sidePx / modulesWithQuiet);
    const int imageSide = modulesWithQuiet * scale;

    QImage image(imageSide, imageSide, QImage::Format_RGB32);
    image.fill(kWhiteRgb);

    // 模块坐标 → 像素坐标：原点偏移静区宽度后再乘 scale，
    // 每个模块填充 scale×scale 的像素块
    for (int y = 0; y < modules; ++y) {
        for (int x = 0; x < modules; ++x) {
            if (!qr.getModule(x, y))
                continue;
            const int px = (kQuietZoneModules + x) * scale;
            for (int dy = 0; dy < scale; ++dy) {
                auto *line = reinterpret_cast<QRgb *>(
                    image.scanLine((kQuietZoneModules + y) * scale + dy));
                for (int dx = 0; dx < scale; ++dx)
                    line[px + dx] = kBlackRgb;
            }
        }
    }
    return image;
}

} // namespace

QrCodeImageProvider::QrCodeImageProvider()
    : QQuickImageProvider(QQuickImageProvider::Image)
{
}

QImage QrCodeImageProvider::requestImage(const QString &id, QSize *size,
                                         const QSize &requestedSize)
{
    // QML 侧 encodeURIComponent 编码，这里还原原文；对未编码输入同样安全
    // （fromPercentEncoding 对不含 '%' 的串原样返回）
    const QString text = QUrl::fromPercentEncoding(id.toUtf8());

    const int sidePx = requestedSize.width() > 0 && requestedSize.height() > 0
                           ? std::min(requestedSize.width(), requestedSize.height())
                           : kDefaultSizePx;

    QImage image;
    // encodeText 在文本超出 QR 容量（版本 40）时抛 std::length_error；
    // 还有极小概率的 bad_alloc（矩阵分配失败），同样兜住返回空图
    try {
        const qrcodegen::QrCode qr =
            qrcodegen::QrCode::encodeText(text.toUtf8().constData(),
                                          qrcodegen::QrCode::Ecc::MEDIUM);
        image = renderQrMatrix(qr, sidePx);
    } catch (const std::length_error &) {
        image = QImage();
    } catch (const std::bad_alloc &) {
        image = QImage();
    }

    if (size)
        *size = image.size();
    return image;
}

} // namespace bineasytier
