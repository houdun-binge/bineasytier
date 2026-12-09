/**
 * @file TrayIconBackend_win32.cpp
 * @brief Windows 托盘后端：Shell_NotifyIcon 直连，不依赖 Qt Widgets
 *
 * 动机：QSystemTrayIcon 属于 Qt Widgets，仅为一个托盘图标就把 7.5 MB 的
 * Qt6Widgets.dll 及其 styles 插件带进发布包。这里直接调用 shell32 的
 * Shell_NotifyIcon，行为面与原实现等价：
 *   图标切换、悬停提示、右键原生菜单、单击/双击恢复窗口、通知气泡。
 *
 * 实现要点：
 * - 需要一个真实的（隐藏的）顶层窗口接收托盘回调与 TaskbarCreated 广播；
 *   消息专用窗口（HWND_MESSAGE）收不到广播，故不用它；
 * - 采用 NOTIFYICON_VERSION_4：单击走 NIN_SELECT，右键走 WM_CONTEXTMENU，
 *   高版本不可用时回退到 3 的 WM_LBUTTONUP / WM_RBUTTONUP；
 * - 菜单用 HMENU 临时构建，TrackPopupMenu(TPM_RETURNCMD) 返回命令号，
 *   与 TrayCommand 一一对应，不引入 QMenu/QAction。
 */
#include "system_tray/TrayIconBackend.h"

#include <QCoreApplication>
#include <QIcon>
#include <QImage>
#include <QPixmap>

#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00 // NIN_SELECT / NOTIFYICON_VERSION_4 需要 Vista+
#endif
#include <windows.h>
#include <shellapi.h>

#include <cstring>
#include <cwchar>
#include <iterator>

namespace bineasytier::tray {

namespace {

constexpr UINT kTrayCallbackMessage = WM_APP + 101;
constexpr UINT kIconId = 1;
constexpr wchar_t kWindowClass[] = L"BinEasyTierTrayHost";

/// 通知级别到 NIIF_* 图标标志的映射
DWORD toBalloonFlags(TrayMessageLevel level)
{
    switch (level) {
    case TrayMessageLevel::Warning:
        return NIIF_WARNING;
    case TrayMessageLevel::Error:
        return NIIF_ERROR;
    case TrayMessageLevel::Info:
        break;
    }
    return NIIF_INFO;
}

/// QPixmap → HICON（32bpp BGRA，CreateIconIndirect 需要独立掩码位图）
HICON iconFromPixmap(const QPixmap &pixmap)
{
    if (pixmap.isNull())
        return nullptr;

    const QImage image = pixmap.toImage().convertToFormat(QImage::Format_ARGB32);
    const int width = image.width();
    const int height = image.height();
    if (width <= 0 || height <= 0)
        return nullptr;

    BITMAPV5HEADER header = {};
    header.bV5Size = sizeof(BITMAPV5HEADER);
    header.bV5Width = width;
    header.bV5Height = -height; // 负高度表示自上而下，与 QImage 行序一致
    header.bV5Planes = 1;
    header.bV5BitCount = 32;
    header.bV5Compression = BI_BITFIELDS;
    header.bV5RedMask = 0x00FF0000;
    header.bV5GreenMask = 0x0000FF00;
    header.bV5BlueMask = 0x000000FF;
    header.bV5AlphaMask = 0xFF000000;

    void *bits = nullptr;
    HDC screenDc = GetDC(nullptr);
    HBITMAP colorBitmap =
        CreateDIBSection(screenDc, reinterpret_cast<BITMAPINFO *>(&header), DIB_RGB_COLORS, &bits,
                         nullptr, 0);
    ReleaseDC(nullptr, screenDc);
    if (!colorBitmap || !bits)
        return nullptr;

    std::memcpy(bits, image.constBits(), static_cast<size_t>(width) * height * 4);

    HBITMAP maskBitmap = CreateBitmap(width, height, 1, 1, nullptr);
    ICONINFO iconInfo = {};
    iconInfo.fIcon = TRUE;
    iconInfo.hbmColor = colorBitmap;
    iconInfo.hbmMask = maskBitmap;
    HICON icon = CreateIconIndirect(&iconInfo);

    DeleteObject(colorBitmap);
    if (maskBitmap)
        DeleteObject(maskBitmap);
    return icon;
}

class Win32TrayIconBackend : public TrayIconBackend {
    Q_OBJECT

public:
    explicit Win32TrayIconBackend(QObject *parent)
        : TrayIconBackend(parent)
    {
        registerWindowClass();
        m_taskbarCreatedMessage = RegisterWindowMessageW(L"TaskbarCreated");
        HINSTANCE instance = GetModuleHandleW(nullptr);
        m_hwnd = CreateWindowExW(0, kWindowClass, L"BinEasyTier tray host", 0, 0, 0, 0, 0,
                                 nullptr, nullptr, instance, this);
    }

    ~Win32TrayIconBackend() override
    {
        removeIcon();
        if (m_icon)
            DestroyIcon(m_icon);
        if (m_hwnd)
            DestroyWindow(m_hwnd);
    }

    void setIconPath(const QString &path) override
    {
        const QPixmap pixmap = QIcon(path).pixmap(QSize(32, 32), QIcon::Normal, QIcon::Off);
        HICON icon = iconFromPixmap(pixmap);
        if (!icon)
            return;

        HICON previous = m_icon;
        m_icon = icon;
        if (m_visible)
            applyIcon();
        if (previous)
            DestroyIcon(previous);
    }

    void setToolTip(const QString &text) override
    {
        m_toolTip = text;
        if (m_visible)
            applyToolTip();
    }

    void setMenuItems(const QList<TrayMenuItem> &items) override
    {
        m_items = items;
    }

    void show() override
    {
        if (!m_hwnd || m_visible)
            return;
        m_visible = addIcon();
        if (!m_visible)
            return;

        // v4 语义更好（单击/右键分离）；系统不支持时按返回值判断，保留 v3 分支
        NOTIFYICONDATAW data = baseData();
        data.uVersion = NOTIFYICON_VERSION_4;
        m_version4 = Shell_NotifyIconW(NIM_SETVERSION, &data) != FALSE;
    }

    void hide() override
    {
        if (!m_visible)
            return;
        removeIcon();
        m_visible = false;
    }

    bool isVisible() const override
    {
        return m_visible;
    }

    void showMessage(TrayMessageLevel level, const QString &title, const QString &body,
                     int durationMs) override
    {
        if (!m_visible)
            return;

        NOTIFYICONDATAW data = baseData();
        data.uFlags = NIF_INFO;
        data.dwInfoFlags = toBalloonFlags(level);
        data.uTimeout = durationMs > 0 ? static_cast<UINT>(durationMs) : 5000u;
        copyToBuffer(data.szInfoTitle, title, std::size(data.szInfoTitle));
        copyToBuffer(data.szInfo, body, std::size(data.szInfo));
        Shell_NotifyIconW(NIM_MODIFY, &data);
    }

private:
    /// 把 QString 写入定长宽字符缓冲区（截断到容量内，必定以 NUL 收尾）
    static void copyToBuffer(wchar_t *target, const QString &source, size_t capacity)
    {
        if (capacity == 0)
            return;
        const std::wstring text = source.toStdWString();
        const size_t length = text.size() < capacity - 1 ? text.size() : capacity - 1;
        std::wmemcpy(target, text.data(), length);
        target[length] = L'\0';
    }

    static void registerWindowClass()
    {
        static bool registered = false;
        if (registered)
            return;

        WNDCLASSEXW windowClass = {};
        windowClass.cbSize = sizeof(WNDCLASSEXW);
        windowClass.lpfnWndProc = &Win32TrayIconBackend::windowProc;
        windowClass.hInstance = GetModuleHandleW(nullptr);
        windowClass.lpszClassName = kWindowClass;
        RegisterClassExW(&windowClass);
        registered = true;
    }

    NOTIFYICONDATAW baseData() const
    {
        NOTIFYICONDATAW data = {};
        data.cbSize = sizeof(NOTIFYICONDATAW);
        data.hWnd = m_hwnd;
        data.uID = kIconId;
        data.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
        data.uCallbackMessage = kTrayCallbackMessage;
        data.hIcon = m_icon;
        copyToBuffer(data.szTip, m_toolTip, std::size(data.szTip));
        return data;
    }

    bool addIcon()
    {
        NOTIFYICONDATAW data = baseData();
        if (!Shell_NotifyIconW(NIM_ADD, &data))
            return false;
        // NIM_ADD 之后补一次图标/提示，保证首次显示就带正确内容
        data.uFlags = NIF_ICON | NIF_TIP;
        Shell_NotifyIconW(NIM_MODIFY, &data);
        return true;
    }

    void applyIcon()
    {
        NOTIFYICONDATAW data = baseData();
        data.uFlags = NIF_ICON;
        Shell_NotifyIconW(NIM_MODIFY, &data);
    }

    void applyToolTip()
    {
        NOTIFYICONDATAW data = baseData();
        data.uFlags = NIF_TIP;
        Shell_NotifyIconW(NIM_MODIFY, &data);
    }

    void removeIcon()
    {
        if (!m_hwnd)
            return;
        NOTIFYICONDATAW data = {};
        data.cbSize = sizeof(NOTIFYICONDATAW);
        data.hWnd = m_hwnd;
        data.uID = kIconId;
        Shell_NotifyIconW(NIM_DELETE, &data);
    }

    /// 构建并弹出原生菜单；返回后立即销毁 HMENU（TrackPopupMenu 同步执行）
    void popupMenu()
    {
        if (!m_hwnd)
            return;

        HMENU menu = CreatePopupMenu();
        if (!menu)
            return;

        for (const TrayMenuItem &item : m_items) {
            switch (item.kind) {
            case TrayMenuItem::Kind::Separator:
                AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
                break;
            case TrayMenuItem::Kind::Info:
                AppendMenuW(menu, MF_STRING | MF_GRAYED, 0, item.text.toStdWString().c_str());
                break;
            case TrayMenuItem::Kind::Action:
                AppendMenuW(menu, MF_STRING, static_cast<UINT_PTR>(item.command),
                            item.text.toStdWString().c_str());
                break;
            }
        }

        // 弹出前必须置前台，否则点击菜单外部时菜单不会消失
        SetForegroundWindow(m_hwnd);
        POINT cursor = {};
        GetCursorPos(&cursor);
        const UINT command = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON | TPM_NONOTIFY,
                                           cursor.x, cursor.y, 0, m_hwnd, nullptr);
        DestroyMenu(menu);
        PostMessageW(m_hwnd, WM_NULL, 0, 0); // MSDN 要求的收尾，避免菜单残影

        if (command == CommandToggleWindow || command == CommandQuit)
            emit commandTriggered(static_cast<int>(command));
    }

    static LRESULT CALLBACK windowProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam)
    {
        auto *self = reinterpret_cast<Win32TrayIconBackend *>(
            GetWindowLongPtrW(hwnd, GWLP_USERDATA));
        if (message == WM_NCCREATE && !self) {
            auto *create = reinterpret_cast<CREATESTRUCTW *>(lParam);
            self = static_cast<Win32TrayIconBackend *>(create->lpCreateParams);
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        }

        if (self && message == self->m_taskbarCreatedMessage && self->m_taskbarCreatedMessage != 0) {
            // 资源管理器重启后托盘图标会丢失，收到广播即重挂
            if (self->m_visible)
                self->addIcon();
            return 0;
        }

        if (!self)
            return DefWindowProcW(hwnd, message, wParam, lParam);

        if (message == kTrayCallbackMessage) {
            const UINT notification = LOWORD(lParam);
            const UINT iconId = HIWORD(lParam);
            if (iconId != 0 && iconId != kIconId)
                return 0;

            if (self->m_version4) {
                if (notification == NIN_SELECT || notification == NIN_KEYSELECT)
                    emit self->activated();
                else if (notification == WM_CONTEXTMENU)
                    self->popupMenu();
            } else {
                if (notification == WM_LBUTTONUP || notification == WM_LBUTTONDBLCLK)
                    emit self->activated();
                else if (notification == WM_RBUTTONUP)
                    self->popupMenu();
            }
            return 0;
        }

        return DefWindowProcW(hwnd, message, wParam, lParam);
    }

    HWND m_hwnd = nullptr;
    HICON m_icon = nullptr;
    QString m_toolTip;
    QList<TrayMenuItem> m_items;
    UINT m_taskbarCreatedMessage = 0;
    bool m_visible = false;
    bool m_version4 = false;
};

} // namespace

TrayIconBackend::TrayIconBackend(QObject *parent)
    : QObject(parent)
{
}

TrayIconBackend::~TrayIconBackend() = default;

bool TrayIconBackend::isSystemTrayAvailable()
{
    // Windows 上没有「托盘区不存在」的常规情形；会话为 0 的服务进程才需要拒绝
    return GetSystemMetrics(SM_CMONITORS) > 0;
}

TrayIconBackend *TrayIconBackend::create(QObject *parent)
{
    return new Win32TrayIconBackend(parent);
}

} // namespace bineasytier::tray

#include "TrayIconBackend_win32.moc"
