/**
 * @file ClipboardConfigWatcher.h
 * @brief 剪贴板配置分享链接检测
 *
 * 在「用户主动回到应用」的时机读取系统剪贴板：内容是有效的 `bin://` 分享链接
 * 且从未被处理过时，发 configDetected 让 QML 弹窗询问是否导入。确认后复用既有
 * 导入流程落库（daemon 先校验再写库），可选连带启动新实例。
 *
 * 触发时机只有四个，不在后台反复打扰：
 *   1. 界面就绪后检查一次（main.cpp 调用 checkNow）
 *   2. 后端连上时（connectedChanged；未连接时导入必然失败，弹了也没意义）
 *   3. 主窗口从托盘重新显示（visibleChanged）
 *   4. 主窗口获得焦点（activeChanged，从聊天工具切回来的那一步）
 *
 * 「处理过」的判定：链接文本的 SHA-256 记入 QSettings。导入成功或用户明确
 * 忽略都算处理过，同一条链接不会在每次启动时反复弹窗；换了新链接才会再问。
 *
 * 防重入：弹窗未关闭期间（m_promptUrl 非空）忽略一切新的检查，
 * 避免窗口显隐/激活风暴连发多个弹窗。
 */
#pragma once

#include <QObject>
#include <QPointer>
#include <QSettings>
#include <QString>

class BackendStatusViewModel;
class ConfigListModel;
class NetworkPageViewModel;
class QWindow;

class ClipboardConfigWatcher : public QObject
{
    Q_OBJECT

public:
    /**
     * @brief 构造剪贴板配置检测器
     * @param configListModel      配置列表模型（执行导入；可为空，导入调用降级为无操作）
     * @param networkPageViewModel 网络页 ViewModel（执行导入后启动；可为空）
     * @param backendStatus        后端状态 ViewModel（未连接时不弹窗；可为空，视为就绪）
     * @param settingsFilePath     处理记录持久化路径（空串用默认 QSettings；测试注入临时 ini）
     * @param parent               父 QObject
     */
    explicit ClipboardConfigWatcher(ConfigListModel *configListModel,
                                    NetworkPageViewModel *networkPageViewModel,
                                    BackendStatusViewModel *backendStatus,
                                    const QString &settingsFilePath = QString(),
                                    QObject *parent = nullptr);

    /** @brief 绑定主窗口；显隐与激活事件作为检测触发源 */
    void setMainWindow(QWindow *window);

    /** @brief 立即检查剪贴板；所有前置条件不满足时静默返回 */
    Q_INVOKABLE void checkNow();

    /** @brief 用户选择「仅导入」：走既有导入流程，不自动启动 */
    Q_INVOKABLE void acceptImport(const QString &url);

    /** @brief 用户选择「导入并启动」：导入成功后自动启动新实例 */
    Q_INVOKABLE void acceptImportAndStart(const QString &url);

    /** @brief 用户忽略本次提示 */
    Q_INVOKABLE void declineImport(const QString &url);

signals:
    /** @brief 剪贴板中发现有效分享链接；networkName 解析失败时为空串 */
    void configDetected(const QString &url, const QString &networkName);

private:
    /// 读取剪贴板文本；测试子类覆写此缝注入文本，绕开平台剪贴板
    virtual QString clipboardText() const;

    /// 合并一次显隐/激活事件风暴后延迟检查
    void scheduleCheck();

    /// 后端未连接时导入必然失败：不弹
    bool backendReady() const;
    /// 主窗口不可见（开机自启常驻）时不弹，等下次显示
    bool windowReady() const;
    /// 导入成功后按「导入并启动」的选择启动新实例
    void handleConfigCreated(const QString &instanceName);
    /// 导入失败：撤销待启动标记，避免把后续无关的新建配置误启动
    void handleImportFailed();
    /// 把链接记为「已处理」并解除防重入标记
    void rememberHandled(const QString &url);
    /// 该链接是否已被用户处理过（导入或忽略过）
    bool wasHandled(const QString &url) const;
    /// 链接指纹：存哈希不存原文，分享链接里带着网络名与密钥
    static QString urlHash(const QString &url);

    ConfigListModel *m_configListModel = nullptr;
    NetworkPageViewModel *m_networkPageViewModel = nullptr;
    BackendStatusViewModel *m_backendStatus = nullptr;
    QPointer<QWindow> m_mainWindow;
    QSettings m_settings;
    QString m_promptUrl;              ///< 正在询问用户的链接（防重入）
    bool m_startAfterImport = false;  ///< 导入成功后是否自动启动新实例
};
