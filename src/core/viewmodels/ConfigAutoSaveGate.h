/**
 * @file ConfigAutoSaveGate.h
 * @brief 编辑期的「脏标记 + 防抖计时 + 落库回调」闸门。
 *
 * 配置编辑器有 47 个字段 setter，原先每个都要重复三件事：置脏、发状态信号、
 * 启动防抖定时器。把这三件事收进本类后，setter 只剩「赋值 → touch()」。
 *
 * 与 QTimer 直接嵌在 ViewModel 里的区别：
 * - 脏标记的 false ↔ true 变化由本类统一广播，外部不必自己判重
 * - 落库结果（成功/失败）由 Saver 回传，失败时脏标记保留，下次改动再试
 * - 不持有业务数据，因此可脱离 ViewModel 单独构造验证
 */
#pragma once

#include <QObject>
#include <QTimer>

#include <functional>

namespace bineasytier::config_edit {

/**
 * @brief 防抖自动保存闸门。
 *
 * 典型用法：
 * @code
 *   AutoSaveGate gate([this] { return save(); });
 *   connect(&gate, &AutoSaveGate::dirtyChanged, this, &X::dirtyChanged);
 *   gate.touch();    // 字段改动后调用
 *   gate.flush();    // 切换/退出前调用，立即落库
 * @endcode
 */
class AutoSaveGate : public QObject {
    Q_OBJECT

public:
    /// 落库回调：返回 true 表示已写入仓库；返回 false 时脏标记保留
    using Saver = std::function<bool()>;

    /// 默认防抖间隔（毫秒）：停止编辑约 300ms 后落库
    static constexpr int kDefaultDelayMs = 300;

    explicit AutoSaveGate(Saver saver, int delayMs = kDefaultDelayMs, QObject *parent = nullptr);

    /// 当前是否有尚未落库的改动
    bool isDirty() const;

    /**
     * @brief 记录一次字段改动：置脏并启动防抖计时。
     *
     * 计时窗口从**首次**改动开始，窗口内的后续改动合并进同一次落库，
     * 不因为连续输入而无限推迟——避免长时间编辑时一次都不写盘。
     */
    void touch();

    /// 立即落库待保存内容；无待保存内容时什么都不做
    void flush();

    /// 外部已完成落库（或草稿作废）：清脏并停表，不触发落库
    void settle();

signals:
    /// 脏标记变化（只在真正的状态翻转时发射）
    void dirtyChanged(bool dirty);

private:
    void onTimeout();

    /// 停表并清脏；状态确有变化时才广播
    void resetDirty();

    Saver m_saver;
    QTimer m_timer;
    bool m_dirty = false;
};

}  // namespace bineasytier::config_edit
