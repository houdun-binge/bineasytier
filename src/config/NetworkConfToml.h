/**
 * @file NetworkConfToml.h
 * @brief NetworkConf 与 EasyTier TOML 文本之间的转换。
 *
 * 导入导出、分享链接、以及交给 daemon 的运行时载荷，都要经过这里，
 * 因此两个方向必须严格对称：toToml 写出的节，fromToml 必须能读回来。
 * 实现里用同一张字段表驱动两个方向来保证这一点。
 */
#pragma once

#include "NetworkConf.h"

#include <QString>

namespace NetworkConfToml {

/**
 * @brief 序列化为 TOML 文本。
 * @param conf 源配置
 * @param includeInstanceName 是否输出 instance_name
 *
 * 运行时要带 instance_name（daemon 按它建实例），导出文件时不能带
 * （导入方会分配新名字，带过去会造成同名冲突）。
 */
QString toToml(const NetworkConf &conf, bool includeInstanceName = false);

/**
 * @brief 从 TOML 文本还原配置。
 * @param toml 文本内容
 * @param instanceName 新对象使用的实例名（不从文本读取）
 * @return 配置对象；语法错误时返回带默认值的对象并记录一条警告
 *
 * 这里不抛异常也不返回 optional：调用方拿到对象后统一走 ConfigValidator，
 * 让错误以校验结果的形式呈现，比区分"解析失败/校验失败"两种路径更简单。
 */
NetworkConf fromToml(const QString &toml, const QString &instanceName);

/**
 * @brief 只做语法检查，不构造配置对象。
 * @param toml 待检查文本
 * @param error 失败时写入解析器给出的位置与原因
 * @return 语法合法为 true
 *
 * 导入流程需要区分"文本根本解析不了"和"文本能解析但字段不合法"：
 * 前者要提示用户换文件，后者要提示改哪个字段。直接调 fromToml
 * 无法区分，因为它在语法错误时返回的是默认配置。
 */
bool checkSyntax(const QString &toml, QString *error = nullptr);

} // namespace NetworkConfToml
