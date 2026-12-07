/**
 * @file TrayMessageBus.h
 * @brief 托盘通知的全局总线
 *
 * 业务层通过 bineasytier::tray::info/warning/error 提交通知，总线再广播给当前所有
 * 订阅者，调用方因此不需要持有 QSystemTrayIcon，也不必关心托盘是否可用。
 *
 * 线程模型与日志总线一致：订阅表由读写锁保护，分发时先在锁内取快照、
 * 再在锁外回调，订阅者在回调中增删订阅不会自锁。
 */
#pragma once

#include "system_tray/TrayMessageTap.h"
#include "system_tray/TrayMessageTypes.h"

#include <QString>

namespace bineasytier::tray {

/// 挂接消费者；空指针与重复挂接都会被忽略
void attach(Tap *tap);
/// 摘除消费者；未挂接时无副作用
void detach(Tap *tap);
/// 清空所有消费者，仅用于测试隔离
void clearTaps();
/// 广播一条通知；没有订阅者时静默丢弃
void publish(const TrayMessage &message);

/// 普通提示
void info(const QString &title, const QString &message, int durationMs = 3000);
/// 警告提示
void warning(const QString &title, const QString &message, int durationMs = 3000);
/// 错误提示
void error(const QString &title, const QString &message, int durationMs = 3000);

} // namespace bineasytier::tray
