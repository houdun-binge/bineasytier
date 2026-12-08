/**
 * @file SettingsViewModel.h
 * @brief 全局应用设置 ViewModel
 *
 * 三类状态各有各的权威源，不要混：
 * - autoStart：系统实际自启动状态（Windows 注册表 / Linux XDG Autostart），
 *   只经 AutoStartHelper 读写，不落 JSON
 * - autoReconnect：daemon 端状态，经注入的 DaemonApi 以 RPC 读写
 * - 其余偏好：本地 settings3.json，经 SettingsStore 读写
 *
 * 本地偏好直接以 SettingsStore::Settings 作为存储，不再逐字段镜像一份成员，
 * 因此「读设置 / 写设置」两处也不需要各自列一遍字段清单。
 *
 * 作为 QML 单例注入，所有权归属于 QQmlApplicationEngine。DaemonApi /
 * UpdateCheckService 由 AppServices 创建并注入（非所有权）。
 */
#pragma once
#include "core/settings/SettingsStore.h"

#include <QFuture>
#include <QJsonObject>
#include <QObject>
#include <QString>

#include <optional>

class DaemonApi;
class UpdateCheckService;

/**
 * @brief 应用设置数据模型与持久化管理器
 */
class SettingsViewModel : public QObject {
    Q_OBJECT

    /// 开机自启开关（true=开启，false=关闭），只读属性，通过 setAutoStart() 方法修改
    Q_PROPERTY(bool autoStart READ autoStart NOTIFY autoStartChanged FINAL)

    /// 自动回连开关（true=开启，false=关闭），只读属性，通过 setAutoReconnectEnabled() 方法修改
    Q_PROPERTY(bool autoReconnect READ autoReconnect NOTIFY autoReconnectChanged FINAL)

    /// 自动回连请求是否进行中，QML 用于禁用开关
    Q_PROPERTY(bool autoReconnectBusy READ autoReconnectBusy NOTIFY autoReconnectBusyChanged FINAL)

    /// 启动后自动检查更新开关
    Q_PROPERTY(bool autoCheckUpdates READ autoCheckUpdates WRITE setAutoCheckUpdates NOTIFY autoCheckUpdatesChanged FINAL)

    /// 更新检查请求是否进行中，QML 用于禁用按钮
    Q_PROPERTY(bool updateCheckBusy READ updateCheckBusy NOTIFY updateCheckBusyChanged FINAL)

    /// 退出前端程序前是否显示提示弹窗（true=显示，false=不再提示）
    Q_PROPERTY(bool showExitPrompt READ showExitPrompt WRITE setShowExitPrompt NOTIFY showExitPromptChanged FINAL)

    /// 隐藏服务节点开关（true=运行状态页不显示公共服务器节点）
    Q_PROPERTY(bool hideServerNodes READ hideServerNodes WRITE setHideServerNodes NOTIFY hideServerNodesChanged FINAL)

    Q_PROPERTY(int logLevel READ logLevel WRITE setLogLevel NOTIFY logLevelChanged FINAL)
    Q_PROPERTY(int maxLogEntries READ maxLogEntries WRITE setMaxLogEntries NOTIFY maxLogEntriesChanged FINAL)

    /// 界面主题模式（auto=跟随系统 / light=亮色 / dark=暗色），由侧边栏切换按钮读写
    Q_PROPERTY(QString themeMode READ themeMode WRITE setThemeMode NOTIFY themeModeChanged FINAL)

    /// 界面材质（glass=柔光玻璃（默认）/ frost=清透磨砂 / classic=简洁实底），由侧边栏材质行读写
    Q_PROPERTY(QString uiMaterial READ uiMaterial WRITE setUiMaterial NOTIFY uiMaterialChanged FINAL)

    /// 界面语言（system=跟随系统 / zh_CN=简体 / zh_TW=繁體 / en=English），由侧边栏语言菜单读写
    Q_PROPERTY(QString language READ language WRITE setLanguage NOTIFY languageChanged FINAL)

    Q_PROPERTY(QString frontendVersion READ frontendVersion CONSTANT FINAL)
    Q_PROPERTY(QString easyTierVersion READ easyTierVersion CONSTANT FINAL)

    /// 后端守护进程版本（运行时跑 `bineasytier-daemon --version` 读到的值；空串=未安装或探测失败）
    Q_PROPERTY(QString daemonVersion READ daemonVersion NOTIFY daemonVersionChanged FINAL)
    /// 后端实际链接的 EasyTier 内核版本；探测失败时回落到编译期常量，因此恒非空
    Q_PROPERTY(QString daemonKernelVersion READ daemonKernelVersion NOTIFY daemonVersionChanged FINAL)

public:
    /**
     * @brief 构造设置 ViewModel
     * @param daemonApi daemon API（非所有权，可为空）
     * @param updateCheckService 版本更新检查服务（非所有权，可为空）
     * @param settingsFilePath 设置文件路径（空串使用默认 AppConfigLocation/settings3.json；测试注入临时路径用）
     * @param parent 父对象
     */
    explicit SettingsViewModel(DaemonApi *daemonApi = nullptr,
                               UpdateCheckService *updateCheckService = nullptr,
                               const QString &settingsFilePath = QString(),
                               QObject *parent = nullptr);

    bool autoStart() const;

    bool autoReconnect() const;
    bool autoReconnectBusy() const;

    bool autoCheckUpdates() const;
    void setAutoCheckUpdates(bool value);
    bool updateCheckBusy() const;

    bool hideServerNodes() const;
    void setHideServerNodes(bool value);

    bool showExitPrompt() const;
    void setShowExitPrompt(bool value);

    /**
     * @brief 从 settings3.json 加载本地设置到内存
     *
     * 文件不存在时不报错，缺失字段以当前内存值为默认。加载后广播全部设置项。
     */
    Q_INVOKABLE void load();

    /**
     * @brief 将当前内存中的本地设置持久化到 settings3.json
     *
     * 自动创建父目录（若不存在），以紧凑 JSON 格式原子写入。
     */
    Q_INVOKABLE void save();

    /**
     * @brief 从后端查询当前自动回连状态
     *
     * 通过 DaemonApi 发出 get_auto_reconnect 请求，成功后以 daemon 返回值为准
     * 更新 autoReconnect。请求期间 autoReconnectBusy 为 true。
     */
    Q_INVOKABLE void refreshAutoReconnect();

    /**
     * @brief 探测后端守护进程版本（首次进入设置页时调用一次，结果缓存）
     *
     * 版本来自 `bineasytier-daemon --version` 的实际输出，而不是编译期常量：
     * 用户可能只更新了客户端、装的是旧服务，这时两个版本号会不一致，
     * 显示真实值才能解释「为什么客户端有某个功能、后端却没有」。
     */
    Q_INVOKABLE void refreshDaemonVersion();

    /**
     * @brief 向后端设置自动回连开关
     *
     * 通过 DaemonApi 发出 set_auto_reconnect 请求，成功后以 daemon 返回的实际
     * 状态为准；失败则回滚到调用前的值并发出 autoReconnectOperationFailed。
     *
     * @param enabled true 为启用，false 为禁用
     */
    Q_INVOKABLE void setAutoReconnectEnabled(bool enabled);

    /**
     * @brief 设置或取消开机自启动
     *
     * 以系统实际自启动状态为唯一权威源：
     *   1. 操作前查询系统状态，若已处于目标状态则直接返回 true
     *   2. 调用 AutoStartHelper 系统级接口
     *   3. 操作后再查询系统状态，若实际状态发生改变则发射 autoStartChanged
     *   4. 若操作失败或系统最终未达到目标状态，输出警告日志并返回 false
     *
     * @param enabled true 为开启，false 为取消
     * @return 是否成功且系统最终达到目标状态
     */
    Q_INVOKABLE bool setAutoStart(bool enabled);

    /// 重新发射 autoStartChanged，使 QML 重读系统真实状态
    /// （用户可能在应用外修改了注册表或 autostart 文件）
    Q_INVOKABLE void refreshAutoStart();

    Q_INVOKABLE void checkForUpdates();
    void checkForUpdatesOnStartup();

    int logLevel() const;
    void setLogLevel(int value);
    int maxLogEntries() const;
    void setMaxLogEntries(int value);
    QString themeMode() const;
    void setThemeMode(const QString &value);
    QString uiMaterial() const;
    void setUiMaterial(const QString &value);
    QString language() const;
    void setLanguage(const QString &value);
    QString frontendVersion() const;
    QString easyTierVersion() const;
    QString daemonVersion() const;
    QString daemonKernelVersion() const;

signals:
    void daemonVersionChanged();
    void autoStartChanged();
    void autoReconnectChanged();
    void autoReconnectBusyChanged();
    void autoReconnectOperationFailed(const QString &message);
    void autoCheckUpdatesChanged();
    void updateCheckBusyChanged();
    void hideServerNodesChanged();
    void showExitPromptChanged();
    void logLevelChanged();
    void maxLogEntriesChanged();
    void themeModeChanged();
    void uiMaterialChanged();
    void languageChanged();

private:
    /**
     * @brief 写入一个本地设置项：值变了才落盘并发信号
     *
     * 本地设置体积很小，改一次写一次；不做防抖是因为这里没有「连续输入」的场景，
     * 每个改动都来自一次明确的用户操作。
     */
    template <typename T>
    void updateField(T &field, const T &value, void (SettingsViewModel::*notify)());

    /**
     * @brief 广播全部本地设置项
     *
     * 遍历自身属性表触发 NOTIFY，无需再维护一份「load 后要发哪些信号」的清单——
     * 新增设置项只补 Q_PROPERTY 即可。RPC 会话状态（自动回连、忙标记）由各自
     * 的流程驱动，不在此广播范围内。
     */
    void emitAllChanged();

    /// 触发一次版本更新检查（手动/启动共用）
    void checkForUpdatesInternal(bool manual);

    /**
     * @brief 发起一次自动回连 RPC，并按结果收敛本地开关与忙状态
     *
     * @param future RPC 的异步结果
     * @param action 动作名（拼进日志与失败提示，如"设置自动回连"）
     * @param rollbackTo 失败时回滚到的值；查询类操作传 nullopt（只记日志，不打扰界面）
     */
    void awaitAutoReconnect(const QFuture<QJsonObject> &future, const QString &action,
                            std::optional<bool> rollbackTo);

    /// 采纳 daemon 返回的开关状态（变了才发信号）
    void adoptAutoReconnect(bool enabled);

    void setAutoReconnectBusy(bool busy);
    void setUpdateCheckBusy(bool busy);

    DaemonApi *m_daemonApi = nullptr;                   ///< daemon API（非所有权）
    UpdateCheckService *m_updateCheckService = nullptr;  ///< 版本更新检查服务（非所有权）
    SettingsStore m_store;                              ///< settings3.json 读写
    SettingsStore::Settings m_settings;                 ///< 本地设置的唯一存储
    bool m_autoReconnect = false;                       ///< 自动回连开关（daemon 权威）
    bool m_autoReconnectBusy = false;                   ///< 自动回连请求进行中
    bool m_updateCheckBusy = false;                     ///< 更新检查进行中
    QString m_daemonVersion;                            ///< 后端版本（--version 探测结果）
    QString m_daemonKernelVersion;                      ///< 后端链接的内核版本（同上，含 EasyTier FFI 版本）
    bool m_daemonVersionProbed = false;                 ///< 是否已探测过（避免每次进页面都起进程）
};
