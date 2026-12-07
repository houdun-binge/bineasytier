/**
 * @file ItemListModel.h
 * @brief 只读列表模型的通用骨架
 *
 * 运行状态页与日志页的列表模型都要做同样的几件事：整表替换、数据未变则完全不通知、
 * 数量变化时发 countChanged。把这些搬进模板基类后，派生类只剩 data() 与
 * roleNames() 两个纯映射函数；需要逐行增删改的模型（如收藏节点）还可以用
 * prependItem / removeRowAt / mutateRow 拿到增量语义，不必退回整表 reset。
 *
 * 注意：模板类不能声明 Q_OBJECT，信号仍由派生类自己声明；基类通过
 * itemsReplaced() 把「该发信号了」的时机回调给派生类。
 */
#pragma once

#include <QAbstractListModel>
#include <QList>

#include <utility>

namespace bineasytier::runtime {

template <typename Item>
class ItemListModel : public QAbstractListModel {
public:
    explicit ItemListModel(QObject *parent = nullptr)
        : QAbstractListModel(parent)
    {
    }

    int rowCount(const QModelIndex &parent = QModelIndex()) const override
    {
        return parent.isValid() ? 0 : m_items.size();
    }

    /// 当前行数，供 QML 的 count 属性直接读取
    int count() const { return m_items.size(); }

protected:
    const QList<Item> &items() const { return m_items; }

    /**
     * @brief 整表替换
     *
     * 元素级比较相同则直接返回：运行状态页每次心跳都会重新注入一次数据，
     * 无变化还重置模型会让 QML 反复销毁重建委托，白白制造分配压力。
     */
    void replaceAll(QList<Item> items)
    {
        if (m_items == items)
            return;

        const int previousCount = m_items.size();
        beginResetModel();
        m_items = std::move(items);
        endResetModel();
        itemsReplaced(previousCount);
    }

    /// 数据确实变了：派生类在此按需发射自己的变更信号
    virtual void itemsReplaced(int previousCount) = 0;

    /**
     * @brief 在头部插入一项（新增数据通常最新在前）
     *
     * 走增量插入而不是整表 reset：QML 的 ListView 不会因此重建所有委托、
     * 也不会丢失滚动位置。
     */
    void prependItem(Item item)
    {
        const int previousCount = m_items.size();
        beginInsertRows(QModelIndex(), 0, 0);
        m_items.prepend(std::move(item));
        endInsertRows();
        itemsReplaced(previousCount);
    }

    /// 删除指定行；行号越界返回 false（数据来自数据库，越界即视为已不同步）
    bool removeRowAt(int row)
    {
        if (row < 0 || row >= m_items.size())
            return false;
        const int previousCount = m_items.size();
        beginRemoveRows(QModelIndex(), row, row);
        m_items.removeAt(row);
        endRemoveRows();
        itemsReplaced(previousCount);
        return true;
    }

    /**
     * @brief 就地改写一行：改在副本上，确有变化才写回并发 dataChanged
     *
     * 逐字段手写 beginResetModel 既丢滚动位置，也会「没变也通知」；
     * 交给这里后，调用方只描述「新值长什么样」。
     *
     * @param row 行号
     * @param mutate 接收可写引用、就地赋新值的可调用对象
     * @return 行号有效且内容确有变化时返回 true
     */
    template <typename Mutator>
    bool mutateRow(int row, Mutator mutate)
    {
        if (row < 0 || row >= m_items.size())
            return false;

        Item next = m_items.at(row);
        mutate(next);
        if (next == m_items.at(row))
            return false;

        m_items[row] = std::move(next);
        const QModelIndex changed = index(row);
        emit dataChanged(changed, changed);
        return true;
    }

private:
    QList<Item> m_items;
};

} // namespace bineasytier::runtime
