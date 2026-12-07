/**
 * @file LogBus.h
 * @brief 进程级日志总线。
 *
 * 架构说明（相对上游实现的重做点）：
 * 1. 没有 QObject 单例。总线是一组自由函数 + 静态状态，不参与 Qt 对象树，
 *    因此可以在 main() 之前、在 QCoreApplication 构造之前安全使用。
 * 2. 阈值是原子量，读者无锁；订阅表由读写锁保护，发布时只在锁内做快照，
 *    真正回调在锁外进行 —— 允许 Tap 内部再次写日志而不死锁。
 * 3. 保留最近若干条记录的环形缓冲区，界面打开日志页时可以先回放，
 *    解决"启动早期日志在页面创建前就丢了"的老问题。
 * 4. 编译期裁剪：BINEASYTIER_LOG_MIN_SEVERITY 宏可在 release 包里把 Debug/Info
 *    整段消掉，参数表达式不会被求值。
 */
#pragma once

#include "log/LogRecord.h"
#include "log/LogTap.h"

#include <QVector>

namespace bineasytier::log {

namespace bus {

/** @brief 设置全局阈值，低于该级别的记录在入口处丢弃。 */
void setThreshold(Severity threshold);

/** @brief 当前阈值。 */
Severity threshold();

/** @brief 该级别是否会被输出（供调用方跳过昂贵的消息拼接）。 */
bool accepts(Severity severity);

/** @brief 挂接消费者；重复挂接同一指针会被忽略，空指针忽略。 */
void attach(Tap *tap);

/** @brief 摘除消费者；未挂接时无副作用。 */
void detach(Tap *tap);

/** @brief 摘除全部消费者（主要给测试与退出流程使用）。 */
void clearTaps();

/** @brief 当前挂接的消费者数量。 */
int tapCount();

/**
 * @brief 提交一条记录。
 * @param severity 级别
 * @param channel  通道
 * @param text     正文
 * @param tag      细粒度来源，可空
 */
void publish(Severity severity, Channel channel, const QString &text, const QString &tag = {});

/**
 * @brief 取最近 limit 条记录（按时间正序）。
 *
 * 缓冲区容量由 setHistoryCapacity 决定，默认 512 条。总线关闭历史
 * （容量 0）时返回空。
 */
QVector<Record> recent(int limit);

/** @brief 调整环形缓冲区容量，0 表示不保留历史。 */
void setHistoryCapacity(int capacity);

/** @brief 已发布的记录总数，可用来判断是否有新日志产生。 */
quint64 publishedCount();

/** @brief 打开/关闭标准输出。默认开启，安装包内可关闭以避免无控制台时的开销。 */
void setConsoleEnabled(bool enabled);
bool consoleEnabled();

/** @brief 清空环形缓冲区，不影响已挂接的消费者。 */
void clearHistory();

} // namespace bus

// ---- 便捷入口：绝大多数调用点用这三个就够了 ----------------------------

inline void info(Channel channel, const QString &text, const QString &tag = {})
{
    bus::publish(Severity::Info, channel, text, tag);
}

inline void warning(Channel channel, const QString &text, const QString &tag = {})
{
    bus::publish(Severity::Warning, channel, text, tag);
}

inline void error(Channel channel, const QString &text, const QString &tag = {})
{
    bus::publish(Severity::Error, channel, text, tag);
}

inline void debug(Channel channel, const QString &text, const QString &tag = {})
{
    bus::publish(Severity::Debug, channel, text, tag);
}

} // namespace bineasytier::log

// ---- 编译期裁剪宏 -------------------------------------------------------
//
// 用法：BINEASYTIER_LOG_INFO(Channel::Runtime, QStringLiteral("...") % arg)
// 未达编译期下限时整条语句被消除，消息表达式不求值。

#ifndef BINEASYTIER_LOG_MIN_SEVERITY
#define BINEASYTIER_LOG_MIN_SEVERITY (-1)
#endif

#define BINEASYTIER_LOG_AT(minSev, sevValue, channel, textExpr, ...)                                    \
    do {                                                                                          \
        if constexpr ((sevValue) >= (minSev)) {                                                    \
            if (::bineasytier::log::bus::accepts(static_cast<::bineasytier::log::Severity>(sevValue))) {        \
                ::bineasytier::log::bus::publish(static_cast<::bineasytier::log::Severity>(sevValue), (channel), \
                                           (textExpr), ##__VA_ARGS__);                             \
            }                                                                                      \
        }                                                                                          \
    } while (false)

#define BINEASYTIER_LOG_DEBUG(channel, textExpr, ...) \
    BINEASYTIER_LOG_AT(BINEASYTIER_LOG_MIN_SEVERITY, -1, channel, textExpr, ##__VA_ARGS__)
#define BINEASYTIER_LOG_INFO(channel, textExpr, ...) \
    BINEASYTIER_LOG_AT(BINEASYTIER_LOG_MIN_SEVERITY, 0, channel, textExpr, ##__VA_ARGS__)
#define BINEASYTIER_LOG_WARN(channel, textExpr, ...) \
    BINEASYTIER_LOG_AT(BINEASYTIER_LOG_MIN_SEVERITY, 1, channel, textExpr, ##__VA_ARGS__)
#define BINEASYTIER_LOG_ERROR(channel, textExpr, ...) \
    BINEASYTIER_LOG_AT(BINEASYTIER_LOG_MIN_SEVERITY, 2, channel, textExpr, ##__VA_ARGS__)
