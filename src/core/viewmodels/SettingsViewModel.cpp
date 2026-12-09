/**
 * @file SettingsViewModel.cpp
 * @brief SettingsViewModel 实现
 *
 * 本地设置（settings3.json）直接存在 SettingsStore::Settings 里；开机自启以系统
 * 实际状态为唯一权威源；自动回连与更新检查各自只维护「忙」标记，结果值一律
 * 以对方返回的为准。
 */
#include "SettingsViewModel.h"

#include "AppVersion.h"
#include "core/settings/UpdateCheckService.h"
#include "daemon_service/DaemonApi.h"
#include "log/LogBus.h"
#include "platform/AutoStartHelper.h"
#include "platform/DaemonRegisterHelper.h"
#include "platform/ProcessRunner.h"

#include <QFutureWatcher>
#include <QMetaMethod>
#include <QMetaProperty>
#include <QRegularExpression>
#include <QSet>

namespace {

using Self = SettingsViewModel;

/// 设置项的落盘与广播都走这一层，日志上下文统一为 Settings
constexpr const char *kLogContext = "Settings";

/// 守护进程返回的字段名
constexpr const char *kAutoReconnectField = "autoReconnect";

}  // namespace

SettingsViewModel::SettingsViewModel(DaemonApi *daemonApi,
                                     UpdateCheckService *updateCheckService,
                                     const QString &settingsFilePath,
                                     QObject *parent)
    : QObject(parent)
    , m_daemonApi(daemonApi)
    , m_updateCheckService(updateCheckService)
    , m_store(settingsFilePath.isEmpty() ? SettingsStore::defaultFilePath() : settingsFilePath)
{
    load();

    // 更新检查的任意终态都表示请求已收敛，解除忙状态
    if (m_updateCheckService) {
        connect(m_updateCheckService, &UpdateCheckService::updateCheckFailed,
                this, [this](const QString &message) {
                    bineasytier::log::warning(bineasytier::log::Channel::Settings, message, kLogContext);
                    setUpdateCheckBusy(false);
                });
        connect(m_updateCheckService, &UpdateCheckService::noUpdateAvailable,
                this, [this](const QString &message) {
                    bineasytier::log::info(bineasytier::log::Channel::Settings, message, kLogContext);
                    setUpdateCheckBusy(false);
                });
        connect(m_updateCheckService, &UpdateCheckService::updateAvailable,
                this, [this](const UpdateCheckService::UpdateInfo &) { setUpdateCheckBusy(false); });
        connect(m_updateCheckService, &UpdateCheckService::checkFinished,
                this, [this]() { setUpdateCheckBusy(false); });
    }
}

// ==================== 字段读写 ====================

template <typename T>
void SettingsViewModel::updateField(T &field, const T &value, void (SettingsViewModel::*notify)())
{
    if (field == value)
        return;
    field = value;
    (this->*notify)();
    save();
}

void SettingsViewModel::emitAllChanged()
{
    // 除 RPC 会话状态外，其余属性都来自本地设置或系统状态，整体广播一次即可
    static const QSet<QByteArray> sessionProperties = {
        QByteArrayLiteral("autoReconnect"),
        QByteArrayLiteral("autoReconnectBusy"),
        QByteArrayLiteral("updateCheckBusy"),
    };

    const QMetaObject *meta = metaObject();
    for (int i = meta->propertyOffset(); i < meta->propertyCount(); ++i) {
        const QMetaProperty property = meta->property(i);
        if (sessionProperties.contains(property.name()))
            continue;
        const QMetaMethod notify = property.notifySignal();
        if (notify.isValid())
            notify.invoke(this, Qt::DirectConnection);
    }
}

// ==================== 自启动（系统权威） ====================

bool SettingsViewModel::autoStart() const
{
    // 以系统实际状态为唯一权威源：用户可能在应用外改过注册表或 autostart 文件
    return AutoStartHelper::isAutoStartEnabled();
}

bool SettingsViewModel::setAutoStart(bool enabled)
{
    const bool before = AutoStartHelper::isAutoStartEnabled();
    if (before == enabled)
        return true;  // 已是目标状态：不产生多余的系统调用

    const bool operationOk = AutoStartHelper::setAutoStart(enabled);
    const bool after = AutoStartHelper::isAutoStartEnabled();

    if (after != before)
        emit autoStartChanged();

    const QString target = enabled ? QStringLiteral("开启") : QStringLiteral("关闭");
    if (!operationOk || after != enabled) {
        bineasytier::log::warning(bineasytier::log::Channel::Settings,
                            QStringLiteral("开机自启动状态%1失败，保持原状态").arg(target), kLogContext);
        return false;
    }

    bineasytier::log::info(bineasytier::log::Channel::Settings,
                     QStringLiteral("开机自启动已%1").arg(target), kLogContext);
    return true;
}

void SettingsViewModel::refreshAutoStart()
{
    emit autoStartChanged();
}

// ==================== 自动回连（daemon 权威） ====================

bool SettingsViewModel::autoReconnect() const
{
    return m_autoReconnect;
}

bool SettingsViewModel::autoReconnectBusy() const
{
    return m_autoReconnectBusy;
}

void SettingsViewModel::refreshAutoReconnect()
{
    if (!m_daemonApi) {
        bineasytier::log::warning(bineasytier::log::Channel::Settings,
                            QStringLiteral("DaemonApi 不可用，无法查询自动回连状态"), kLogContext);
        return;
    }
    awaitAutoReconnect(m_daemonApi->getAutoReconnect(), QStringLiteral("查询自动回连状态"), std::nullopt);
}

void SettingsViewModel::setAutoReconnectEnabled(bool enabled)
{
    if (!m_daemonApi) {
        bineasytier::log::warning(bineasytier::log::Channel::Settings,
                            QStringLiteral("DaemonApi 不可用，无法设置自动回连"), kLogContext);
        emit autoReconnectOperationFailed(QStringLiteral("后端未连接，无法设置自动回连"));
        return;
    }
    // 失败时回滚到调用前的值：界面上的开关不能停留在「看起来开了其实没开」
    awaitAutoReconnect(m_daemonApi->setAutoReconnect(enabled), QStringLiteral("设置自动回连"),
                       m_autoReconnect);
}

void SettingsViewModel::awaitAutoReconnect(const QFuture<QJsonObject> &future, const QString &action,
                                           std::optional<bool> rollbackTo)
{
    setAutoReconnectBusy(true);

    auto *watcher = new QFutureWatcher<QJsonObject>(this);
    connect(watcher, &QFutureWatcher<QJsonObject>::finished, this,
            [this, watcher, action, rollbackTo]() {
                setAutoReconnectBusy(false);
                try {
                    const QJsonObject result = watcher->result();
                    adoptAutoReconnect(result.value(QLatin1String(kAutoReconnectField)).toBool(false));
                } catch (const QException &e) {
                    const QString reason = QStringLiteral("%1失败: %2").arg(action, QString::fromUtf8(e.what()));
                    bineasytier::log::warning(bineasytier::log::Channel::Settings, reason, kLogContext);
                    if (rollbackTo.has_value()) {
                        // 只有设置类操作需要回滚并告知界面；查询失败保持原值、不打扰用户
                        adoptAutoReconnect(rollbackTo.value());
                        emit autoReconnectOperationFailed(reason);
                    }
                }
                watcher->deleteLater();
            });

    watcher->setFuture(future);
}

void SettingsViewModel::adoptAutoReconnect(bool enabled)
{
    if (m_autoReconnect == enabled)
        return;
    m_autoReconnect = enabled;
    emit autoReconnectChanged();
}

void SettingsViewModel::setAutoReconnectBusy(bool busy)
{
    if (m_autoReconnectBusy == busy)
        return;
    m_autoReconnectBusy = busy;
    emit autoReconnectBusyChanged();
}

// ==================== 本地设置 ====================

void SettingsViewModel::load()
{
    // 以当前内存值为默认：文件里缺失的字段保持原状，不会被悄悄重置成出厂值
    m_settings = SettingsStore::normalized(m_store.load(m_settings));
    emitAllChanged();
}

void SettingsViewModel::save()
{
    m_store.save(m_settings);
}

bool SettingsViewModel::autoCheckUpdates() const
{
    return m_settings.autoCheckUpdates;
}

void SettingsViewModel::setAutoCheckUpdates(bool value)
{
    updateField(m_settings.autoCheckUpdates, value, &Self::autoCheckUpdatesChanged);
}

bool SettingsViewModel::hideServerNodes() const
{
    return m_settings.hideServerNodes;
}

void SettingsViewModel::setHideServerNodes(bool value)
{
    updateField(m_settings.hideServerNodes, value, &Self::hideServerNodesChanged);
}

bool SettingsViewModel::showExitPrompt() const
{
    return m_settings.showExitPrompt;
}

void SettingsViewModel::setShowExitPrompt(bool value)
{
    updateField(m_settings.showExitPrompt, value, &Self::showExitPromptChanged);
}

int SettingsViewModel::logLevel() const
{
    return m_settings.logLevel;
}

void SettingsViewModel::setLogLevel(int value)
{
    // 0=Info 1=Warning 2=Error 3=关闭；越界值收回 Warning
    updateField(m_settings.logLevel, (value < 0 || value > 3) ? 1 : value, &Self::logLevelChanged);
}

int SettingsViewModel::maxLogEntries() const
{
    return m_settings.maxLogEntries;
}

void SettingsViewModel::setMaxLogEntries(int value)
{
    updateField(m_settings.maxLogEntries, qBound(1, value, 1000), &Self::maxLogEntriesChanged);
}

QString SettingsViewModel::themeMode() const
{
    return m_settings.themeMode;
}

void SettingsViewModel::setThemeMode(const QString &value)
{
    // 仅接受合法三态，其余值一律回退 auto
    const bool known = value == QLatin1String("light") || value == QLatin1String("dark");
    updateField(m_settings.themeMode, known ? value : QStringLiteral("auto"), &Self::themeModeChanged);
}

QString SettingsViewModel::uiMaterial() const
{
    return m_settings.uiMaterial;
}

void SettingsViewModel::setUiMaterial(const QString &value)
{
    // 仅接受合法三态，其余值一律回退 glass
    const bool known = value == QLatin1String("classic") || value == QLatin1String("frost");
    updateField(m_settings.uiMaterial, known ? value : QStringLiteral("glass"), &Self::uiMaterialChanged);
}

QString SettingsViewModel::language() const
{
    return m_settings.language;
}

void SettingsViewModel::setLanguage(const QString &value)
{
    // 仅接受合法四值，其余值一律回退 system
    const bool known = value == QLatin1String("zh_CN") || value == QLatin1String("zh_TW")
                       || value == QLatin1String("en");
    updateField(m_settings.language, known ? value : QStringLiteral("system"), &Self::languageChanged);
}

QString SettingsViewModel::frontendVersion() const
{
    return QStringLiteral(BINEASYTIER_FRONTEND_VERSION);
}

QString SettingsViewModel::easyTierVersion() const
{
    return QStringLiteral(BINEASYTIER_VERSION);
}

QString SettingsViewModel::daemonVersion() const
{
    return m_daemonVersion;
}

QString SettingsViewModel::daemonKernelVersion() const
{
    // 探测失败（后端没装、--version 输出格式变了）时仍给编译期常量：
    // 这个值代表「客户端是按哪个内核编的」，比直接显示空白有用
    return m_daemonKernelVersion.isEmpty() ? easyTierVersion() : m_daemonKernelVersion;
}

void SettingsViewModel::refreshDaemonVersion()
{
    if (m_daemonVersionProbed)
        return;
    m_daemonVersionProbed = true;

    const QString binary = DaemonRegisterHelper::daemonBinaryPath();
    if (binary.isEmpty()) {
        bineasytier::log::info(bineasytier::log::Channel::Settings,
                        QStringLiteral("未找到 bineasytier-daemon，跳过版本探测"), kLogContext);
        return;
    }

    // daemon --version 输出形如：<binary> 1.0.0 (EasyTier FFI 2.6.4)
    const bineasytier::platform::ProcessOutcome outcome =
        bineasytier::platform::runProcess(binary, {QStringLiteral("--version")}, 2000);
    if (!outcome.ok()) {
        bineasytier::log::warning(bineasytier::log::Channel::Settings,
                           QStringLiteral("bineasytier-daemon --version 执行失败：%1")
                               .arg(outcome.output.trimmed()),
                           kLogContext);
        return;
    }

    const QString output = outcome.output.trimmed();
    QString version;
    QString kernel;
    for (const QString &line : output.split(QLatin1Char('\n'))) {
        const QRegularExpressionMatch versionMatch =
            QRegularExpression(QStringLiteral(R"(^\s*\S+\s+(\d[^\s(]*))")).match(line);
        if (version.isEmpty() && versionMatch.hasMatch())
            version = versionMatch.captured(1);

        const QRegularExpressionMatch kernelMatch =
            QRegularExpression(QStringLiteral(R"(EasyTier(?:\s+FFI)?\s+([0-9][^\s)]*))")).match(line);
        if (kernel.isEmpty() && kernelMatch.hasMatch())
            kernel = kernelMatch.captured(1);
    }

    if (version.isEmpty() && kernel.isEmpty()) {
        bineasytier::log::warning(bineasytier::log::Channel::Settings,
                           QStringLiteral("无法解析 bineasytier-daemon 版本输出：%1").arg(output),
                           kLogContext);
        return;
    }

    m_daemonVersion = version;
    m_daemonKernelVersion = kernel;
    emit daemonVersionChanged();
}

// ==================== 更新检查 ====================

bool SettingsViewModel::updateCheckBusy() const
{
    return m_updateCheckBusy;
}

void SettingsViewModel::checkForUpdates()
{
    checkForUpdatesInternal(true);
}

void SettingsViewModel::checkForUpdatesOnStartup()
{
    if (!m_settings.autoCheckUpdates)
        return;
    checkForUpdatesInternal(false);
}

void SettingsViewModel::checkForUpdatesInternal(bool manual)
{
    if (!m_updateCheckService) {
        bineasytier::log::warning(bineasytier::log::Channel::Settings,
                            QStringLiteral("UpdateCheckService 不可用，无法检查更新"), kLogContext);
        return;
    }
    if (m_updateCheckBusy)
        return;  // 上一次还没收敛，重复发起只会打出两次 RPC

    setUpdateCheckBusy(true);
    m_updateCheckService->checkLatestRelease(frontendVersion(), manual);
}

void SettingsViewModel::setUpdateCheckBusy(bool busy)
{
    if (m_updateCheckBusy == busy)
        return;
    m_updateCheckBusy = busy;
    emit updateCheckBusyChanged();
}
