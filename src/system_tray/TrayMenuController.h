/**
 * @file TrayMenuController.h
 * @brief 托盘右键菜单的内容模型与文案刷新
 *
 * 只描述菜单「有哪些项、每项写什么、点了发什么命令」，不持有任何平台菜单对象：
 * 渲染由 TrayIconBackend 负责（Windows 用 HMENU，其它平台用 QMenu）。
 * 这样业务侧与 Qt Widgets 彻底解耦。
 */
#pragma once

#include <QList>
#include <QObject>

#include "system_tray/TrayIconBackend.h"

/** @brief 托盘右键菜单控制器 */
class TrayMenuController : public QObject {
    Q_OBJECT

public:
    explicit TrayMenuController(QObject *parent = nullptr);
    ~TrayMenuController() override;

    /// 创建菜单结构；重复调用无副作用
    void build();
    /// 是否已成功 build
    bool built() const;

    /**
     * @brief 当前菜单项快照
     *
     * 每次返回新列表：信息项文案会随状态与语言变化，后端按需重建原生菜单。
     */
    QList<bineasytier::tray::TrayMenuItem> items() const;

    /// 写入三条菜单文案：后端状态 / 网络连接数 / 窗口开关项
    void setTexts(const QString &daemonStatus, const QString &networkCount,
                  const QString &windowToggle);

    /// 写入退出项文案；文案固定，但语言切换后需随 setTexts 一并重刷
    void setQuitText(const QString &quitText);

    /// 菜单是否含后端状态项（托盘不可用时为 false）
    bool hasDaemonStatusAction() const;
    /// 菜单是否含网络连接数项
    bool hasNetworkCountAction() const;

signals:
    /// 用户点击「开启/关闭程序页面」
    void toggleWindowRequested();
    /// 用户点击「退出程序」
    void quitRequested();

private:
    struct Entry {
        bineasytier::tray::TrayMenuItem::Kind kind =
            bineasytier::tray::TrayMenuItem::Kind::Info;
        QString text;
        int command = 0;
    };

    QList<Entry> m_entries;
    bool m_built = false;
};
