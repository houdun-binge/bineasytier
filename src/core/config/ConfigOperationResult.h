/**
 * @file ConfigOperationResult.h
 * @brief 配置类操作（增删改、导入导出）的统一返回值。
 *
 * 三件事必须一起回传：成败、给用户看的话、以及涉及哪个实例。
 * 只用 bool 的话，界面就得自己拼提示；只用异常的话，QML 侧无法捕获。
 */
#pragma once

#include <QString>

struct ConfigOperationResult {
    bool success = false;
    QString message;      ///< 失败原因或成功后的补充说明
    QString instanceName; ///< 涉及的实例；创建成功后即为新实例名

    /** @brief 成功。导入/导出类操作可只用 instanceName，message 留空。 */
    static ConfigOperationResult ok(const QString &instanceName = {}, const QString &message = {})
    {
        return ConfigOperationResult{true, message, instanceName};
    }

    /** @brief 失败；message 必须可直接展示。 */
    static ConfigOperationResult fail(const QString &message)
    {
        return ConfigOperationResult{false, message, {}};
    }
};
