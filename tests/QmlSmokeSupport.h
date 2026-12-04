/**
 * @file QmlSmokeSupport.h
 * @brief QML 冒烟测试的公共部分：捕获取舍 QML 消息、过滤主题库噪声。
 *
 * 冒烟测试的判据是「加载与渲染过程中不得出现任何 QML 警告/错误」，所以每个测试都要
 * 安装消息处理器、过滤已知噪声、最后断言缓冲为空。这段逻辑原本在每个测试里各写一遍。
 *
 * 用法：
 *     binet_test::MessageCapture capture;   // 构造即开始捕获
 *     engine.load(...);
 *     capture.stop();                       // 析构前停止，之后的消息不算
 *     QVERIFY2(capture.isEmpty(), qPrintable(capture.report()));
 */
#pragma once

#include <QString>
#include <QStringList>
#include <QtMessageHandler>

namespace binet_test {

namespace detail {
inline QStringList g_messages;
}

/**
 * @brief 第三方主题库在离屏环境下的已知噪声。
 *
 * SwbPalette 的派生色以 withAlpha(primary, ...) 求值，离屏引擎首帧拿到的调色板实例
 * 尚未完成注入，报 "Cannot read property 'r' of undefined"。真实窗口下不出现。
 * 只放行这一条，其余 SwbControls 的告警仍然算失败。
 */
inline bool isKnownThemeNoise(const QMessageLogContext &context, const QString &message)
{
    const QString file = QString::fromUtf8(context.file ? context.file : "");
    return file.endsWith(QStringLiteral("SwbStyle.qml"))
        && message.contains(QStringLiteral("Cannot read property 'r' of undefined"));
}

inline void qmlMessageCollector(QtMsgType type, const QMessageLogContext &context,
                                const QString &message)
{
    if (type != QtWarningMsg && type != QtCriticalMsg && type != QtFatalMsg)
        return;
    if (isKnownThemeNoise(context, message))
        return;
    detail::g_messages.append(
        QStringLiteral("%1:%2 %3").arg(context.file).arg(context.line).arg(message));
}

/** @brief 捕获期间收集到的 QML 消息（作用域内有效，析构即恢复原处理器） */
class MessageCapture {
public:
    MessageCapture()
    {
        detail::g_messages.clear();
        m_previous = qInstallMessageHandler(&qmlMessageCollector);
    }

    ~MessageCapture()
    {
        stop();
    }

    MessageCapture(const MessageCapture &) = delete;
    MessageCapture &operator=(const MessageCapture &) = delete;

    /** @brief 提前结束捕获（例如需要让被测代码独占消息处理器时） */
    void stop()
    {
        if (m_previous) {
            qInstallMessageHandler(m_previous);
            m_previous = nullptr;
        }
    }

    bool isEmpty() const { return detail::g_messages.isEmpty(); }

    /** @brief 失败时可直接塞进 QVERIFY2 的可读报告 */
    QString report() const
    {
        return QStringLiteral("QML 消息:\n%1").arg(detail::g_messages.join(u'\n'));
    }

private:
    QtMessageHandler m_previous = nullptr;
};

} // namespace binet_test
