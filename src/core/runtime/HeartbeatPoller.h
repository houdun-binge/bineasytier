/**
 * @file HeartbeatPoller.h
 * @brief daemon 心跳轮询器：定时拉取实例清单与网络详情的两段异步链
 *
 * 职责：持有轮询定时器与「上一轮未结束时跳过本轮」的在途标记，
 * list_instances → collect_network_infos 的先后依赖也在这里收口。
 * 结果以信号抛出：实例清单交给对账器纠偏，网络详情交给 StatusMonitor 解码，
 * 失败只告警不重试——下一轮心跳自然补上。
 */
#pragma once

#include <QObject>
#include <QTimer>

class DaemonApi;
class QJsonArray;
class QJsonObject;

namespace bineasytier::runtime {

class HeartbeatPoller : public QObject {
    Q_OBJECT

public:
    explicit HeartbeatPoller(DaemonApi *api, QObject *parent = nullptr);

    /// 启动周期轮询（默认 3s）
    void start();
    /// 停止轮询并清掉在途标记
    void stop();

    /// 立即发起一轮（受在途标记保护，重复触发为空转）
    void poll();

    bool inFlight() const { return m_inFlight; }

signals:
    /// 实例清单到达（可能为空；空清单时轮询者不会继续拉网络详情）
    void instancesArrived(const QJsonArray &instances);
    /// 网络详情到达（仅在清单非空的轮次发出）
    void networkInfosArrived(const QJsonObject &result);
    /// 某一阶段请求失败，参数为阶段名（list_instances / collect_network_infos）
    void pollFailed(const QString &stage);

private:
    void requestNetworkInfos(const QJsonArray &instances);

    DaemonApi *m_api;
    QTimer *m_timer;
    bool m_inFlight = false;

    static constexpr int kIntervalMs = 3000;
};

} // namespace bineasytier::runtime
