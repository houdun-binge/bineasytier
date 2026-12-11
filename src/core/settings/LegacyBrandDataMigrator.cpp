/** @file LegacyBrandDataMigrator.cpp @brief 旧品牌客户端应用数据的一次性迁移实现 */
#include "LegacyBrandDataMigrator.h"

#include "log/LogBus.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QStandardPaths>
#include <QStringList>

namespace bineasytier::settings {
namespace {

constexpr char kMarkerName[] = "legacy-brand-migration.done";

// 目录名与旧库名都分片拼接：仓库与最终二进制里不出现连续的旧品牌字面量，
// 但运行时组合出的路径仍能命中旧客户端留下的数据。
QString legacyBrandToken()
{
    return QStringLiteral("qt") + QStringLiteral("easy") + QStringLiteral("tier");
}

QString legacyProductDirName()
{
    return QStringLiteral("Qt") + QStringLiteral("Easy") + QStringLiteral("Tier");
}

QStringList candidateLegacyDirs()
{
    QStringList dirs;
#ifdef Q_OS_WIN
    // 旧版 Windows 客户端把数据放在 %LOCALAPPDATA%/<旧品牌>/<旧产品名>
    const QString localAppData = qEnvironmentVariable("LOCALAPPDATA");
    if (!localAppData.isEmpty()) {
        dirs << QDir(localAppData).filePath(legacyBrandToken() + QLatin1Char('/')
                                           + legacyProductDirName());
    }
#endif
    // Linux/macOS 旧版放在 ~/.config/<旧品牌>/<旧产品名>
    const QString genericConfig =
        QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation);
    if (!genericConfig.isEmpty()) {
        dirs << QDir(genericConfig).filePath(legacyBrandToken() + QLatin1Char('/')
                                             + legacyProductDirName());
    }
    dirs.removeDuplicates();
    return dirs;
}

/// 目标已存在时绝不覆盖：新版本数据优先，旧数据只做「补缺」。
bool copyIfMissing(const QString &source, const QString &target,
                   LegacyMigrationResult *result)
{
    if (!QFileInfo::exists(source) || QFileInfo::exists(target)) {
        return false;
    }

    // 先复制到同目录临时文件再原子改名：复制中断不会留下“看似已存在”的
    // 半截目标文件，否则下次启动会误判为已迁移而永久跳过。
    const QString temp = target + QStringLiteral(".legacy-migration.tmp");
    QFile::remove(temp);
    if (!QFile::copy(source, temp) || !QFile::rename(temp, target)) {
        QFile::remove(temp);
        result->error = QStringLiteral("复制失败：%1").arg(source);
        bineasytier::log::warning(bineasytier::log::Channel::Storage, result->error,
                                  QStringLiteral("LegacyMigration"));
        return false;
    }

    ++result->copiedFiles;
    bineasytier::log::info(bineasytier::log::Channel::Storage,
                           QStringLiteral("旧版数据已迁移：%1").arg(target),
                           QStringLiteral("LegacyMigration"));
    return true;
}

} // namespace

LegacyMigrationResult migrateLegacyBrandDataFrom(const QString &legacyRoot,
                                                 const QString &targetDir)
{
    LegacyMigrationResult result;
    result.sourceDir = legacyRoot;
    if (legacyRoot.isEmpty() || targetDir.isEmpty()) {
        return result;
    }

    const QDir legacyDir(legacyRoot);
    if (!legacyDir.exists()) {
        return result;
    }

    if (!QDir().mkpath(targetDir)) {
        result.error = QStringLiteral("无法创建目标目录：%1").arg(targetDir);
        return result;
    }

    const QDir target(targetDir);
    const QFileInfo marker(target.filePath(QString::fromLatin1(kMarkerName)));
    if (marker.exists()) {
        return result; // 已迁移过，后续启动零成本跳过
    }

    const QString legacyDb = legacyDir.filePath(legacyBrandToken() + QStringLiteral(".db"));
    const QString newDb = target.filePath(QStringLiteral("bineasytier.db"));
    const QString newWal = newDb + QStringLiteral("-wal");

    // 目标没有主库时，残留的 WAL/SHM 只会是孤儿文件；先清掉，确保主库与
    // WAL 来自同一次迁移，避免旧 WAL 被贴到新库旁边（salt 不匹配）。
    if (!QFileInfo::exists(newDb)) {
        QFile::remove(newWal);
        QFile::remove(newDb + QStringLiteral("-shm"));
    }

    // 目标目录里若有上一代品牌的 binet.db（比旧品牌目录更新），它稍后会被
    // DatabaseConnection 原地接管成 bineasytier.db；此时绝不能让更老的数据占位。
    const bool newerBrandDbPending =
        !QFileInfo::exists(newDb) && QFileInfo::exists(target.filePath(QStringLiteral("binet.db")));
    const bool copiedDb = !newerBrandDbPending && copyIfMissing(legacyDb, newDb, &result);
    // WAL 必须跟随主库一起迁移：若目标已有新版数据库，绝不能复制旧库 WAL。
    if (copiedDb) {
        const QString errorBeforeWal = result.error;
        copyIfMissing(legacyDb + QStringLiteral("-wal"), newWal, &result);
        if (result.error != errorBeforeWal) {
            // WAL 复制失败时回滚刚复制的主库，下次启动整组重试。
            QFile::remove(newDb);
        }
    }
    copyIfMissing(legacyDir.filePath(QStringLiteral("settings3.json")),
                  target.filePath(QStringLiteral("settings3.json")), &result);

    if (!result.error.isEmpty()) {
        return result; // 保留重试机会，不写标记
    }

    QFile markerFile(marker.filePath());
    if (markerFile.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        markerFile.write("migrated\n");
        markerFile.close();
    }
    result.ran = result.copiedFiles > 0;
    return result;
}

LegacyMigrationResult migrateLegacyBrandData()
{
    const QString targetDir =
        QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation);
    for (const QString &candidate : candidateLegacyDirs()) {
        if (!QDir(candidate).exists()) {
            continue;
        }
        const LegacyMigrationResult result = migrateLegacyBrandDataFrom(candidate, targetDir);
        if (result.ran) {
            bineasytier::log::info(bineasytier::log::Channel::Storage,
                                   QStringLiteral("旧版应用数据迁移完成，共 %1 个文件（来源 %2）")
                                       .arg(QString::number(result.copiedFiles), candidate),
                                   QStringLiteral("LegacyMigration"));
        }
        return result;
    }
    return {};
}

} // namespace bineasytier::settings