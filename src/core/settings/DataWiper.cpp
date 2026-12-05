#include "core/settings/DataWiper.h"

#include "core/settings/SettingsStore.h"
#include "platform/AutoStartHelper.h"
#include "sqlite_repository/FavoriteNodeRepository.h"
#include "sqlite_repository/LogRepository.h"
#include "sqlite_repository/NetworkConfigRepository.h"

DataWiper::DataWiper(NetworkConfigRepository *configRepository,
                     FavoriteNodeRepository *favoriteRepository,
                     LogRepository *logRepository,
                     SettingsStore *store)
    : m_configRepository(configRepository)
    , m_favoriteRepository(favoriteRepository)
    , m_logRepository(logRepository)
    , m_store(store)
{
}

QStringList DataWiper::wipeAll()
{
    QStringList failures;
    const auto check = [&failures](bool ok, const QString &what) {
        if (!ok) {
            failures << what;
        }
    };

    check(m_configRepository && m_configRepository->clearAll(), QStringLiteral("配置表"));
    check(m_favoriteRepository && m_favoriteRepository->clear(), QStringLiteral("收藏表"));
    check(m_logRepository && m_logRepository->clearAll(), QStringLiteral("日志表"));
    check(m_store && m_store->save(SettingsStore::Settings{}), QStringLiteral("设置文件"));
    // 数据清空后不该留下自启动项，否则下次开机还会拉起一个空配置的应用
    check(AutoStartHelper::setAutoStart(false), QStringLiteral("开机自启动"));

    return failures;
}
