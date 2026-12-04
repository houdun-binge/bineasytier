/**
 * @file LogViewModel.cpp
 * @brief LogViewModel 实现
 *
 * 监听 LogRepository 的 logInserted / logsCleared 信号整表重载，保持 QML 视图与
 * 数据库同步。字段格式化（时间、级别、带上下文前缀的正文）是纯函数，集中在
 * 文件头，方便逐条断言而不必构造模型。
 */
#include "LogViewModel.h"

#include "sqlite_repository/LogRepository.h"

#include <QDateTime>

namespace {

/// 级别 → QML 侧使用的字符串。历史上一直只有这三个值，其它级别一律 unknown，
/// 这样 QML 的颜色映射不必为新增级别准备默认分支。
struct LevelLabel {
    LogLevel level;
    const char *text;
};

constexpr LevelLabel kLevelLabels[] = {
    {LogLevel::Info, "info"},
    {LogLevel::Warning, "warning"},
    {LogLevel::Error, "error"},
};

QString levelText(LogLevel level)
{
    for (const LevelLabel &label : kLevelLabels) {
        if (label.level == level)
            return QString::fromLatin1(label.text);
    }
    return QStringLiteral("unknown");
}

QString timestampText(qint64 msecsSinceEpoch)
{
    return QDateTime::fromMSecsSinceEpoch(msecsSinceEpoch).toString(QStringLiteral("yyyy-MM-dd hh:mm:ss"));
}

/// 有上下文时以 "[Context] message" 展示，无上下文则只显示正文
QString messageText(const LogEntry &entry)
{
    if (entry.context.isEmpty())
        return entry.message;
    return QStringLiteral("[%1] %2").arg(entry.context, entry.message);
}

}  // namespace

LogViewModel::LogViewModel(LogRepository *repo, QObject *parent)
    : ItemListModel<LogEntry>(parent)
    , m_repo(repo)
{
    if (!m_repo)
        return;

    // 仓库是唯一写入方：插入与清空都只需重载一次可见窗口
    connect(m_repo, &LogRepository::logInserted, this, &LogViewModel::loadLogs);
    connect(m_repo, &LogRepository::logsCleared, this, &LogViewModel::loadLogs);
    loadLogs();
}

QVariant LogViewModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= items().size())
        return {};

    const LogEntry &entry = items().at(index.row());
    switch (role) {
    case TimestampRole:
        return timestampText(entry.timestamp);
    case LevelRole:
        return levelText(entry.level);
    case MessageRole:
        return messageText(entry);
    case ContextRole:
        return entry.context;
    case Qt::DisplayRole:
        return entry.message;
    default:
        return {};
    }
}

QHash<int, QByteArray> LogViewModel::roleNames() const
{
    return {
        {TimestampRole, "timestamp"},
        {LevelRole, "level"},
        {MessageRole, "message"},
        {ContextRole, "context"},
    };
}

void LogViewModel::loadLogs()
{
    // 只取展示窗口内的条数：QML 列表本就不做分页，多读的行只占内存
    replaceAll(m_repo ? m_repo->loadRecent(m_maxEntries) : QList<LogEntry>{});
}

void LogViewModel::itemsReplaced(int previousCount)
{
    if (previousCount != count())
        emit countChanged();
}

void LogViewModel::setMaxEntries(int maxEntries)
{
    const int normalized = qMax(1, maxEntries);
    if (m_maxEntries == normalized)
        return;

    m_maxEntries = normalized;
    // 上限变化后立即按新上限重载，把多余的内存日志对象释放掉
    loadLogs();
}

int LogViewModel::maxEntries() const
{
    return m_maxEntries;
}

bool LogViewModel::clearLogs()
{
    return m_repo && m_repo->clearAll();
}
