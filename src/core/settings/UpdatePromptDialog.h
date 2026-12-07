/**
 * @file UpdatePromptDialog.h
 * @brief 新版本提示对话框（模态，GUI 提示层）
 *
 * 展示版本号、产物体积、发布名与更新日志，用户三选一：
 * 稍后 / 下载并安装（或无直链时的「前往下载」）/ 打开发布页。
 * 网络编排归 UpdateCheckService，本类只负责问一次并回报选择。
 */
#pragma once

#include <QDialog>

#include "core/settings/UpdateTypes.h"

namespace bineasytier::update {

/** @brief 新版本提示对话框（纯静态用法，不派生信号） */
class UpdatePromptDialog : public QDialog {
public:
    /// 用户选择结果
    enum class Choice {
        Later,    ///< 稍后再说
        Download, ///< 下载并安装（无直链时语义为「前往下载页」）
        OpenPage, ///< 打开发布页
    };

    /**
     * @brief 弹出模态提示并阻塞等待用户选择
     * @param parent 父窗口，可为空
     * @param info   检查结果
     * @return 用户的选择
     */
    static Choice prompt(QWidget *parent, const UpdateInfo &info);
};

} // namespace bineasytier::update
