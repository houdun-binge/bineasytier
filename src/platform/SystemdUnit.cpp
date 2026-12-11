/**
 * @file SystemdUnit.cpp
 * @brief bineasytier-daemon 的 systemd unit 文本渲染实现
 */
#include "platform/SystemdUnit.h"

#include <QFileInfo>

namespace bineasytier::platform {

QString escapeSystemdValue(QString value)
{
    value.replace(QLatin1Char('\\'), QStringLiteral("\\\\"));
    value.replace(QLatin1Char('"'), QStringLiteral("\\\""));
    return value;
}

QString renderSystemdUnit(const QString &daemonBinaryPath)
{
    const QFileInfo daemonInfo(daemonBinaryPath);

    // Restart=always + StartLimitIntervalSec=0：daemon 崩了要无限重试，
    // 因为它是 GUI 唯一的数据通道，停机等于界面不可用。
    return QStringLiteral(
               "[Unit]\n"
               "Description=BinEasyTier Daemon\n"
               "After=network.target network-online.target syslog.target\n"
               "Wants=network.target network-online.target\n"
               "\n"
               "[Service]\n"
               "Type=simple\n"
               "ExecStart=%1\n"
               "WorkingDirectory=%2\n"
               "Environment=LD_LIBRARY_PATH=%2/lib\n"
               "Restart=always\n"
               "RestartSec=3s\n"
               "StartLimitIntervalSec=0\n"
               "\n"
               "[Install]\n"
               "WantedBy=multi-user.target\n")
        .arg(escapeSystemdValue(daemonInfo.absoluteFilePath()),
             escapeSystemdValue(daemonInfo.absolutePath()));
}

} // namespace bineasytier::platform
