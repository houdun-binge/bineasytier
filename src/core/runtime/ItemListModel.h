/**
 * @file ItemListModel.h
 * @brief 只读列表模型的通用骨架
 *
 * 运行状态页的几个列表模型都要做同样的三件事：整表替换、数据未变则完全不通知、
 * 数量变化时发 countChanged。把这些搬进模板基类后，派生类只剩 data() 与
 * roleNames() 两个纯映射函数。
 *
 * 注意：模板类不能声明 Q_OBJECT，信号仍由派生类自己声明；基类通过
 * itemsReplaced() 把「该发信号了」的时机回调给派生类。
 */
#pragma once

#include <QAbstractListModel>
#include <QList>

#include <utility>

namespace binet::runtime {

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

private:
    QList<Item> m_items;
};

} // namespace binet::runtime
