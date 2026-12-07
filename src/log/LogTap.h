/**
 * @file LogTap.h
 * @brief 日志消费者接口与自动挂接句柄。
 *
 * 命名沿用"旁听"的语义：Tap 只旁听总线，不参与日志产生，
 * 因此实现里再写日志不会造成递归放大（总线分发时不持锁）。
 */
#pragma once

#include "log/LogRecord.h"

namespace bineasytier::log {

/**
 * @brief 日志消费者。
 *
 * 实现必须线程安全：总线可能从任意线程回调。若实现内部要落到
 * QObject 上，请自行切回所属线程，不要假定回调线程。
 */
class Tap
{
public:
    virtual ~Tap() = default;

    /** @brief 收到一条已通过级别过滤的记录。 */
    virtual void onRecord(const Record &record) = 0;
};

/**
 * @brief 把 Tap 的生命周期绑定到作用域。
 *
 * 原实现要求调用方成对调用 addSink/removeSink，漏掉 remove 就会在
 * 析构后继续收到回调（悬垂指针）。这里用 RAII 消除该隐患：
 *
 *     SqliteLogTap tap(repo);
 *     log::Scope scoped(&tap);   // 构造即挂接
 *     ...                        // 离开作用域自动摘除
 */
class Scope
{
public:
    explicit Scope(Tap *tap);
    ~Scope();

    Scope(const Scope &) = delete;
    Scope &operator=(const Scope &) = delete;
    Scope(Scope &&other) noexcept;
    Scope &operator=(Scope &&other) noexcept;

    /** @brief 提前摘除，重复调用无副作用。 */
    void detach();

private:
    Tap *m_tap = nullptr;
};

} // namespace bineasytier::log
