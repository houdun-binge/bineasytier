/**
 * @file ConfigValidator.cpp
 * @brief 校验规则的实现。
 *
 * 规则被拆成独立的小函数，各自只关心一类字段：加新规则时只要往
 * validate() 里追加一次调用，不必再翻一遍整个函数。
 */
#include "ConfigValidator.h"

#include "config/NetworkConf.h"

#include <QSet>

namespace {

/** @brief 子网代理允许的协议，与 daemon 侧接受的取值一致。 */
const QSet<QString> &proxyProtocols()
{
    static const QSet<QString> values = {
        QStringLiteral("tcp"),
        QStringLiteral("udp"),
        QStringLiteral("icmp"),
    };
    return values;
}

void checkRequired(const NetworkConf &conf, QStringList &errors)
{
    if (conf.instanceName().isEmpty()) {
        errors << QStringLiteral("instance_name 不能为空");
    }
    if (conf.displayName.isEmpty()) {
        errors << QStringLiteral("配置名称不能为空");
    }
}

void checkServers(const NetworkConf &conf, QStringList &errors)
{
    // 同一个地址配两遍没有意义，daemon 只会连上其中一条
    QSet<QString> seen;
    for (const ServerPeer &peer : conf.servers) {
        const QString uri = peer.uri.trimmed();
        if (uri.isEmpty()) {
            continue;
        }
        if (seen.contains(uri)) {
            errors << QStringLiteral("服务器地址重复: %1").arg(uri);
        } else {
            seen.insert(uri);
        }
    }
}

void checkProxyNetworks(const NetworkConf &conf, QStringList &errors)
{
    QSet<QString> seen;
    for (const ProxyNetwork &network : conf.proxyNetworks) {
        const QString cidr = network.cidr.trimmed();
        if (cidr.isEmpty()) {
            errors << QStringLiteral("子网代理 CIDR 不能为空");
            continue;
        }

        if (seen.contains(cidr)) {
            errors << QStringLiteral("子网代理 CIDR 重复: %1").arg(cidr);
        } else {
            seen.insert(cidr);
        }

        if (network.allow.isEmpty()) {
            errors << QStringLiteral("子网代理协议不能为空: %1").arg(cidr);
            continue;
        }

        for (const QString &protocol : network.allow) {
            if (!proxyProtocols().contains(protocol)) {
                errors << QStringLiteral("子网代理协议无效: %1").arg(protocol);
            }
        }
    }
}

} // namespace

QStringList ConfigValidator::validate(const NetworkConf &conf)
{
    QStringList errors;
    checkRequired(conf, errors);
    checkServers(conf, errors);
    checkProxyNetworks(conf, errors);
    return errors;
}
