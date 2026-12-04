/**
 * @file FrameProtocol.h
 * @brief 字节流上的长度前缀帧编解码
 *
 * daemon 的 wire 格式为「4 字节大端长度 + JSON 载荷」，长度值不含长度头自身：
 * @code
 *   +----------------+----------------------------+
 *   | uint32 BE (N)  | payload (N 字节, UTF-8)     |
 *   +----------------+----------------------------+
 * @endcode
 *
 * decode() 以循环方式拆帧，天然处理半包（数据不足则留在缓冲区等下次）与
 * 粘包（一次调用返回多帧）。
 */
#pragma once

#include <QByteArray>
#include <QList>

/** @brief 帧编解码器；无状态，全部为静态方法 */
class FrameProtocol {
public:
    /// 帧长度头占用字节数
    static constexpr int kHeaderSize = 4;
    /// 单帧载荷上限；超过视为垃圾数据，直接清空缓冲区避免无限等待
    static constexpr quint32 kMaxPayloadSize = 16u * 1024u * 1024u;

    /// 为载荷加上长度头
    static QByteArray encode(const QByteArray &payload);

    /**
     * @brief 从缓冲区拆出所有完整帧
     * @param buffer 输入输出缓冲区；调用后只保留未完成的半包尾部
     * @return 按到达顺序排列的载荷列表
     */
    static QList<QByteArray> decode(QByteArray &buffer);
};
