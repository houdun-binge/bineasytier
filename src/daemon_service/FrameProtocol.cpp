/**
 * @file FrameProtocol.cpp
 * @brief 字节流上的长度前缀帧编解码实现
 */
#include "daemon_service/FrameProtocol.h"

#include "log/LogBus.h"

#include <QtEndian>

namespace {

constexpr char kLogTag[] = "FrameProtocol";

/// 读取长度头；调用方保证缓冲区至少 kHeaderSize 字节
quint32 readLength(const QByteArray &buffer)
{
    return qFromBigEndian<quint32>(reinterpret_cast<const uchar *>(buffer.constData()));
}

} // namespace

QByteArray FrameProtocol::encode(const QByteArray &payload)
{
    QByteArray frame;
    frame.resize(kHeaderSize);
    qToBigEndian<quint32>(static_cast<quint32>(payload.size()),
                          reinterpret_cast<uchar *>(frame.data()));
    frame.append(payload);
    return frame;
}

QList<QByteArray> FrameProtocol::decode(QByteArray &buffer)
{
    QList<QByteArray> payloads;

    while (buffer.size() >= kHeaderSize) {
        const quint32 length = readLength(buffer);

        if (length > kMaxPayloadSize) {
            // 长度头不可信时后续字节没有对齐基准，只能整体丢弃
            bineasytier::log::warning(bineasytier::log::Channel::Daemon,
                                QStringLiteral("帧长度 %1 超上限 %2，丢弃接收缓冲区")
                                    .arg(length)
                                    .arg(kMaxPayloadSize),
                                kLogTag);
            buffer.clear();
            return payloads;
        }

        // 半包：留到下次数据到达再拼
        if (static_cast<quint32>(buffer.size()) - kHeaderSize < length)
            break;

        payloads.append(buffer.mid(kHeaderSize, static_cast<int>(length)));
        buffer.remove(0, kHeaderSize + static_cast<int>(length));
    }

    return payloads;
}
