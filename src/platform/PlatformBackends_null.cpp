/**
 * @file PlatformBackends_null.cpp
 * @brief 非 Windows / 非 Linux 平台的空实现
 *
 * 这类平台上开机自启动与 daemon 服务化都没有落地方式，但仍需提供工厂函数的
 * 定义，让门面层返回「不支持」而不是链接失败。
 */
#include "platform/AutoStartBackend.h"
#include "platform/DaemonBackend.h"

namespace bineasytier::platform {

std::unique_ptr<AutoStartBackend> createAutoStartBackend()
{
    return nullptr;
}

std::unique_ptr<DaemonBackend> createDaemonBackend()
{
    return nullptr;
}

} // namespace bineasytier::platform
