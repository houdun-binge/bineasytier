/**
 * @file TrayMessageTypes.h
 * @brief 托盘通知的公共类型
 *
 * 这些类型刻意不依赖 QSystemTrayIcon：业务层只描述「要显示什么」，具体由谁
 * 显示（真实托盘、测试记录器、未来的其他通知后端）由订阅方决定。
 */
#pragma once

#include <QString>

/// 通知级别，最终映射到系统托盘的提示图标
enum class TrayMessageLevel {
    Info = 0,    ///< 普通提示
    Warning = 1, ///< 警告提示
    Error = 2    ///< 错误提示
};

/// 一条托盘通知
struct TrayMessage {
    TrayMessageLevel level = TrayMessageLevel::Info; ///< 级别
    QString title;                                   ///< 标题
    QString message;                                 ///< 正文
    int durationMs = 3000;                           ///< 建议展示时长（毫秒）
};
