/**
 * @file tst_tray_message_bus.cpp
 * @brief 托盘通知总线的单元测试。
 *
 * 覆盖：广播到已挂接消费者、重复挂接去重、摘除后不再收到、Scope 析构自动退订、
 * 三个便捷发送函数的级别映射、无订阅者时不崩、回调内增删订阅不自锁。
 */
#include <QTest>

#include "system_tray/TrayMessageBus.h"
#include "system_tray/TrayMessageTap.h"

namespace {

/// 记录所有收到的通知，供断言使用
class RecordingTap final : public bineasytier::tray::Tap {
public:
    void onTrayMessage(const TrayMessage &message) override { messages.append(message); }

    QList<TrayMessage> messages;
};

/// 在回调里把自己挂接进总线，用于验证分发过程不会因写锁重入而卡死
class SelfAttachingTap final : public bineasytier::tray::Tap {
public:
    void onTrayMessage(const TrayMessage &) override
    {
        ++callCount;
        if (!attachedSelf) {
            attachedSelf = true;
            bineasytier::tray::attach(this);
        }
    }

    int callCount = 0;
    bool attachedSelf = false;
};

} // namespace

class TestTrayMessageBus : public QObject {
    Q_OBJECT

private slots:
    void cleanup()
    {
        bineasytier::tray::clearTaps();
    }

    /// 挂接后应收到完整字段
    void dispatchesMessageToAttachedTap()
    {
        RecordingTap tap;
        bineasytier::tray::attach(&tap);

        bineasytier::tray::publish({TrayMessageLevel::Info,
                              QStringLiteral("标题"),
                              QStringLiteral("内容"),
                              1500});

        QCOMPARE(tap.messages.size(), 1);
        QCOMPARE(tap.messages.first().level, TrayMessageLevel::Info);
        QCOMPARE(tap.messages.first().title, QStringLiteral("标题"));
        QCOMPARE(tap.messages.first().message, QStringLiteral("内容"));
        QCOMPARE(tap.messages.first().durationMs, 1500);
    }

    /// 重复挂接只应产生一条投递
    void ignoresDuplicateAttach()
    {
        RecordingTap tap;
        bineasytier::tray::attach(&tap);
        bineasytier::tray::attach(&tap);

        bineasytier::tray::publish({TrayMessageLevel::Warning,
                              QStringLiteral("重复"),
                              QStringLiteral("只应收到一次"),
                              3000});

        QCOMPARE(tap.messages.size(), 1);
    }

    /// 摘除后不再接收
    void detachedTapDoesNotReceiveMessages()
    {
        RecordingTap tap;
        bineasytier::tray::attach(&tap);
        bineasytier::tray::detach(&tap);

        bineasytier::tray::publish({TrayMessageLevel::Error,
                              QStringLiteral("移除"),
                              QStringLiteral("不应收到"),
                              3000});

        QVERIFY(tap.messages.isEmpty());
    }

    /// Scope 析构应自动退订，避免调用方忘记 detach
    void scopeDetachesOnDestruction()
    {
        RecordingTap tap;
        {
            bineasytier::tray::Scope scope(&tap);
            bineasytier::tray::publish({TrayMessageLevel::Info, QStringLiteral("作用域内"), QString(), 1000});
            QCOMPARE(tap.messages.size(), 1);
        }

        bineasytier::tray::publish({TrayMessageLevel::Info, QStringLiteral("作用域外"), QString(), 1000});
        QCOMPARE(tap.messages.size(), 1);
    }

    /// 三个便捷函数应映射到对应级别
    void helperUsesBusForAllLevels()
    {
        RecordingTap tap;
        bineasytier::tray::attach(&tap);

        bineasytier::tray::info(QStringLiteral("Info"), QStringLiteral("info message"), 1000);
        bineasytier::tray::warning(QStringLiteral("Warning"), QStringLiteral("warning message"), 2000);
        bineasytier::tray::error(QStringLiteral("Error"), QStringLiteral("error message"), 3000);

        QCOMPARE(tap.messages.size(), 3);
        QCOMPARE(tap.messages.at(0).level, TrayMessageLevel::Info);
        QCOMPARE(tap.messages.at(0).title, QStringLiteral("Info"));
        QCOMPARE(tap.messages.at(0).durationMs, 1000);
        QCOMPARE(tap.messages.at(1).level, TrayMessageLevel::Warning);
        QCOMPARE(tap.messages.at(1).message, QStringLiteral("warning message"));
        QCOMPARE(tap.messages.at(1).durationMs, 2000);
        QCOMPARE(tap.messages.at(2).level, TrayMessageLevel::Error);
        QCOMPARE(tap.messages.at(2).title, QStringLiteral("Error"));
        QCOMPARE(tap.messages.at(2).durationMs, 3000);
    }

    /// 没有订阅者时发送不应崩溃
    void publishWithoutTapsIsNoOp()
    {
        bineasytier::tray::publish({TrayMessageLevel::Info, QStringLiteral("静默"), QString(), 1000});
    }

    /// 回调内挂接自身不应死锁：分发在锁外进行，本次新增的订阅者下一条才收到
    void tapMayAttachDuringPublish()
    {
        SelfAttachingTap tap;
        bineasytier::tray::attach(&tap);

        bineasytier::tray::publish({TrayMessageLevel::Info, QStringLiteral("首条"), QString(), 1000});
        QCOMPARE(tap.callCount, 1);

        bineasytier::tray::publish({TrayMessageLevel::Info, QStringLiteral("次条"), QString(), 1000});
        QCOMPARE(tap.callCount, 2);
    }
};

QTEST_MAIN(TestTrayMessageBus)
#include "tst_tray_message_bus.moc"
