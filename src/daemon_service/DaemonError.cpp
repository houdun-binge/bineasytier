/**
 * @file DaemonError.cpp
 * @brief daemon 通信错误实现
 */
#include "daemon_service/DaemonError.h"

#include <utility>

namespace binet::daemon {

Error::Error(QString message)
    : m_message(std::move(message))
{
}

const char *Error::what() const noexcept
{
    m_utf8 = m_message.toUtf8();
    return m_utf8.constData();
}

} // namespace binet::daemon
