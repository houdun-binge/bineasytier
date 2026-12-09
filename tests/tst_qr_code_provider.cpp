/**
 * @file tst_qr_code_provider.cpp
 * @brief 分享配置二维码图像源测试
 *
 * 覆盖：方阵与静区结构、真实长 URL、超长输入降级、percent 编码往返、
 * 同输入确定性。QR 矩阵本身的正确性由 Nayuki 库保证（广泛使用的参考
 * 实现），这里只验证 provider 层的契约。
 */
#include <QColor>
#include <QImage>
#include <QSize>
#include <QTest>

#include "app/QrCodeImageProvider.h"

namespace {

constexpr int kQuietZoneModules = 4;

/// version 1 的最小边长（21 模块）加两侧静区，provider 输出不可能比这更小
constexpr int kMinImageSide = 21 + kQuietZoneModules * 2;

QString percentEncode(const QString &text)
{
    // 与 QML encodeURIComponent 等价的百分号编码（仅保守字符除外）
    static const QString safe = QStringLiteral(
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_.~");
    QString out;
    const QByteArray utf8 = text.toUtf8();
    for (const char ch : utf8) {
        const uchar byte = static_cast<uchar>(ch);
        if (safe.contains(QChar::fromLatin1(static_cast<char>(byte))))
            out += QChar::fromLatin1(static_cast<char>(byte));
        else
            // "%1" 前的一个 '%' 是模板里的字面量，替换后得到 "%3A" 这样的三元组
            out += QStringLiteral("%1")
                       .arg(byte, 2, 16, QLatin1Char('0'))
                       .prepend(QLatin1Char('%'))
                       .toUpper();
    }
    return out;
}

} // namespace

class QrCodeImageProviderTest : public QObject {
    Q_OBJECT

private slots:
    /// 短 URL：方阵、含静区、四角纯白、finder pattern 起始模块为黑
    void rendersSquareImageWithQuietZone();

    /// 真实规模 URL（约 700 字符，贴近实际配置导出体积）可渲染
    void handlesRealisticLongUrl();

    /// 超出 QR 版本 40 容量的输入返回空 QImage，QML 侧以此显示降级提示
    void returnsEmptyForOversizedInput();

    /// 编码与未编码的 id 产生同一结果（decode 往返一致）
    void decodesPercentEncodedIdConsistently();

    /// 同一输入两次请求逐像素一致（QR 编码确定性）
    void deterministicForSameInput();

private:
    bineasytier::QrCodeImageProvider m_provider;
};

void QrCodeImageProviderTest::rendersSquareImageWithQuietZone()
{
    QSize reportedSize;
    // "bin://demo" percent-encoded
    const QImage image = m_provider.requestImage(
        QStringLiteral("bin%3A%2F%2Fdemo"), &reportedSize, QSize());

    QVERIFY(!image.isNull());
    QCOMPARE(image.width(), image.height());
    QVERIFY(image.width() >= kMinImageSide);
    QCOMPARE(reportedSize, image.size());
    QCOMPARE(image.format(), QImage::Format_RGB32);

    // 四角都在静区（至少 kQuietZoneModules 见方的白边），必为纯白
    const QRgb white = 0xFFFFFFFF;
    QCOMPARE(image.pixel(0, 0), white);
    QCOMPARE(image.pixel(image.width() - 1, 0), white);
    QCOMPARE(image.pixel(0, image.height() - 1), white);
    QCOMPARE(image.pixel(image.width() - 1, image.height() - 1), white);

    // 静区：scale 前的第 4 像素行/列仍是白（模块从第 32 像素起）
    QCOMPARE(image.pixel(kQuietZoneModules, kQuietZoneModules),
             static_cast<QRgb>(0xFFFFFFFF));

    // 默认尺寸路径：未指定 requestedSize 时用 240 像素期望值，
    // 短文本是低版本码（模块少），边长应明显小于 240
    QVERIFY(image.width() < 240);

    // "bin://demo" 10 字符 → version 1（21 模块），scale = 240/29 = 8
    constexpr int kScale = 8;

    // finder 三层同心结构（黑框-白环-黑心），防止模块坐标未乘 scale 的回归：
    // 历史 bug 是模块像素坐标漏乘 scale，黑块坍缩成 1 像素行/列，
    // 当时 (4,4) 恰好是黑模块起点，弱断言全过、图不可扫
    QCOMPARE(image.pixel((kQuietZoneModules + 0) * kScale, (kQuietZoneModules + 0) * kScale),
             static_cast<QRgb>(0xFF000000));            // module(0,0) 外框角
    QCOMPARE(image.pixel((kQuietZoneModules + 1) * kScale, (kQuietZoneModules + 1) * kScale),
             static_cast<QRgb>(0xFFFFFFFF));            // module(1,1) 白环角
    QCOMPARE(image.pixel((kQuietZoneModules + 2) * kScale, (kQuietZoneModules + 2) * kScale),
             static_cast<QRgb>(0xFF000000));            // module(2,2) 黑心角
    QCOMPARE(image.pixel((kQuietZoneModules + 3) * kScale, (kQuietZoneModules + 3) * kScale),
             static_cast<QRgb>(0xFF000000));            // module(3,3) 黑心中心

    // 黑像素占比下限：QR 有效区约三成像素为黑，缩到全图仍远超 10%；
    // 坍缩 bug 下黑像素不足 2%，此断言必失败
    long blackCount = 0;
    for (int y = 0; y < image.height(); ++y)
        for (int x = 0; x < image.width(); ++x)
            if (image.pixel(x, y) == static_cast<QRgb>(0xFF000000))
                ++blackCount;
    QVERIFY2(blackCount > static_cast<long>(image.width()) * image.height() / 10,
             qPrintable(QStringLiteral("黑像素过少（%1/%2），模块疑似未按 scale 填充")
                            .arg(blackCount)
                            .arg(image.width() * image.height())));
}

void QrCodeImageProviderTest::handlesRealisticLongUrl()
{
    // 构造约 700 字符的伪分享 URL（base64url 字母表，比典型配置导出更长）
    QString url = QStringLiteral("bin://");
    const QString alphabet = QStringLiteral(
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_");
    for (int i = 0; i < 700; ++i)
        url += alphabet.at(i % alphabet.size());

    const QImage image = m_provider.requestImage(
        percentEncode(url), nullptr, QSize(192, 192));

    QVERIFY(!image.isNull());
    // requestedSize=192：高版本码模块多，边长恰好压在 192 附近
    QVERIFY(image.width() <= 192 + 64);
    QVERIFY(image.width() >= image.height());
}

void QrCodeImageProviderTest::returnsEmptyForOversizedInput()
{
    // QR byte 模式容量上限 2953 字节：给 4000 字符必失败
    const QString oversized = QStringLiteral("bin://") + QStringLiteral("A").repeated(4000);
    const QImage image = m_provider.requestImage(
        percentEncode(oversized), nullptr, QSize());

    QVERIFY(image.isNull());
}

void QrCodeImageProviderTest::decodesPercentEncodedIdConsistently()
{
    const QString text = QStringLiteral("bin://abc-DEF_123~");
    QSize sizeA;
    QSize sizeB;
    const QImage encoded = m_provider.requestImage(percentEncode(text), &sizeA, QSize(120, 120));
    const QImage plain = m_provider.requestImage(text, &sizeB, QSize(120, 120));

    QVERIFY(!encoded.isNull());
    QCOMPARE(sizeA, sizeB);
    QCOMPARE(encoded.size(), plain.size());
    QVERIFY(encoded == plain);
}

void QrCodeImageProviderTest::deterministicForSameInput()
{
    const QString text = QStringLiteral("bin://determinism-check");
    const QImage first = m_provider.requestImage(percentEncode(text), nullptr, QSize(160, 160));
    const QImage second = m_provider.requestImage(percentEncode(text), nullptr, QSize(160, 160));

    QVERIFY(!first.isNull());
    QVERIFY(first == second);
}

QTEST_MAIN(QrCodeImageProviderTest)

#include "tst_qr_code_provider.moc"
