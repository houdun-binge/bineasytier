/**
 * @file FavoriteNodeJsonCodec.h
 * @brief 收藏节点列表的 JSON 读写。
 *
 * 这个格式是对外的：内置节点列表与用户导出的收藏文件用同一套字段，
 * 因此字段名不能单方面"美化"，必须与已分发的文件保持一致 ——
 * uri / display_name / publicKey 三种命名风格并存就是历史包袱，
 * 改动会让老文件导入后丢公钥。
 */
#pragma once

#include "sqlite_repository/FavoriteNode.h"

#include <QByteArray>
#include <QList>
#include <QString>
#include <QUrl>

struct FavoriteNodeJsonParseResult {
    QList<FavoriteNode> nodes; ///< 解析成功的节点
    QString error;             ///< 整体性错误；非空时 nodes 无意义
    int skippedCount = 0;      ///< 逐条跳过的数量（非对象或缺 uri）
};

class FavoriteNodeJsonCodec {
public:
    /**
     * @brief 缺 display_name 时的占位名。
     *
     * 保留历史拼写 UNKNOW：已分发的文件里用它做过回填，
     * 改成 UNKNOWN 会让导入前后名称不一致。
     */
    static QString defaultDisplayName();

    static FavoriteNodeJsonParseResult parseNodes(const QByteArray &json);
    static QByteArray toJson(const QList<FavoriteNode> &nodes);

    static FavoriteNodeJsonParseResult loadNodes(const QUrl &fileUrl);

    /** @brief 写文件；失败原因通过 error 返回（可能为空指针）。 */
    static bool saveNodes(const QUrl &fileUrl, const QList<FavoriteNode> &nodes, QString *error = nullptr);

private:
    static QString pathFromUrl(const QUrl &fileUrl);
};
