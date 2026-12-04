/**
 * @file ConfigPayloadBuilder.cpp
 */
#include "ConfigPayloadBuilder.h"

#include "config/NetworkConf.h"
#include "config/NetworkConfToml.h"

#include <QByteArray>

QString ConfigPayloadBuilder::toBase64Toml(const NetworkConf &conf)
{
    // 先产出带 instance_name 的运行时 TOML，再整体 UTF-8 + Base64
    const QString toml = NetworkConfToml::toToml(conf, /*includeInstanceName=*/true);
    return QString::fromLatin1(toml.toUtf8().toBase64());
}

QJsonObject ConfigPayloadBuilder::daemonConfigPayload(const NetworkConf &conf)
{
    return QJsonObject{{QStringLiteral("cfg_str"), toBase64Toml(conf)}};
}
