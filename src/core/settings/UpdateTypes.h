/**
 * @file UpdateTypes.h
 * @brief 版本更新检查的公共数据类型
 *
 * 被 UpdateCheckService（网络编排）与 UpdatePromptDialog（GUI 提示）共用，
 * 独立成头以避免两者互相依赖。
 */
#pragma once

#include <QList>
#include <QString>

namespace bineasytier::update {

/// 清单中的单个下载产物
struct UpdateAsset {
    QString platform;    ///< 平台标识，例如 windows-x64
    QString kind;        ///< 产物类型，例如 setup / portable
    QString name;        ///< 文件名
    QString url;         ///< 下载地址
    QString sha256;      ///< 产物 SHA-256 摘要（小写十六进制），空表示未提供
    qint64 size = 0;     ///< 字节数，0 表示未知
};

/// 一次版本检查的完整结果
struct UpdateInfo {
    bool available = false;
    QString latestVersion;
    QString title;
    QString body;
    QString downloadUrl;    ///< 当前平台首选直接下载地址，可能为空
    QString downloadSha256; ///< downloadUrl 对应产物的 SHA-256，空表示不校验
    QString releaseUrl;     ///< 发布页地址
    QList<UpdateAsset> assets;
    QString errorMessage;
};

} // namespace bineasytier::update
