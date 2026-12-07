/**
 * @file DaemonLogModel.h
 * @brief daemon 事件日志列表模型
 *
 * 装的是**后端运行日志**（daemon / FFI 侧事件），与设置页的「应用日志」无关：
 * 前者的条数上限由 RunningStatusCache 固定，后者由设置项的保存条数决定。
 */
#pragma once

#include "core/runtime/ItemListModel.h"

#include <QList>
#include <QVariantList>

/// 一条 daemon 事件日志
struct DaemonLogItem {
    QString rawTimestamp; ///< 原始 ISO 时间戳
    QString timestamp;    ///< 展示用时间戳
    QString message;      ///< 正文

    bool operator==(const DaemonLogItem &other) const = default;
};

/** @brief daemon 事件日志列表模型 */
class DaemonLogModel : public bineasytier::runtime::ItemListModel<DaemonLogItem> {
    Q_OBJECT

    Q_PROPERTY(int count READ count NOTIFY countChanged FINAL)
    /// 全部日志的纯文本（换行分隔），用于复制与导出
    Q_PROPERTY(QString plainText READ plainText NOTIFY plainTextChanged FINAL)

public:
    /// QML 可访问的数据角色
    enum Roles {
        TimestampRole = Qt::UserRole + 1,
        RawTimestampRole,
        MessageRole,
        DisplayTextRole, ///< "[时间戳] 正文"
    };
    Q_ENUM(Roles)

    explicit DaemonLogModel(QObject *parent = nullptr);

    /// 条目列表（timestamp/message 键值对）转导出文本，每行「[时间戳] 正文」
    static QString formatEntries(const QVariantList &entries);

    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    /// 纯文本缓存：QML 每次求值绑定都会读，不能每次重拼
    QString plainText() const;

    void setItems(const QList<DaemonLogItem> &items);
    void setFromVariantList(const QVariantList &items);

signals:
    void countChanged();
    void plainTextChanged();

protected:
    void itemsReplaced(int previousCount) override;

private:
    mutable QString m_plainText;
    mutable bool m_plainTextDirty = true;
};
