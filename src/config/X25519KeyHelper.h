/**
 * @file X25519KeyHelper.h
 * @brief X25519 密钥对生成与公钥推导。
 *
 * 编码约定与 EasyTier 的 secure_mode 字段对齐：
 * - 密钥为 32 字节原始值，X25519 私钥由 OpenSSL 完成 RFC 7748 clamp；
 * - 私钥、公钥都以标准 Base64（带 padding）保存，恒为 44 字符；
 * - 只提供 DH 密钥，不具备签名能力。
 *
 * 无状态、无可变成员，可直接在序列化层复用。
 */
#pragma once

#include <QString>

class X25519KeyHelper {
public:
    /**
     * @brief 生成一对 X25519 密钥并返回私钥。
     * @return 44 字符 Base64；OpenSSL 不可用或内部失败时返回空串
     *
     * 公钥不入库：每次使用时由私钥现算，避免出现私钥公钥不匹配的记录。
     */
    static QString generatePrivateKeyBase64();

    /**
     * @brief 由私钥推导公钥。
     * @param privateKeyBase64 Base64 私钥，解码后必须恰好 32 字节
     * @param publicKeyBase64  输出参数；失败时被清空
     * @return 推导成功为 true
     *
     * 长度不符直接判定非法，与 daemon 的 "invalid private key length"
     * 行为一致 —— 坏密钥应该在保存前就被拦下，而不是等到启动实例时才报错。
     */
    static bool derivePublicKeyBase64(const QString &privateKeyBase64, QString *publicKeyBase64);
};
