/**
 * @file DownloadProgress.h
 * @brief 更新包下载进度提示（阻断式提示之外的第二种平台 UI）
 *
 * 动机：UpdateCheckService 原用 QProgressDialog，属 Qt Widgets；Windows 下改用
 * IProgressDialog（shlobj，系统自带）即可，其它平台仍回落到 QProgressDialog。
 *
 * 用法：构造即显示，setProgress 刷新，收到 canceled() 后由调用方 abort 网络请求，
 * 流程结束时 close()。
 */
#pragma once

#include <QObject>
#include <QString>

namespace bineasytier::platform {

class DownloadProgress : public QObject {
    Q_OBJECT

public:
    /// 按平台创建；title 为对话框标题，cancelText 为取消按钮文案
    static DownloadProgress *create(const QString &title, const QString &cancelText,
                                    QObject *parent = nullptr);

    ~DownloadProgress() override;

    /// 刷新进度；total <= 0 表示未知总量（只显示已下载）
    virtual void setProgress(qint64 received, qint64 total) = 0;

    /// 关闭并销毁底层对话框（本对象随后由调用方 deleteLater）
    virtual void close() = 0;

signals:
    /// 用户点击取消
    void canceled();

protected:
    explicit DownloadProgress(QObject *parent = nullptr);
};

} // namespace bineasytier::platform
