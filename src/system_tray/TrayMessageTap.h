/**
 * @file TrayMessageTap.h
 * @brief 托盘通知的消费端接口
 *
 * 与日志子系统的 bineasytier::log::Tap 保持同一形态：接口只有回调，挂接与摘除由
 * Scope 以 RAII 完成，订阅方析构时自动退出，不必手工配对。
 */
#pragma once

#include "system_tray/TrayMessageTypes.h"

namespace bineasytier::tray {

/** @brief 托盘通知消费者 */
class Tap {
public:
    virtual ~Tap() = default;

    /** @brief 收到一条托盘通知 */
    virtual void onTrayMessage(const TrayMessage &message) = 0;
};

/**
 * @brief 订阅作用域
 *
 * 构造即挂接、析构即摘除。作为成员使用时请声明在需要回调的成员之后，
 * 这样析构顺序保证「先退订、再拆对象」。
 */
class Scope {
public:
    explicit Scope(Tap *tap);
    ~Scope();

    Scope(const Scope &) = delete;
    Scope &operator=(const Scope &) = delete;
    Scope(Scope &&) = delete;
    Scope &operator=(Scope &&) = delete;

    /// 当前挂接的消费者，可能为空
    Tap *tap() const { return m_tap; }

private:
    Tap *m_tap = nullptr;
};

} // namespace bineasytier::tray
