/**
 * @file TrayMessageBus.cpp
 * @brief 托盘通知的全局总线实现
 */
#include "system_tray/TrayMessageBus.h"

#include <algorithm>
#include <mutex>
#include <shared_mutex>
#include <vector>

namespace bineasytier::tray {
namespace {

/// 订阅表；以函数内静态对象持有，规避静态初始化顺序问题
struct Registry {
    mutable std::shared_mutex mutex;
    std::vector<Tap *> taps;
};

Registry &registry()
{
    static Registry instance;
    return instance;
}

/// 锁内拷贝订阅者列表，供锁外回调使用
std::vector<Tap *> snapshotTaps()
{
    const Registry &r = registry();
    const std::shared_lock<std::shared_mutex> lock(r.mutex);
    return r.taps;
}

} // namespace

void attach(Tap *tap)
{
    if (!tap)
        return;

    Registry &r = registry();
    const std::unique_lock<std::shared_mutex> lock(r.mutex);
    if (std::find(r.taps.cbegin(), r.taps.cend(), tap) == r.taps.cend())
        r.taps.push_back(tap);
}

void detach(Tap *tap)
{
    Registry &r = registry();
    const std::unique_lock<std::shared_mutex> lock(r.mutex);
    r.taps.erase(std::remove(r.taps.begin(), r.taps.end(), tap), r.taps.end());
}

void clearTaps()
{
    Registry &r = registry();
    const std::unique_lock<std::shared_mutex> lock(r.mutex);
    r.taps.clear();
}

void publish(const TrayMessage &message)
{
    for (Tap *tap : snapshotTaps()) {
        if (tap)
            tap->onTrayMessage(message);
    }
}

void info(const QString &title, const QString &message, int durationMs)
{
    publish({TrayMessageLevel::Info, title, message, durationMs});
}

void warning(const QString &title, const QString &message, int durationMs)
{
    publish({TrayMessageLevel::Warning, title, message, durationMs});
}

void error(const QString &title, const QString &message, int durationMs)
{
    publish({TrayMessageLevel::Error, title, message, durationMs});
}

Scope::Scope(Tap *tap)
    : m_tap(tap)
{
    attach(m_tap);
}

Scope::~Scope()
{
    detach(m_tap);
}

} // namespace bineasytier::tray
