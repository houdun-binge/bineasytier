/**
 * @file ConfigValidator.h
 * @brief 保存前的字段级校验。
 *
 * 只做"结构合法性"判断：必填项、重复项、枚举取值。IP/CIDR 的具体格式、
 * 端口范围这些交给 daemon 去判 —— 客户端再猜一遍容易出现两边规则打架，
 * 用户反而看不懂到底是谁在拦。
 *
 * 返回的是可直接展示给用户的中文句子，调用方不需要再包装。
 */
#pragma once

#include <QString>
#include <QStringList>

class NetworkConf;

class ConfigValidator {
public:
    /**
     * @brief 校验配置。
     * @return 错误列表；为空表示可以保存
     *
     * 一次返回全部问题而不是遇到第一个就停，这样用户能一轮改完，
     * 不必反复"保存 → 报错 → 再保存"。
     */
    static QStringList validate(const NetworkConf &conf);
};
