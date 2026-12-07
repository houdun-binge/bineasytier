/**
 * @file LogRecord.h
 * @brief 日志记录的数据模型：严重级别、通道、单条记录。
 *
 * 与原实现的关键差异：
 * - 级别保留为强类型枚举并沿用历史整型取值，兼容设置项中持久化的旧数值；
 *   新增 Debug(-1) 供现场排查时临时开启，不必再改代码。
 * - 通道用枚举替代自由文本，调用方无法拼错分类；细粒度来源名通过
 *   Record::tag 保留，因此既有 "[VpnController] ..." 这类可读性不会丢失。
 * - Record 是纯值类型，可自由拷贝、排入队列、跨线程传递。
 */
#pragma once

#include <QString>
#include <QtGlobal>

namespace bineasytier::log {

/**
 * @brief 日志严重级别。
 *
 * 数值必须与历史持久化格式保持一致（Info=0 / Warning=1 / Error=2 / 关闭=3），
 * 否则升级后用户的日志级别设置会漂移到别的档位。
 */
enum class Severity : int {
    Debug = -1,  ///< 仅在显式开启时输出，用于定位疑难问题
    Info = 0,    ///< 常规过程信息
    Warning = 1, ///< 可恢复的异常，默认阈值
    Error = 2,   ///< 功能失败，需要用户介入
    Silent = 3,  ///< 不是级别而是"关闭"哨兵，作为阈值时丢弃全部记录
    None = 3     ///< Silent 的历史别名，供设置项反序列化路径使用
};

/** @brief 级别的可读名称，用于控制台与界面展示。 */
QString severityName(Severity severity);

/** @brief 把设置中保存的整型值还原为级别，越界值回落到 Warning。 */
Severity severityFromLegacy(int raw);

/**
 * @brief 日志通道，按子系统划分。
 *
 * 通道的作用是让"日志页按模块过滤"成为可能，也让输出格式能对齐成列。
 * 需要更细的来源信息时用 Record::tag，不要增加通道。
 */
enum class Channel {
    Core,     ///< 应用骨架、生命周期
    Config,   ///< 配置解析与序列化
    Runtime,  ///< 实例运行态与守护进程交互
    Daemon,   ///< 守护进程注册、帧协议
    Storage,  ///< SQLite 仓储与文件读写
    Platform, ///< 自启动、注册表等操作系统集成
    Settings, ///< 用户设置与危险操作
    Update    ///< 版本检查与升级
};

/** @brief 通道的稳定短名（小写，可直接进日志文件做 grep）。 */
QString channelName(Channel channel);

/** @brief 由短名反查通道，未知名称回落到 Core。 */
Channel channelFromName(const QString &name);

/**
 * @brief 一条已定级的日志记录。
 *
 * seq 由总线单调递增分配，用于在控制台与持久化层之间对齐同一批记录；
 * 环形缓冲区回放时也依赖它判断新旧。
 */
struct Record {
    Severity severity = Severity::Info;
    Channel channel = Channel::Core;
    QString text;        ///< 正文
    QString tag;         ///< 可选细粒度来源，为空时取通道名
    qint64 epochMs = 0;  ///< 采集时刻（UTC 毫秒）
    quint64 seq = 0;     ///< 全局单调序号

    /** @brief 单行控制台格式：`12:03:41.512 W [runtime/VpnController] ...`。 */
    QString toConsoleLine() const;
};

} // namespace bineasytier::log
