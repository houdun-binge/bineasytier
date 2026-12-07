/**
 * @file ConfigAutoSaveGate.cpp
 * @brief AutoSaveGate 实现：单次定时器 + 三点状态（清脏 / 置脏 / 落库）。
 */
#include "core/viewmodels/ConfigAutoSaveGate.h"

#include <utility>

namespace bineasytier::config_edit {

AutoSaveGate::AutoSaveGate(Saver saver, int delayMs, QObject *parent)
    : QObject(parent)
    , m_saver(std::move(saver))
{
    m_timer.setSingleShot(true);
    m_timer.setInterval(delayMs);
    connect(&m_timer, &QTimer::timeout, this, &AutoSaveGate::onTimeout);
}

bool AutoSaveGate::isDirty() const
{
    return m_dirty;
}

void AutoSaveGate::touch()
{
    if (!m_dirty) {
        m_dirty = true;
        emit dirtyChanged(true);
    }
    if (!m_timer.isActive())
        m_timer.start();
}

void AutoSaveGate::onTimeout()
{
    flush();
}

void AutoSaveGate::flush()
{
    if (!m_dirty)
        return;
    // 落库失败：保留脏标记与内存草稿，等下一次改动或显式 flush 再重试
    if (!m_saver || !m_saver())
        return;
    resetDirty();
}

void AutoSaveGate::settle()
{
    resetDirty();
}

void AutoSaveGate::resetDirty()
{
    m_timer.stop();
    if (!m_dirty)
        return;
    m_dirty = false;
    emit dirtyChanged(false);
}

}  // namespace bineasytier::config_edit
