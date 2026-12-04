/**
 * @file AutoStartHelper.h
 * @brief 开机自启动的对外门面
 *
 * 业务层只关心「开/关自启动成功与否」，平台差异（Windows 注册表、Linux XDG
 * Autostart）由 AutoStartBackend 的实现单元承担，本类只做结果归一与日志落地。
 *
 * 两类方法都是幂等的：重复开启不会产生多条条目，重复关闭也不会失败。
 * 启动参数固定为 --autostart，应用据此区分手动启动与系统拉起。
 */
#pragma once

#include <QString>
#include <QtGlobal>

class AutoStartHelper {
public:
    /**
     * @brief 设置或取消开机自启动
     * @param enabled true = 启用，false = 取消
     * @return 操作是否成功；失败原因已写入日志，无需调用方再拼接文案
     */
    static bool setAutoStart(bool enabled);

    /**
     * @brief 查询当前是否已启用开机自启动
     * @return 已启用返回 true；未启用或当前平台不支持均返回 false
     */
    static bool isAutoStartEnabled();

#if defined(Q_OS_LINUX)
    /**
     * @brief 测试专用：覆盖 XDG Autostart 条目路径
     * @param path 为空则恢复默认的 ~/.config/autostart 路径
     */
    static void setDesktopFilePathOverrideForTesting(const QString &path);
#endif

private:
    /// 纯静态工具类，禁止实例化
    AutoStartHelper() = delete;
};
