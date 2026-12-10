/** @file LegacyBrandDataMigrator.h @brief 旧品牌客户端应用数据的一次性迁移 */
#pragma once

#include <QString>

namespace bineasytier::settings {

/// 一次迁移的结果。error 非空表示复制失败（下次启动会重试）。
struct LegacyMigrationResult {
    bool ran = false;      ///< 是否真的复制了文件
    int copiedFiles = 0;   ///< 复制成功的文件数
    QString sourceDir;     ///< 命中的旧数据目录
    QString error;         ///< 失败原因，空表示成功
};

/**
 * @brief 按默认路径执行旧品牌数据迁移（进程启动时调用一次）。
 *
 * 旧版客户端把数据库与设置放在独立的旧品牌目录；新版改用
 * AppConfigLocation。这里只做「目标不存在才复制」的加法迁移，
 * 从不覆盖已有新版数据，复制成功后写标记避免重复扫描。
 */
LegacyMigrationResult migrateLegacyBrandData();

/**
 * @brief 可测试版本：从指定的旧数据目录迁移到指定目标目录。
 * @param legacyRoot 旧产品数据目录（如 .../<旧品牌>/<旧产品名>）
 * @param targetDir  新版 AppConfigLocation 目录
 */
LegacyMigrationResult migrateLegacyBrandDataFrom(const QString &legacyRoot,
                                                const QString &targetDir);

} // namespace bineasytier::settings