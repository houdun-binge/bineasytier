/**
 * @file LogEntry.h
 * @brief 日志表的行模型（持久化 DTO）。
 *
 * 与运行时事件 bineasytier::log::Record 的区别：
 * - Record 是"刚刚发生了什么"，带全局序号和通道枚举，供分发与回放使用；
 * - LogEntry 是"数据库里存着什么"，带主键，来源用字符串保存，
 *   以便早期版本写入的日志仍能正确读回。
 *
 * 两者刻意不共用结构体：一旦合并，任何一方加字段都会污染另一方，
 * 而迁移数据库 schema 的成本远高于多写十行转换。
 */
#pragma once

#include "log/LogRecord.h"

#include <QString>
#include <QtGlobal>

/** @brief 日志级别沿用运行时枚举，数值与历史数据库中的存储值一致。 */
using LogLevel = bineasytier::log::Severity;

/** @brief 日志表中的一行。 */
struct LogEntry {
    qint64 id = 0;              ///< 主键，0 表示尚未写库
    qint64 timestamp = 0;       ///< UTC 毫秒
    LogLevel level = LogLevel::Info;
    QString context;            ///< 来源（历史字段名保持 context，便于复用旧数据）
    QString message;            ///< 正文

    /// 逐字段相等：列表模型据此判断「重新加载出来的还是同一批数据」
    bool operator==(const LogEntry &) const = default;
};
