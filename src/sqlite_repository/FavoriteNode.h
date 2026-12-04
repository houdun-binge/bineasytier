/**
 * @file FavoriteNode.h
 * @brief 收藏节点的一行记录。
 *
 * id 为 -1 表示还没入库。其余字段都是用户可见的值，不做任何校验 ——
 * 合法性由 ConfigValidator 在导入前负责，这里只负责存取。
 */
#pragma once

#include <QString>
#include <QtGlobal>

struct FavoriteNode {
    qint64 id = -1;       ///< 主键；-1 表示尚未持久化
    QString name;         ///< 显示名称
    QString uri;          ///< 节点地址，如 tcp://host:11010
    QString publicKey;    ///< 可选公钥
    qint64 createdAt = 0; ///< 收藏时间（UTC 毫秒）

    /// 逐字段相等：列表模型据此判断「重新加载出来的还是同一批数据」
    bool operator==(const FavoriteNode &) const = default;
};
