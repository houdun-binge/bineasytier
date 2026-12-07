/**
 * @file StatusMonitor.cpp
 * @brief 运行中实例状态的异步解码入口实现
 */
#include "core/runtime/StatusMonitor.h"

#include "core/runtime/InstanceInfoDecoder.h"

#include <QFutureWatcher>
#include <QJsonArray>
#include <QtConcurrent/QtConcurrentRun>

namespace {

// instances 数组每项形如 { "key": "<实例名>", "value": "<base64 JSON>" }
constexpr char kFieldInstances[] = "instances";
constexpr char kFieldKey[] = "key";
constexpr char kFieldValue[] = "value";

} // namespace

StatusMonitor::StatusMonitor(QObject *parent)
    : QObject(parent)
{
}

void StatusMonitor::processNetworkInfos(const QJsonObject &result)
{
    const QJsonArray instances = result.value(QLatin1String(kFieldInstances)).toArray();
    for (const QJsonValue &value : instances) {
        const QJsonObject entry = value.toObject();
        const QString name = entry.value(QLatin1String(kFieldKey)).toString();
        if (name.isEmpty())
            continue;
        decodeAsync(name, entry.value(QLatin1String(kFieldValue)).toString());
    }
}

void StatusMonitor::decodeAsync(const QString &instName, const QString &base64Payload)
{
    // watcher 以本对象为父，生命周期跟随；lambda 只捕获实例名与 payload 副本，
    // 不引用 this，因此解析期间本对象被销毁也不会悬空。
    auto *watcher = new QFutureWatcher<bineasytier::runtime::DecodedInstance>(this);
    connect(watcher, &QFutureWatcher<bineasytier::runtime::DecodedInstance>::finished, this,
            [this, watcher, instName]() {
                watcher->deleteLater();
                const auto decoded = watcher->result();
                // 载荷非法时不发信号，避免上层把空列表当成「网络里没有节点」
                if (!decoded.valid)
                    return;
                emit instanceInfoParsed(instName, decoded.nodes, decoded.logs);
            });

    watcher->setFuture(QtConcurrent::run([base64Payload]() {
        return bineasytier::runtime::decodeInstancePayload(base64Payload);
    }));
}
