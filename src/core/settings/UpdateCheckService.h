/** @file UpdateCheckService.h @brief 通过 Gitee 仓库清单检查 BinEasyTier 新版本并下载更新 */
#pragma once

#include <QList>
#include <QObject>
#include <QString>

class QNetworkAccessManager;
class QNetworkReply;
class QWidget;

/**
 * @class UpdateCheckService
 * @brief 版本更新检查与安装包下载
 *
 * 数据来源（按优先级）：
 *   1. 仓库内更新清单 update.json（Gitee raw 地址），可控且不受其他发布干扰；
 *   2. 回退：Gitee releases API，只接受 tag 以数字/v 开头的应用发版，
 *      避免把仓库里 server-bin-* 之类的资源发布误判为新版本。
 *
 * 下载：直接把当前平台的安装包下载到临时目录，完成后可立即运行。
 */
class UpdateCheckService : public QObject {
    Q_OBJECT

public:
    /// 清单中的单个下载产物
    struct UpdateAsset {
        QString platform;    ///< 平台标识，例如 windows-x64
        QString kind;        ///< 产物类型，例如 setup / portable
        QString name;        ///< 文件名
        QString url;         ///< 下载地址
        qint64 size = 0;     ///< 字节数，0 表示未知
    };

    struct UpdateInfo {
        bool available = false;
        QString latestVersion;
        QString title;
        QString body;
        QString downloadUrl; ///< 当前平台首选直接下载地址，可能为空
        QString releaseUrl;  ///< 发布页地址
        QList<UpdateAsset> assets;
        QString errorMessage;
    };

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
     * @param parent 进度与结果对话框的父窗口，可为空
     */
    void downloadUpdate(const UpdateInfo &info, QWidget *parent = nullptr);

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
    void showUpdateDialog(const UpdateInfo &info);

    static QString platformKey();
    static bool isAppReleaseTag(const QString &tag);
    static UpdateInfo parseManifest(const QByteArray &payload, bool *ok);

    QNetworkAccessManager *m_networkAccessManager = nullptr;
};
