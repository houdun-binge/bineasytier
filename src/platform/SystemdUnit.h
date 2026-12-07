/**
 * @file SystemdUnit.h
 * @brief bineasytier-daemon 的 systemd unit 文本渲染
 *
 * 单独成文件的原因：unit 内容属于纯字符串构造，与「如何提权安装」无关，
 * 拆开后可以独立断言内容，也避免后端实现里混入大段字面量。
 */
#pragma once

#include <QString>

namespace bineasytier::platform {

/**
 * @brief 按 systemd 规则转义 ExecStart / WorkingDirectory 的值
 *
 * systemd 的带引号值使用反斜杠转义，与 shell 规则不同，不要混用。
 */
QString escapeSystemdValue(QString value);

/**
 * @brief 渲染 bineasytier-daemon 的 unit 文本
 * @param daemonBinaryPath daemon 可执行文件路径
 * @return 含 [Unit] / [Service] / [Install] 三段的完整 unit 内容
 */
QString renderSystemdUnit(const QString &daemonBinaryPath);

} // namespace bineasytier::platform
