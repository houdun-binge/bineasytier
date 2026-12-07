/**
 * @file DaemonServicePrompt.h
 * @brief daemon 系统服务的用户提示文案（平台相关）
 *
 * 「后端服务没注册 / 没运行」这类提示必须说清当前平台到底会发生什么：
 * Windows 是注册服务 + UAC 提权，Linux 是 pkexec + systemd unit。
 * 文案留在平台层，装配层就不必再用 #if 分叉出两套对话框。
 *
 * 只放文本，不做判定、不弹窗——判定在 DaemonRegisterHelper，弹窗在调用方。
 */
#pragma once

#include "platform/DaemonRegisterHelper.h"

#include <QString>

namespace bineasytier::platform {

/**
 * @brief 需要用户确认注册/启动服务时的提示正文
 * @param action requiredAction() 的结果（None / UnsupportedPlatform 不在本函数职责内）
 */
QString describeServiceRequirement(DaemonRegisterHelper::RequiredAction action);

/// 提权注册或启动失败时的提示正文
QString describeServiceEnsureFailure();

/// 找不到 daemon 可执行文件时的提示正文（携带探测到的路径）
QString describeMissingDaemonBinary(const QString &binaryPath);

}  // namespace bineasytier::platform
