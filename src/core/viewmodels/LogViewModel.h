/**
 * @file LogViewModel.h
 * @brief 系统日志列表 ViewModel
 *
 * 展示系统日志条目（时间戳、级别、消息、上下文），作为 QML ListView 的数据源。
 * 数据来自 LogRepository（SQLite）；「整表替换 + 数据未变不通知 + countChanged」
 * 三件事由 bineasytier::runtime::ItemListModel 承担，本类只写字段映射。
 */
#pragma once
#include <QAbstractListModel>

#include "core/runtime/ItemListModel.h"
#include "sqlite_repository/LogEntry.h"

class LogRepository;

/**
 * @brief 系统日志列表 ViewModel，从 LogRepository 加载日志并暴露给 QML 视图
 */
class LogViewModel : public bineasytier::runtime::ItemListModel<LogEntry> {
    Q_OBJECT
    /// 当前日志条目数量（继承自 ItemListModel 的 count()）
    Q_PROPERTY(int count READ count NOTIFY countChanged FINAL)

public:
    /// QML 可访问的数据角色枚举
    enum Roles {
        TimestampRole = Qt::UserRole + 1, ///< 时间戳（格式化的日期时间字符串）
        LevelRole,                         ///< 日志级别（"info" / "warning" / "error"）
        MessageRole,                       ///< 日志消息正文（含上下文前缀）
        ContextRole                        ///< 日志上下文标识
    };

    /// 内存中默认保留的日志条数上限（装配时按设置项覆盖）
    static constexpr int kDefaultMaxEntries = 1000;

    /**
     * @brief 构造日志 ViewModel
     * @param repo 日志持久化仓库（非所有权，生命周期由外部管理）
     * @param parent 父 QObject
     */
    explicit LogViewModel(LogRepository *repo, QObject *parent = nullptr);

    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    /// 从仓库加载最近日志（条数上限由 maxEntries() 决定）
    Q_INVOKABLE void loadLogs();
    /// 清空所有日志
    Q_INVOKABLE bool clearLogs();

    /**
     * @brief 设置内存中保留的日志条数上限
     * @param maxEntries 最大条数，小于 1 时按 1 处理
     *
     * 与设置页的"最大日志保存条数"保持一致：内存里只保留展示所需的条数，
     * 避免用户把上限调小后仍常驻远超展示需要的日志对象。
     * 上限真正变化时会立即重新加载一次。
     */
    void setMaxEntries(int maxEntries);

    /// 获取当前内存日志条数上限
    int maxEntries() const;

signals:
    /// 日志数量变化时发射
    void countChanged();

private:
    /// 数据整表替换后回调：只有条数变化才通知（内容变化由模型 reset 覆盖）
    void itemsReplaced(int previousCount) override;

    LogRepository *m_repo = nullptr;              ///< 日志仓库（非所有权）
    int m_maxEntries = kDefaultMaxEntries;        ///< 内存日志条数上限
};
