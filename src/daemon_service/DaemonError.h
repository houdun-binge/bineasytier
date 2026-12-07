/**
 * @file DaemonError.h
 * @brief daemon 通信错误
 *
 * 继承 QException 是为了能经 QFuture / QPromise 的异常通道传给调用方；
 * 异步接口无法返回值表达失败，异常是唯一不给调用方增加状态检查负担的方式。
 */
#pragma once

#include <QByteArray>
#include <QException>
#include <QString>

namespace bineasytier::daemon {

/** @brief 一次 daemon 调用失败的原因 */
class Error : public QException {
public:
    explicit Error(QString message);

    void raise() const override { throw *this; }
    Error *clone() const override { return new Error(*this); }

    /// 错误文本；what() 内部缓存 UTF-8 表示，返回指针在下一次调用前有效
    const char *what() const noexcept override;

    /// 结构化错误文本，便于界面直接展示
    const QString &message() const { return m_message; }

private:
    QString m_message;
    mutable QByteArray m_utf8; ///< what() 的 UTF-8 缓存
};

} // namespace bineasytier::daemon
