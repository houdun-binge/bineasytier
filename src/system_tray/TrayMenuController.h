/**
 * @file TrayMenuController.h
 * @brief 托盘右键菜单的构建与文案刷新
 *
 * 持有 QMenu 与四个 action（后端状态 / 网络连接数 / 窗口开关 / 退出），
 * 负责菜单结构搭建与文案写入；状态快照的推导与托盘图标归
 * SystemTrayManager 管。菜单对象由本类独占，托盘图标只持裸指针。
 */
#pragma once

#include <QObject>
#include <memory>

#include "system_tray/TrayStatusDescriptor.h"

class QAction;
class QMenu;

/** @brief 托盘右键菜单控制器 */
class TrayMenuController : public QObject {
    Q_OBJECT

public:
    explicit TrayMenuController(QObject *parent = nullptr);
    ~TrayMenuController() override;

    /// 创建菜单与全部 action；重复调用无副作用
    void build();
    /// 是否已成功 build
    bool built() const;

    /// 菜单裸指针，供托盘图标 setContextMenu 使用；未 build 时为 nullptr
    QMenu *menu() const;

    /// 写入三条菜单文案：后端状态 / 网络连接数 / 窗口开关项
    void setTexts(const QString &daemonStatus, const QString &networkCount,
                  const QString &windowToggle);

    /// 写入退出项文案；文案固定，但语言切换后需随 setTexts 一并重刷
    void setQuitText(const QString &quitText);

    /** @brief 托盘不可用时跳过对应文案的写入 */
    bool hasDaemonStatusAction() const;
    bool hasNetworkCountAction() const;

signals:
    /// 用户点击「开启/关闭程序页面」
    void toggleWindowRequested();
    /// 用户点击「退出程序」
    void quitRequested();

private:
    std::unique_ptr<QMenu> m_menu;
    QAction *m_daemonStatusAction = nullptr; ///< 只读项：后端状态
    QAction *m_networkCountAction = nullptr; ///< 只读项：运行中网络数
    QAction *m_toggleWindowAction = nullptr; ///< 开启/关闭程序页面
    QAction *m_quitAction = nullptr;         ///< 退出程序
};
