/**
 * @file LogBus.cpp
 * @brief 日志总线实现：并发发布、环形回放、控制台渲染。
 *
 * 状态集中在一个函数内静态构造的 State 中，规避跨翻译单元的静态
 * 初始化顺序问题；析构顺序同样由 C++ 保证（最后构造的最先析构）。
 */
#include "log/LogBus.h"

#include <QDebug>
#include <QDateTime>
#include <QTextStream>

#include <atomic>
#include <mutex>
#include <shared_mutex>
#include <vector>

namespace bineasytier::log {
namespace {

constexpr int kDefaultHistoryCapacity = 512;

/**
 * @brief 总线内部状态。
 *
 * 锁的划分刻意分开：taps 用 shared_mutex 支持"发布频繁、挂接稀少"的读多写少；
 * history 与 taps 共用一把读锁即可，因为回放本身不频繁。
 */
struct State
{
    State()
    {
        // 必须预分配：head 从 0 开始，pushHistory 会直接按下标写入。
        // 漏掉这一步会在第一条日志上就越界（vector 为空但 capacity>0）。
        ring.resize(static_cast<size_t>(capacity));
    }

    mutable std::shared_mutex mutex;
    std::vector<Tap *> taps;

    // 环形缓冲区：capacity 固定，size 增长到 capacity 后开始覆盖 head
    std::vector<Record> ring;
    int capacity = kDefaultHistoryCapacity;
    int head = 0;
    int size = 0;

    std::atomic<int> threshold{static_cast<int>(Severity::Warning)};
    std::atomic<bool> console{true};
    std::atomic<quint64> seq{0};
};

State &state()
{
    static State s;
    return s;
}

/** @brief 把缓冲区改造成新容量，尽力保留最近的记录。 */
void resizeRing(State &s, int capacity)
{
    // 调用方已持有写锁。先按旧布局取出"最近的 keep 条"，再重建存储，
    // 避免直接在旧 ring 上做原地搬移时把 head/size 的关系搞乱。
    const int keep = capacity > 0 ? qMin(s.size, capacity) : 0;
    std::vector<Record> kept;
    if (keep > 0) {
        kept.reserve(static_cast<size_t>(keep));
        const int start = (s.head - s.size + s.capacity) % s.capacity;
        for (int i = 0; i < keep; ++i) {
            const int idx = (start + s.size - keep + i) % s.capacity;
            kept.push_back(s.ring[static_cast<size_t>(idx)]);
        }
    }

    s.capacity = qMax(capacity, 0);
    s.ring.assign(static_cast<size_t>(s.capacity), Record{});
    s.size = keep;
    for (int i = 0; i < keep; ++i) {
        s.ring[static_cast<size_t>(i)] = kept[static_cast<size_t>(i)];
    }
    s.head = s.capacity > 0 ? keep % s.capacity : 0;
}

/** @brief 写入环形缓冲区，必要时覆盖最旧记录。 */
void pushHistory(State &s, const Record &record)
{
    if (s.capacity <= 0) {
        return;
    }
    std::unique_lock lock(s.mutex);
    s.ring[static_cast<size_t>(s.head)] = record;
    s.head = (s.head + 1) % s.capacity;
    if (s.size < s.capacity) {
        ++s.size;
    }
}

/**
 * @brief 控制台渲染。
 *
 * 不经过 Qt 的分类日志宏，而是直接写 stderr —— 这样即使应用以
 * windows 子系统启动、qInfo 被吞掉，重定向到文件时仍能拿到完整输出。
 */
void renderToConsole(const Record &record)
{
    QTextStream stream(stderr);
    stream << record.toConsoleLine() << Qt::endl;
}

} // namespace

// ---- Record / 枚举映射 --------------------------------------------------

QString severityName(Severity severity)
{
    switch (severity) {
    case Severity::Debug:
        return QStringLiteral("debug");
    case Severity::Info:
        return QStringLiteral("info");
    case Severity::Warning:
        return QStringLiteral("warn");
    case Severity::Error:
        return QStringLiteral("error");
    case Severity::Silent:
        return QStringLiteral("off");
    }
    return QStringLiteral("info");
}

Severity severityFromLegacy(int raw)
{
    switch (raw) {
    case -1:
        return Severity::Debug;
    case 0:
        return Severity::Info;
    case 1:
        return Severity::Warning;
    case 2:
        return Severity::Error;
    default:
        // 历史"关闭"档与任何越界值都按关闭处理，避免误开大量日志
        return Severity::Silent;
    }
}

QString channelName(Channel channel)
{
    switch (channel) {
    case Channel::Core:
        return QStringLiteral("core");
    case Channel::Config:
        return QStringLiteral("config");
    case Channel::Runtime:
        return QStringLiteral("runtime");
    case Channel::Daemon:
        return QStringLiteral("daemon");
    case Channel::Storage:
        return QStringLiteral("storage");
    case Channel::Platform:
        return QStringLiteral("platform");
    case Channel::Settings:
        return QStringLiteral("settings");
    case Channel::Update:
        return QStringLiteral("update");
    }
    return QStringLiteral("core");
}

Channel channelFromName(const QString &name)
{
    static const struct
    {
        const char *key;
        Channel value;
    } table[] = {
        {"core", Channel::Core},     {"config", Channel::Config},
        {"runtime", Channel::Runtime}, {"daemon", Channel::Daemon},
        {"storage", Channel::Storage}, {"platform", Channel::Platform},
        {"settings", Channel::Settings}, {"update", Channel::Update},
    };
    const QString lowered = name.trimmed().toLower();
    for (const auto &row : table) {
        if (lowered == QLatin1String(row.key)) {
            return row.value;
        }
    }
    return Channel::Core;
}

QString Record::toConsoleLine() const
{
    const QString stamp = QDateTime::fromMSecsSinceEpoch(epochMs).toString(QStringLiteral("HH:mm:ss.zzz"));
    const QString level = severityName(severity).leftJustified(5).toUpper();
    const QString origin = tag.isEmpty() ? channelName(channel) : channelName(channel) + QLatin1Char('/') + tag;
    return QStringLiteral("%1 %2 [%3] %4").arg(stamp, level, origin, text);
}

// ---- Scope --------------------------------------------------------------

Scope::Scope(Tap *tap)
    : m_tap(tap)
{
    if (m_tap) {
        bus::attach(m_tap);
    }
}

Scope::~Scope()
{
    detach();
}

Scope::Scope(Scope &&other) noexcept
    : m_tap(other.m_tap)
{
    other.m_tap = nullptr;
}

Scope &Scope::operator=(Scope &&other) noexcept
{
    if (this != &other) {
        detach();
        m_tap = other.m_tap;
        other.m_tap = nullptr;
    }
    return *this;
}

void Scope::detach()
{
    if (m_tap) {
        bus::detach(m_tap);
        m_tap = nullptr;
    }
}

// ---- 总线 ---------------------------------------------------------------

namespace bus {

void setThreshold(Severity threshold)
{
    state().threshold.store(static_cast<int>(threshold), std::memory_order_relaxed);
}

Severity threshold()
{
    return static_cast<Severity>(state().threshold.load(std::memory_order_relaxed));
}

bool accepts(Severity severity)
{
    const int current = state().threshold.load(std::memory_order_relaxed);
    if (current >= static_cast<int>(Severity::Silent)) {
        return false;
    }
    return static_cast<int>(severity) >= current;
}

void attach(Tap *tap)
{
    if (!tap) {
        return;
    }
    State &s = state();
    std::unique_lock lock(s.mutex);
    for (Tap *existing : s.taps) {
        if (existing == tap) {
            return;
        }
    }
    s.taps.push_back(tap);
}

void detach(Tap *tap)
{
    if (!tap) {
        return;
    }
    State &s = state();
    std::unique_lock lock(s.mutex);
    for (auto it = s.taps.begin(); it != s.taps.end(); ++it) {
        if (*it == tap) {
            s.taps.erase(it);
            return;
        }
    }
}

void clearTaps()
{
    State &s = state();
    std::unique_lock lock(s.mutex);
    s.taps.clear();
}

int tapCount()
{
    State &s = state();
    std::shared_lock lock(s.mutex);
    return static_cast<int>(s.taps.size());
}

void publish(Severity severity, Channel channel, const QString &text, const QString &tag)
{
    if (!accepts(severity)) {
        return;
    }

    State &s = state();
    Record record;
    record.severity = severity;
    record.channel = channel;
    record.text = text;
    record.tag = tag;
    record.epochMs = QDateTime::currentMSecsSinceEpoch();
    record.seq = s.seq.fetch_add(1, std::memory_order_relaxed) + 1;

    if (s.console.load(std::memory_order_relaxed)) {
        renderToConsole(record);
    }

    pushHistory(s, record);

    // 快照后释放锁再回调：Tap 内部再次写日志不会自锁
    std::vector<Tap *> snapshot;
    {
        std::shared_lock lock(s.mutex);
        snapshot = s.taps;
    }
    for (Tap *tap : snapshot) {
        if (tap) {
            tap->onRecord(record);
        }
    }
}

QVector<Record> recent(int limit)
{
    State &s = state();
    std::shared_lock lock(s.mutex);
    if (limit <= 0 || s.size == 0 || s.capacity <= 0) {
        return {};
    }
    const int take = qMin(limit, s.size);
    QVector<Record> out;
    out.reserve(take);
    const int start = (s.head - take + s.capacity) % s.capacity;
    for (int i = 0; i < take; ++i) {
        out.append(s.ring[static_cast<size_t>((start + i) % s.capacity)]);
    }
    return out;
}

void setHistoryCapacity(int capacity)
{
    State &s = state();
    std::unique_lock lock(s.mutex);
    const int next = qMax(0, capacity);
    if (next == s.capacity) {
        return;
    }
    resizeRing(s, next);
}

quint64 publishedCount()
{
    return state().seq.load(std::memory_order_relaxed);
}

void setConsoleEnabled(bool enabled)
{
    state().console.store(enabled, std::memory_order_relaxed);
}

bool consoleEnabled()
{
    return state().console.load(std::memory_order_relaxed);
}

void clearHistory()
{
    State &s = state();
    std::unique_lock lock(s.mutex);
    s.head = 0;
    s.size = 0;
    std::fill(s.ring.begin(), s.ring.end(), Record{});
}

} // namespace bus
} // namespace bineasytier::log
