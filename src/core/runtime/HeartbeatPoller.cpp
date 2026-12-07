/** @file HeartbeatPoller.cpp @brief daemon 心跳轮询器实现 */
#include "core/runtime/HeartbeatPoller.h"

#include "daemon_service/DaemonApi.h"
#include "log/LogBus.h"

#include <QFutureWatcher>
#include <QJsonArray>
#include <QJsonObject>

namespace bineasytier::runtime {

namespace {

constexpr char kLogTag[] = "HeartbeatPoller";
constexpr char kFieldInstances[] = "instances";

void logInfo(const QString &message)
{
    bineasytier::log::info(bineasytier::log::Channel::Runtime, message, kLogTag);
}

} // namespace

HeartbeatPoller::HeartbeatPoller(DaemonApi *api, QObject *parent)
    : QObject(parent)
    , m_api(api)
    , m_timer(new QTimer(this))
{
    m_timer->setInterval(kIntervalMs);
    connect(m_timer, &QTimer::timeout, this, &HeartbeatPoller::poll);
}

void HeartbeatPoller::start()
{
    m_timer->start();
}

void HeartbeatPoller::stop()
{
    m_timer->stop();
    m_inFlight = false;
}

void HeartbeatPoller::poll()
{
    if (m_inFlight)
        return;
    m_inFlight = true;

    auto *watcher = new QFutureWatcher<QJsonObject>(this);
    connect(watcher, &QFutureWatcher<QJsonObject>::finished, this, [this, watcher]() {
        watcher->deleteLater();
        try {
            const QJsonArray instances =
                watcher->result().value(QLatin1String(kFieldInstances)).toArray();
            emit instancesArrived(instances);

            if (instances.isEmpty()) {
                // 没有运行中的实例，不必再拉网络详情
                m_inFlight = false;
                return;
            }
            requestNetworkInfos(instances);
        } catch (...) {
            // 失败多半是 daemon 刚断开，下一轮心跳会自然重试
            m_inFlight = false;
            logInfo(QStringLiteral("心跳请求失败（daemon 可能未连接）"));
            emit pollFailed(QStringLiteral("list_instances"));
        }
    });

    watcher->setFuture(m_api->listInstances());
}

void HeartbeatPoller::requestNetworkInfos(const QJsonArray &instances)
{
    auto *watcher = new QFutureWatcher<QJsonObject>(this);
    connect(watcher, &QFutureWatcher<QJsonObject>::finished, this, [this, watcher]() {
        watcher->deleteLater();
        try {
            emit networkInfosArrived(watcher->result());
        } catch (...) {
            logInfo(QStringLiteral("collect_network_infos 请求失败"));
            emit pollFailed(QStringLiteral("collect_network_infos"));
        }
        m_inFlight = false;
    });

    watcher->setFuture(m_api->collectNetworkInfos(instances.size()));
}

} // namespace bineasytier::runtime
