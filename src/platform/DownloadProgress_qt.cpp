/**
 * @file DownloadProgress_qt.cpp
 * @brief 非 Windows 下载进度：QProgressDialog
 *
 * Linux 桌面本就依赖 Qt Widgets（DDE 前端），这里保持与原实现一致的观感。
 */
#include "platform/DownloadProgress.h"

#include <QProgressDialog>

namespace bineasytier::platform {

namespace {

class QtDownloadProgress : public DownloadProgress {
    Q_OBJECT

public:
    QtDownloadProgress(const QString &title, const QString &cancelText, QObject *parent)
        : DownloadProgress(parent)
    {
        m_dialog = new QProgressDialog(title, cancelText, 0, 0, nullptr);
        m_dialog->setWindowTitle(title);
        m_dialog->setWindowModality(Qt::ApplicationModal);
        m_dialog->setMinimumDuration(0);
        m_dialog->setAutoClose(false);
        m_dialog->setAutoReset(false);
        m_dialog->setValue(0);
        m_dialog->show();

        connect(m_dialog, &QProgressDialog::canceled, this, [this]() { emit canceled(); });
    }

    ~QtDownloadProgress() override
    {
        delete m_dialog;
    }

    void setProgress(qint64 received, qint64 total) override
    {
        if (!m_dialog)
            return;
        if (total > 0) {
            m_dialog->setMaximum(100);
            m_dialog->setValue(static_cast<int>(received * 100 / total));
        }
    }

    void close() override
    {
        if (!m_dialog)
            return;
        m_dialog->close();
        delete m_dialog;
        m_dialog = nullptr;
    }

private:
    QProgressDialog *m_dialog = nullptr;
};

} // namespace

DownloadProgress::DownloadProgress(QObject *parent)
    : QObject(parent)
{
}

DownloadProgress::~DownloadProgress() = default;

DownloadProgress *DownloadProgress::create(const QString &title, const QString &cancelText,
                                           QObject *parent)
{
    return new QtDownloadProgress(title, cancelText, parent);
}

} // namespace bineasytier::platform

#include "DownloadProgress_qt.moc"
