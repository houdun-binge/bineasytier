/**
 * @file ConfigPayloadBuilder.h
 * @brief 构造交给 daemon 的运行时载荷。
 *
 * 运行载荷与导出文件是两种东西，必须分开对待：
 * - 运行时载荷带 instance_name，daemon 靠它区分实例；
 * - 导出文件不带 instance_name，导入方会分配新的名字。
 *
 * 两者都从同一个 TOML 序列化器产出，避免"导出的配置和实际跑的配置不一样"
 * 这类只在出问题后才被发现的不一致。
 */
#pragma once

#include <QJsonObject>
#include <QString>

class NetworkConf;

class ConfigPayloadBuilder
{
public:
    /**
     * @brief 生成 daemon 的配置载荷。
     * @param conf 网络配置
     * @return `{ "cfg_str": "<Base64(带 instance_name 的 TOML)>" }`
     *
     * 用 Base64 而不是直接塞 TOML 文本，是因为载荷要经过 JSON 与
     * 帧协议两层，原始换行与引号会被反复转义，出错时极难排查。
     */
    static QJsonObject daemonConfigPayload(const NetworkConf &conf);

private:
    static QString toBase64Toml(const NetworkConf &conf);
};
