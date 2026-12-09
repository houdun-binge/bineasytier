/**
 * @file DownloadProgress_win.cpp
 * @brief Windows 下载进度：IProgressDialog（shlobj），不依赖 Qt Widgets
 *
 * IProgressDialog 用模态进度条 + 取消按钮，观感与系统下载一致；
 * 取消按钮以 HasUserCancelled() 轮询的方式回传（该控件没有回调消息），
 * 因此用 200ms 定时器检查，命中即发 canceled()。
 */
#include "platform/DownloadProgress.h"

#include <QTimer>

#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif
#include <windows.h>
#include <shlobj.h>
#include <objbase.h>

namespace bineasytier::platform {

namespace {

class Win32DownloadProgress : public DownloadProgress {
    Q_OBJECT

public:
    Win32DownloadProgress(const QString &title, const QString &cancelText, QObject *parent)
        : DownloadProgress(parent)
    {
        CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
        m_ownsCom = true;

        if (SUCCEEDED(CoCreateInstance(CLSID_ProgressDialog, nullptr, CLSCTX_INPROC_SERVER,
                                       IID_IProgressDialog, reinterpret_cast<void **>(&m_dialog)))
            && m_dialog) {
            m_title = title.toStdWString();
            m_cancelText = cancelText.toStdWString();
            m_dialog->SetTitle(m_title.c_str());
            m_dialog->SetCancelMsg(m_cancelText.c_str(), nullptr);
            m_dialog->SetLine(1, L"", false, nullptr);
            // 1 = 百分比进度条；未知总量时用 0 走跑马灯
            m_dialog->StartProgressDialog(GetActiveWindow(),
                                          nullptr, PROGDLG_NORMAL | PROGDLG_AUTOTIME, nullptr);

            m_pollTimer = new QTimer(this);
            m_pollTimer->setInterval(200);
            connect(m_pollTimer, &QTimer::timeout, this, [this]() {
                if (m_dialog && m_dialog->HasUserCancelled()) {
                    m_pollTimer->stop();
                    emit canceled();
                }
            });
            m_pollTimer->start();
        }
    }

    ~Win32DownloadProgress() override
    {
        close();
        if (m_dialog)
            m_dialog->Release();
        if (m_ownsCom)
            CoUninitialize();
    }

    void setProgress(qint64 received, qint64 total) override
    {
        if (!m_dialog)
            return;
        if (total <= 0) {
            m_dialog->SetProgress64(static_cast<ULONGLONG>(received), 0);
            return;
        }
        m_dialog->SetProgress64(static_cast<ULONGLONG>(received), static_cast<ULONGLONG>(total));
    }

    void close() override
    {
        if (m_pollTimer)
            m_pollTimer->stop();
        if (m_dialog && !m_closed) {
            m_dialog->StopProgressDialog();
            m_closed = true;
        }
    }

private:
    IProgressDialog *m_dialog = nullptr;
    QTimer *m_pollTimer = nullptr;
    bool m_ownsCom = false;
    bool m_closed = false;
    std::wstring m_title;
    std::wstring m_cancelText;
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
    return new Win32DownloadProgress(title, cancelText, parent);
}

} // namespace bineasytier::platform

#include "DownloadProgress_win.moc"
