/**
 * @file ClipboardConfigWatcher.cpp
 * @brief 剪贴板配置分享链接检测实现
 *
 * 校验完全复用 ConfigUrlCodec::decodeUrl：能解出 TOML 才算「正确的配置」，
 * 不自己另写一套判定，避免两处标准漂移。
 */
#include "ClipboardConfigWatcher.h"

#include "config/ConfigUrlCodec.h"
#include "core/config/ConfigOperationResult.h"
#include "core/viewmodels/ConfigListModel.h"
#include "core/viewmodels/runtime/BackendStatusViewModel.h"
#include "core/viewmodels/runtime/NetworkPageViewModel.h"
#include "log/LogBus.h"

#include <QCryptographicHash>
#include <QGuiApplication>
#include <QClipboard>
#include <QRegularExpression>
#include <QTimer>
#include <QWindow>

namespace {

/// 分享链接是短字符串：超长内容直接跳过，避免对大段剪贴板文本做无谓解码
constexpr int kMaxClipboardChars = 8192;

/// 「已处理」指纹的保留上限：滚动淘汰，防止 QSettings 无限增长
constexpr int kMaxHandledHashes = 64;

/// 窗口显隐/激活连发多个事件时的合并等待
constexpr int kCheckDelayMs = 250;

/**
 * @brief 快速预筛：剪贴板文本里连 "bin://" 都没有就别去解码了。
 *
 * 只做廉价的包含判断；真正的校验（前缀/引号剥离/Base64/JSON/版本）交给
 * ConfigUrlCodec::decodeUrl，它对粘贴噪声的容错已经过单测覆盖。
 */
bool looksLikeShareLink(const QString &text)
{
    return text.contains(QStringLiteral("bin://"), Qt::CaseInsensitive)
           || text.contains(QStringLiteral("bineasytier://"), Qt::CaseInsensitive);
}

/** @brief 从解码出的 TOML 里抠网络名，弹窗里给用户看一眼导入的是什么 */
QString extractNetworkName(const QString &toml)
{
    static const QRegularExpression pattern(
        QStringLiteral("network_name\\s*=\\s*\"([^\"]*)\""));
    const QRegularExpressionMatch match = pattern.match(toml);
    return match.hasMatch() ? match.captured(1) : QString();
}

}  // namespace

ClipboardConfigWatcher::ClipboardConfigWatcher(ConfigListModel *configListModel,
                                               NetworkPageViewModel *networkPageViewModel,
                                               BackendStatusViewModel *backendStatus,
                                               const QString &settingsFilePath,
                                               QObject *parent)
    : QObject(parent)
    , m_configListModel(configListModel)
    , m_networkPageViewModel(networkPageViewModel)
    , m_backendStatus(backendStatus)
    , m_settings(settingsFilePath.isEmpty()
                     ? QSettings()
                     : QSettings(settingsFilePath, QSettings::IniFormat))
{
    // 后端连上才可能导入成功：连接状态翻转时再检查一次。
    // 常见时序是窗口先显示、daemon 后连上——没有这条线启动期会漏弹。
    if (m_backendStatus) {
        connect(m_backendStatus, &BackendStatusViewModel::connectedChanged,
                this, [this]() { scheduleCheck(); });
    }

    // 「导入并启动」的接力：导入流程自己不知道启动意图，这里按标记补一脚
    if (m_configListModel) {
        connect(m_configListModel, &ConfigListModel::configCreated,
                this, &ClipboardConfigWatcher::handleConfigCreated);
        connect(m_configListModel, &ConfigListModel::importFailed,
                this, &ClipboardConfigWatcher::handleImportFailed);
    }
}

void ClipboardConfigWatcher::setMainWindow(QWindow *window)
{
    if (m_mainWindow == window) {
        return;
    }
    m_mainWindow = window;

    if (window) {
        // 从托盘重新显示 / 从其他应用切回，都是「用户想用配置」的时机
        connect(window, &QWindow::visibleChanged, this, [this](bool visible) {
            if (visible) {
                scheduleCheck();
            }
        });
        connect(window, &QWindow::activeChanged, this, [this]() { scheduleCheck(); });
    }
}

void ClipboardConfigWatcher::checkNow()
{
    // 弹窗未关闭：防重入，不叠加第二个询问
    if (!m_promptUrl.isEmpty()) {
        return;
    }
    // 导入要过 daemon 校验：后端没连上时弹了也导不进去
    if (!backendReady()) {
        return;
    }
    // 开机自启常驻托盘时窗口不可见：等用户真正打开窗口再问
    if (!windowReady()) {
        return;
    }

    const QString raw = clipboardText().trimmed();
    if (raw.isEmpty() || raw.size() > kMaxClipboardChars) {
        return;
    }
    if (!looksLikeShareLink(raw)) {
        return;
    }

    // 真正的判据：能完整解出 TOML 才是有效配置链接
    const ConfigTextResult decoded = ConfigUrlCodec::decodeUrl(raw);
    if (!decoded.success) {
        return;
    }

    if (wasHandled(raw)) {
        return;
    }

    m_promptUrl = raw;
    emit configDetected(raw, extractNetworkName(decoded.value));
}

QString ClipboardConfigWatcher::clipboardText() const
{
    return QGuiApplication::clipboard()->text();
}

bool ClipboardConfigWatcher::backendReady() const
{
    return !m_backendStatus || m_backendStatus->connected();
}

bool ClipboardConfigWatcher::windowReady() const
{
    return !m_mainWindow || m_mainWindow->isVisible();
}

void ClipboardConfigWatcher::acceptImport(const QString &url)
{
    if (m_promptUrl == url) {
        m_promptUrl.clear();
    }
    rememberHandled(url);

    if (!m_configListModel) {
        bineasytier::log::warning(bineasytier::log::Channel::Config,
                                  QStringLiteral("剪贴板导入确认时配置服务不可用"),
                                  QStringLiteral("ClipboardConfigWatcher"));
        return;
    }
    m_configListModel->importConfigUrl(url);
}

void ClipboardConfigWatcher::acceptImportAndStart(const QString &url)
{
    // 先立标记再导入：configCreated 到达时才知道该不该补启动
    m_startAfterImport = true;
    acceptImport(url);
}

void ClipboardConfigWatcher::declineImport(const QString &url)
{
    if (m_promptUrl == url) {
        m_promptUrl.clear();
    }
    rememberHandled(url);
}

void ClipboardConfigWatcher::handleConfigCreated(const QString &instanceName)
{
    if (!m_startAfterImport) {
        return;
    }
    m_startAfterImport = false;

    if (m_networkPageViewModel) {
        // startConfig 内部会先选中再启动，导入后的实例直接进入运行态
        m_networkPageViewModel->startConfig(instanceName);
    }
}

void ClipboardConfigWatcher::handleImportFailed()
{
    // 导入失败就别启动了：留着标记会把下一个无关的新建配置误启动
    m_startAfterImport = false;
}

void ClipboardConfigWatcher::rememberHandled(const QString &url)
{
    const QString hash = urlHash(url);
    QStringList hashes = m_settings.value(QStringLiteral("clipboard/handledUrlHashes"))
                             .toStringList();
    if (!hashes.contains(hash)) {
        hashes.append(hash);
    }
    while (hashes.size() > kMaxHandledHashes) {
        hashes.removeFirst();
    }
    m_settings.setValue(QStringLiteral("clipboard/handledUrlHashes"), hashes);
}

bool ClipboardConfigWatcher::wasHandled(const QString &url) const
{
    const QStringList hashes =
        m_settings.value(QStringLiteral("clipboard/handledUrlHashes")).toStringList();
    return hashes.contains(urlHash(url));
}

QString ClipboardConfigWatcher::urlHash(const QString &url)
{
    return QString::fromLatin1(
        QCryptographicHash::hash(url.toUtf8(), QCryptographicHash::Sha256).toHex());
}

void ClipboardConfigWatcher::scheduleCheck()
{
    // 合并一次显隐/激活风暴后再查，也留出窗口完成摆位的时间
    QTimer::singleShot(kCheckDelayMs, this, &ClipboardConfigWatcher::checkNow);
}
