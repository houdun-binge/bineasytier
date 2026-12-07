/**
 * @file tst_config_auto_save_gate.cpp
 * @brief AutoSaveGate 的单元测试。
 *
 * 覆盖：
 * - 置脏只在 false → true 时广播一次，防抖窗口内不落库
 * - 计时到期自动落库并清脏
 * - 无改动时 flush 不落库；有改动时 flush 立即落库且不会补第二次
 * - 落库失败保留脏标记，恢复后可重试
 * - settle 表示"外部已落库/草稿作废"：停表清脏，不再触发落库
 */
#include <QSignalSpy>
#include <QTest>

#include "core/viewmodels/ConfigAutoSaveGate.h"

using bineasytier::config_edit::AutoSaveGate;

namespace {
/// 测试用防抖间隔：比 300ms 短得多，同时留出足够余量保证计时必然触发
constexpr int kTestDelayMs = 30;
/// 等够 kTestDelayMs 的余量
constexpr int kWaitMs = 200;
/// 用于验证「计时不该触发」的场景：长到测试期间必然不会到期
constexpr int kNeverDelayMs = 60000;
}  // namespace

class TestAutoSaveGate : public QObject {
    Q_OBJECT

private slots:
    /// 目标：置脏广播一次、连续改动不重复广播、窗口内不落库
    void touch_marksDirtyOnceAndDefersSave() {
        int saves = 0;
        AutoSaveGate gate([&saves] { ++saves; return true; }, kTestDelayMs, this);
        QSignalSpy dirtySpy(&gate, &AutoSaveGate::dirtyChanged);

        QVERIFY(!gate.isDirty());
        gate.touch();
        gate.touch();

        QVERIFY(gate.isDirty());
        QCOMPARE(dirtySpy.count(), 1);
        QCOMPARE(dirtySpy.at(0).at(0).toBool(), true);
        QCOMPARE(saves, 0);
    }

    /// 目标：计时到期后只落库一次，脏标记归零并广播 false
    void timeout_savesOnceAndClearsDirty() {
        int saves = 0;
        AutoSaveGate gate([&saves] { ++saves; return true; }, kTestDelayMs, this);
        QSignalSpy dirtySpy(&gate, &AutoSaveGate::dirtyChanged);

        gate.touch();
        QTest::qWait(kWaitMs);

        QCOMPARE(saves, 1);
        QVERIFY(!gate.isDirty());
        QCOMPARE(dirtySpy.count(), 2);
        QCOMPARE(dirtySpy.at(1).at(0).toBool(), false);
    }

    /// 目标：没有待保存内容时 flush 什么都不做（不产生空写盘）
    void flush_withoutChangesDoesNothing() {
        int saves = 0;
        AutoSaveGate gate([&saves] { ++saves; return true; }, kNeverDelayMs, this);

        gate.flush();

        QCOMPARE(saves, 0);
        QVERIFY(!gate.isDirty());
    }

    /// 目标：flush 立即落库并停表，不会在之后补第二次
    void flush_savesImmediatelyAndStopsTimer() {
        int saves = 0;
        AutoSaveGate gate([&saves] { ++saves; return true; }, kNeverDelayMs, this);
        QSignalSpy dirtySpy(&gate, &AutoSaveGate::dirtyChanged);

        gate.touch();
        gate.flush();

        QCOMPARE(saves, 1);
        QVERIFY(!gate.isDirty());
        QCOMPARE(dirtySpy.count(), 2);

        QTest::qWait(50);
        QCOMPARE(saves, 1);
    }

    /// 目标：落库失败保留脏标记（等用户重试），成功后清脏
    void failedSave_keepsDirtyForRetry() {
        int saves = 0;
        bool succeed = false;
        AutoSaveGate gate([&] { ++saves; return succeed; }, kNeverDelayMs, this);
        QSignalSpy dirtySpy(&gate, &AutoSaveGate::dirtyChanged);

        gate.touch();
        gate.flush();

        QCOMPARE(saves, 1);
        QVERIFY(gate.isDirty());
        QCOMPARE(dirtySpy.count(), 1);  // 只广播过 true

        succeed = true;
        gate.flush();

        QCOMPARE(saves, 2);
        QVERIFY(!gate.isDirty());
        QCOMPARE(dirtySpy.count(), 2);
    }

    /// 目标：settle 停表清脏且不落库——草稿作废时不能把内容写回去
    void settle_discardsWithoutSaving() {
        int saves = 0;
        AutoSaveGate gate([&saves] { ++saves; return true; }, kTestDelayMs, this);
        QSignalSpy dirtySpy(&gate, &AutoSaveGate::dirtyChanged);

        gate.touch();
        gate.settle();

        QVERIFY(!gate.isDirty());
        QCOMPARE(dirtySpy.count(), 2);

        QTest::qWait(kWaitMs);
        QCOMPARE(saves, 0);
    }
};

QTEST_MAIN(TestAutoSaveGate)
#include "tst_config_auto_save_gate.moc"
