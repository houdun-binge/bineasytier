/**
 * @file X25519KeyHelper.cpp
 * @brief 基于 OpenSSL EVP 的 X25519 实现。
 *
 * 所有 OpenSSL 句柄都用 unique_ptr 托管：原实现靠 do/while + 手动 free，
 * 任何一条提前 break 的路径漏掉 free 就会泄漏，而这种泄漏只在
 * "用户反复点生成密钥"时才会显形，很难被测出来。
 */
#include "X25519KeyHelper.h"

#include <QByteArray>

#include <openssl/evp.h>

#include <memory>

namespace {

/** @brief X25519 原始密钥固定 32 字节。 */
constexpr size_t kKeyLength = 32;

struct PkeyDeleter {
    void operator()(EVP_PKEY *key) const { EVP_PKEY_free(key); }
};

struct PkeyCtxDeleter {
    void operator()(EVP_PKEY_CTX *ctx) const { EVP_PKEY_CTX_free(ctx); }
};

using PkeyPtr = std::unique_ptr<EVP_PKEY, PkeyDeleter>;
using PkeyCtxPtr = std::unique_ptr<EVP_PKEY_CTX, PkeyCtxDeleter>;

QString toBase64(const unsigned char *raw, size_t length)
{
    return QString::fromLatin1(QByteArray(reinterpret_cast<const char *>(raw), static_cast<int>(length))
                                   .toBase64());
}

} // namespace

QString X25519KeyHelper::generatePrivateKeyBase64()
{
    PkeyCtxPtr ctx(EVP_PKEY_CTX_new_id(EVP_PKEY_X25519, nullptr));
    if (!ctx) {
        return {};
    }
    if (EVP_PKEY_keygen_init(ctx.get()) <= 0) {
        return {};
    }

    EVP_PKEY *rawKey = nullptr;
    if (EVP_PKEY_keygen(ctx.get(), &rawKey) <= 0) {
        return {};
    }
    PkeyPtr key(rawKey);

    unsigned char buffer[kKeyLength] = {0};
    size_t length = kKeyLength;
    if (EVP_PKEY_get_raw_private_key(key.get(), buffer, &length) != 1 || length != kKeyLength) {
        return {};
    }
    return toBase64(buffer, length);
}

bool X25519KeyHelper::derivePublicKeyBase64(const QString &privateKeyBase64, QString *publicKeyBase64)
{
    if (publicKeyBase64) {
        publicKeyBase64->clear();
    }

    // 先按 Base64 解码再验长度：长度不对时直接拒，不进入 OpenSSL
    const QByteArray rawPrivate = QByteArray::fromBase64(privateKeyBase64.toLatin1());
    if (rawPrivate.size() != static_cast<int>(kKeyLength)) {
        return false;
    }

    PkeyPtr key(EVP_PKEY_new_raw_private_key(
        EVP_PKEY_X25519, nullptr,
        reinterpret_cast<const unsigned char *>(rawPrivate.constData()), kKeyLength));
    if (!key) {
        return false;
    }

    unsigned char buffer[kKeyLength] = {0};
    size_t length = kKeyLength;
    if (EVP_PKEY_get_raw_public_key(key.get(), buffer, &length) != 1 || length != kKeyLength) {
        return false;
    }

    if (publicKeyBase64) {
        *publicKeyBase64 = toBase64(buffer, length);
    }
    return true;
}
