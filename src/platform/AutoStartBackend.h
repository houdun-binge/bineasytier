/**
 * @file AutoStartBackend.h
 * @brief 开机自启动的平台后端接口
 *
 * 「何时开启/关闭自启动」是业务决策，「怎么落地」随平台而变。本接口把后者
 * 抽成独立实现单元，由构建系统按目标平台只编译一份，调用方不再需要 #if 分支。
 *
 * 约定：所有方法都不得抛出异常；失败原因通过 AutoStartOutcome::detail 回传，
 * 由门面统一写日志，避免每个实现各自决定日志粒度。
 */
#pragma once

#include <QString>

#include <memory>

namespace bineasytier::platform {

/// 一次自启动写入/擦除的结果
struct AutoStartOutcome {
    bool ok = false;
    QString detail; ///< 失败原因；成功时为空
};

/** @brief 自启动条目的落地后端 */
class AutoStartBackend {
public:
    virtual ~AutoStartBackend() = default;

    /// 条目形态描述，例如「注册表 Run 项」/「XDG Autostart 条目」
    virtual QString artifactKind() const = 0;
    /// 条目落地位置，用于日志与排障；平台无法给出具体位置时返回空
    virtual QString artifactLocation() const = 0;

    /// 查询当前是否已启用自启动
    virtual bool isEnabled() const = 0;
    /// 写入或擦除自启动条目
    virtual AutoStartOutcome apply(bool enabled) = 0;
};

/**
 * @brief 按目标平台创建自启动后端
 * @return 后端实例；当前平台不支持自启动时返回 nullptr
 */
std::unique_ptr<AutoStartBackend> createAutoStartBackend();

#if defined(Q_OS_LINUX)
/**
 * @brief 测试专用：覆盖 XDG Autostart 条目路径
 * @param path 为空表示恢复默认的 ~/.config/autostart 路径
 *
 * 生产代码不应调用；测试需要把条目写进临时目录以避免污染真实用户配置。
 */
void setAutostartEntryPathForTesting(const QString &path);
#endif

} // namespace bineasytier::platform
