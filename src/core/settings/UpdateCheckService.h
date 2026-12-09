/** @file UpdateCheckService.h @brief 通过 Gitee 仓库清单检查 BinEasyTier 新版本并下载更新 */
#pragma once

#include "core/settings/UpdateTypes.h"

#include <QObject>
#include <QString>

class QNetworkAccessManager;
class QNetworkReply;

/**
 * @class UpdateCheckService
 * @brief 版本更新检查与安装包下载
 *
 * 职责只保留网络编排：
 * - 数据来源（按优先级）：仓库内更新清单 update.json（Gitee raw 地址），失败时
 *   回退 Gitee releases API——只接受 tag 以数字/v 开头的应用发版，
 *   避免把仓库里 server-bin-* 之类的资源发布误判为新版本；
 * - 下载：把当前平台的安装包下载到临时目录，完成后可立即运行。
 *
 * 版本比较在 SemanticVersion，数据类型在 UpdateTypes，新版本提示弹窗在
 * UpdatePromptDialog，均不在本类。
 */
class UpdateCheckService : public QObject {
    Q_OBJECT

public:
    /// 数据类型从公共头重导出，保持既有调用方书写方式不变
    using UpdateAsset = bineasytier::update::UpdateAsset;
    using UpdateInfo = bineasytier::update::UpdateInfo;

    explicit UpdateCheckService(QObject *parent = nullptr);

    /**
     * @brief 检查最新版本
     * @param currentVersion 当前前端版本号
     * @param notifyWhenUpToDate true=手动检查（无事发生也提示），false=启动时静默检查
     */
    void checkLatestRelease(const QString &currentVersion, bool notifyWhenUpToDate = false);

    /**
     * @brief 下载更新安装包
     * @param info 检查结果
     *
     * 进度与结果提示都交由平台层呈现（Windows 用系统 IProgressDialog/TaskDialog），
     * 本类不再持有任何界面类型。
     */
    void downloadUpdate(const UpdateInfo &info);

signals:
    void updateAvailable(const UpdateInfo &info);
    void noUpdateAvailable(const QString &message);
    void updateCheckFailed(const QString &message);
    void checkFinished();
    void downloadProgress(qint64 received, qint64 total);
    void downloadFinished(const QString &filePath);
    void downloadFailed(const QString &message);

private:
    void fetchManifest(const QString &currentVersion, bool notifyWhenUpToDate);
    void fetchReleasesFallback(const QString &currentVersion, bool notifyWhenUpToDate);
    void handleManifestReply(QNetworkReply *reply, const QString &currentVersion, bool notifyWhenUpToDate);
    void handleReleasesReply(QNetworkReply *reply, const QString &currentVersion, bool notifyWhenUpToDate);
    void finishCheck(const UpdateInfo &info, const QString &currentVersion, bool notifyWhenUpToDate);
    void failCheck(const QString &message, bool notifyWhenUpToDate);

    static QString platformKey();
    static bool isAppReleaseTag(const QString &tag);
    static UpdateInfo parseManifest(const QByteArray &payload, bool *ok);

    QNetworkAccessManager *m_networkAccessManager = nullptr;
};
