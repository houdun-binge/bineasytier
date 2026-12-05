/**
 * @file DataWiper.h
 * @brief 「清空全部数据」的逐项清库执行器（无 QObject 依赖，可独立测试）。
 *
 * 只负责"把每一项清掉并收集失败项"，不清为什么要清、清完做什么——
 * 那是 DangerousOperationService 的编排职责。
 */
#pragma once

#include <QString>
#include <QStringList>

class FavoriteNodeRepository;
class LogRepository;
class NetworkConfigRepository;
class SettingsStore;

class DataWiper {
public:
    /// 依赖项均可为空：空项按失败记录，让清单完整暴露缺口
    DataWiper(NetworkConfigRepository *configRepository,
              FavoriteNodeRepository *favoriteRepository,
              LogRepository *logRepository,
              SettingsStore *store);

    /**
     * @brief 逐项清空：配置表 → 收藏表 → 日志表 → 设置文件 → 开机自启动。
     * @return 失败项的中文名清单（如「配置表、日志表」），全成功返回空。
     */
    QStringList wipeAll();

private:
    NetworkConfigRepository *m_configRepository = nullptr;
    FavoriteNodeRepository *m_favoriteRepository = nullptr;
    LogRepository *m_logRepository = nullptr;
    SettingsStore *m_store = nullptr;
};
