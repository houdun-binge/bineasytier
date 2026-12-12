/**
 * @file VpnController.cpp
 * @brief 单个网络配置的生命周期状态机实现
 */
#include "core/runtime/VpnController.h"

#include "config/ConfigPayloadBuilder.h"
#include "config/NetworkConfToml.h"
#include "daemon_service/DaemonApi.h"
#include "log/LogBus.h"
#include "sqlite_repository/NetworkConfigRepository.h"

#include <QDateTime>
#include <QFutureWatcher>
#include <QVariantMap>

#include <utility>

namespace {

constexpr char kLogTag[] = "VpnController";

/// 状态名，仅用于日志
const char *stateName(VpnController::State state)
{
    switch (state) {
    case VpnController::State::Unstarted: return "Unstarted";
    case VpnController::State::Starting: return "Starting";
    case VpnController::State::Running: return "Running";
    case VpnController::State::Stopping: return "Stopping";
    }
    return "?";
}

} // namespace

VpnController::VpnController(const QString &instanceName,
                             DaemonApi *daemonApi,
                             NetworkConfigRepository *repo,
                             QObject *parent)
    : QObject(parent)
    , m_instanceName(instanceName)
    , m_daemonApi(daemonApi)
    , m_repo(repo)
{
}

void VpnController::start()
{
    if (m_state != State::Unstarted) {
        bineasytier::log::info(bineasytier::log::Channel::Runtime,
                         QStringLiteral("[%1] start 忽略：当前状态=%2")
                             .arg(m_instanceName, QLatin1String(stateName(m_state))),
                         kLogTag);
        return;
    }

    bineasytier::log::info(bineasytier::log::Channel::Runtime,
                     QStringLiteral("[%1] 发起启动请求").arg(m_instanceName),
                     kLogTag);

    setState(State::Starting);

    const auto loaded = m_repo->load(m_instanceName);
    if (!loaded.has_value()) {
        bineasytier::log::warning(bineasytier::log::Channel::Runtime,
                            QStringLiteral("[%1] 启动失败：仓库中找不到该配置").arg(m_instanceName),
                            kLogTag);
        setState(State::Unstarted);
        emit startFailed(m_instanceName, QStringLiteral("启动失败：配置不存在"));
        return;
    }

    // 与 daemon 的 cfg_str 载荷保持一致（含 instance_name）
    recordStartupConfig(NetworkConfToml::toToml(loaded.value(), true));

    awaitCall(m_daemonApi->runNetworkInstance(ConfigPayloadBuilder::daemonConfigPayload(loaded.value())),
              [this](bool ok, const QString &error) {
                  // 等待期间可能已被 reset()，此时不再覆盖状态
                  if (m_state != State::Starting)
                      return;

                  if (!ok) {
                      bineasytier::log::warning(bineasytier::log::Channel::Runtime,
                                          QStringLiteral("[%1] daemon 启动失败 → Unstarted：%2")
                                              .arg(m_instanceName, error),
                                          kLogTag);
                      setState(State::Unstarted);
                      // 失败原因可能很长（daemon 原始报错），带上配置名便于用户定位
                      emit startFailed(m_instanceName,
                                       QStringLiteral("启动失败：%1").arg(error));
                      return;
                  }

                  bineasytier::log::info(bineasytier::log::Channel::Runtime,
                                   QStringLiteral("[%1] daemon 启动成功 → Running").arg(m_instanceName),
                                   kLogTag);
                  setState(State::Running);
              });
}

void VpnController::stop()
{
    if (m_state != State::Running) {
        bineasytier::log::info(bineasytier::log::Channel::Runtime,
                         QStringLiteral("[%1] stop 忽略：当前状态=%2")
                             .arg(m_instanceName, QLatin1String(stateName(m_state))),
                         kLogTag);
        return;
    }

    bineasytier::log::info(bineasytier::log::Channel::Runtime,
                     QStringLiteral("[%1] 发起停止请求").arg(m_instanceName),
                     kLogTag);

    setState(State::Stopping);

    awaitCall(m_daemonApi->deleteNetworkInstance(m_instanceName),
              [this](bool ok, const QString &error) {
                  if (m_state != State::Stopping)
                      return;

                  if (ok) {
                      bineasytier::log::info(bineasytier::log::Channel::Runtime,
                                       QStringLiteral("[%1] daemon 停止完成 → Unstarted").arg(m_instanceName),
                                       kLogTag);
                      setState(State::Unstarted);
                      return;
                  }

                  // 停止失败要退回 Running，否则界面会停在「停止中」不动
                  bineasytier::log::warning(bineasytier::log::Channel::Runtime,
                                      QStringLiteral("[%1] daemon 停止失败，回退 → Running：%2")
                                          .arg(m_instanceName, error),
                                      kLogTag);
                  setState(State::Running);
                  emit stopFailed(m_instanceName, QStringLiteral("停止失败，daemon 返回错误"));
              });
}

void VpnController::awaitCall(const QFuture<QJsonObject> &future, OutcomeHandler handler)
{
    auto *watcher = new QFutureWatcher<QJsonObject>(this);
    connect(watcher, &QFutureWatcher<QJsonObject>::finished, this,
            [watcher, handler = std::move(handler)]() {
                watcher->deleteLater();

                bool ok = true;
                QString error;
                try {
                    watcher->result();
                } catch (const std::exception &e) {
                    ok = false;
                    error = QString::fromUtf8(e.what());
                } catch (...) {
                    ok = false;
                    error = QStringLiteral("未知错误");
                }
                handler(ok, error);
            });

    watcher->setFuture(future);
}

void VpnController::recordStartupConfig(const QString &toml)
{
    // 与事件日志条目同构，UI 用同一套渲染逻辑
    const QDateTime now = QDateTime::currentDateTime();
    QVariantMap entry;
    entry[QStringLiteral("rawTimestamp")] = now.toString(QStringLiteral("yyyy-MM-ddTHH:mm:ss"));
    entry[QStringLiteral("timestamp")] = now.toString(QStringLiteral("MM-dd HH:mm:ss"));
    entry[QStringLiteral("level")] = QStringLiteral("info");
    entry[QStringLiteral("message")] = QStringLiteral("本次启动使用的完整 TOML 配置：\n%1").arg(toml);
    m_status.prependLog(entry);
}

void VpnController::reset()
{
    if (m_state == State::Unstarted)
        return;

    bineasytier::log::info(bineasytier::log::Channel::Runtime,
                     QStringLiteral("[%1] 强制 reset：%2 → Unstarted")
                         .arg(m_instanceName, QLatin1String(stateName(m_state))),
                     kLogTag);
    clearRunningStatus();
    setState(State::Unstarted);
}

void VpnController::setState(State state)
{
    if (m_state == state)
        return;

    bineasytier::log::info(bineasytier::log::Channel::Runtime,
                     QStringLiteral("[%1] 状态切换：%2 → %3")
                         .arg(m_instanceName,
                              QLatin1String(stateName(m_state)),
                              QLatin1String(stateName(state))),
                     kLogTag);
    m_state = state;

    // 回到 Unstarted 后旧数据就没有意义了，清掉避免 UI 展示过期节点
    if (state == State::Unstarted)
        m_status.clear();

    emit stateChanged(m_instanceName, m_state);
}

VpnController::State VpnController::state() const
{
    return m_state;
}

ConfigRunState VpnController::runState() const
{
    switch (m_state) {
    case State::Unstarted: return ConfigRunState::Stopped;
    case State::Starting: return ConfigRunState::Starting;
    case State::Running: return ConfigRunState::Running;
    case State::Stopping: return ConfigRunState::Stopping;
    }
    return ConfigRunState::Error;
}

QString VpnController::instanceName() const
{
    return m_instanceName;
}

void VpnController::setRunningStatus(const QVariantList &nodeInfos, const QVariantList &logEntries)
{
    m_status.setNodes(nodeInfos);
    m_status.mergeLogs(logEntries);
}

void VpnController::clearRunningStatus()
{
    m_status.clear();
}

QVariantList VpnController::nodeInfos() const
{
    return m_status.nodes();
}

QVariantList VpnController::logEntries() const
{
    return m_status.logs();
}

bool VpnController::hasRunningStatus() const
{
    return !m_status.isEmpty();
}
