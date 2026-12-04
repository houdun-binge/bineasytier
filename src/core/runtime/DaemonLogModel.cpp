/**
 * @file DaemonLogModel.cpp
 * @brief daemon 事件日志列表模型实现
 */
#include "core/runtime/DaemonLogModel.h"

#include <QStringList>
#include <QVariantMap>

namespace {

constexpr char kFieldRawTimestamp[] = "rawTimestamp";
constexpr char kFieldTimestamp[] = "timestamp";
constexpr char kFieldMessage[] = "message";

/// 列表与纯文本共用同一行格式，避免两处漂移
QString displayLine(const DaemonLogItem &item)
{
    return QStringLiteral("[%1] %2").arg(item.timestamp, item.message);
}

} // namespace

DaemonLogModel::DaemonLogModel(QObject *parent)
    : ItemListModel(parent)
{
}

QString DaemonLogModel::formatEntries(const QVariantList &entries)
{
    // 复用列表行的展示格式，导出文本与界面所见一致
    QString text;
    for (const QVariant &entry : entries) {
        const QVariantMap map = entry.toMap();
        text += QStringLiteral("[%1] %2\n")
                    .arg(map.value(QLatin1String(kFieldTimestamp)).toString(),
                         map.value(QLatin1String(kFieldMessage)).toString());
    }
    return text;
}

QVariant DaemonLogModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= items().size())
        return {};

    const auto &item = items().at(index.row());
    switch (role) {
    case TimestampRole: return item.timestamp;
    case RawTimestampRole: return item.rawTimestamp;
    case MessageRole: return item.message;
    case DisplayTextRole: return displayLine(item);
    default: return {};
    }
}

QHash<int, QByteArray> DaemonLogModel::roleNames() const
{
    return {
        {TimestampRole, "timestamp"},
        {RawTimestampRole, "rawTimestamp"},
        {MessageRole, "message"},
        {DisplayTextRole, "displayText"},
    };
}

QString DaemonLogModel::plainText() const
{
    if (!m_plainTextDirty)
        return m_plainText;

    QStringList lines;
    lines.reserve(items().size());
    for (const DaemonLogItem &item : items())
        lines.append(displayLine(item));

    m_plainText = lines.join(QLatin1Char('\n'));
    m_plainTextDirty = false;
    return m_plainText;
}

void DaemonLogModel::setItems(const QList<DaemonLogItem> &items)
{
    replaceAll(items);
}

void DaemonLogModel::itemsReplaced(int previousCount)
{
    m_plainTextDirty = true;
    if (previousCount != count())
        emit countChanged();
    emit plainTextChanged();
}

void DaemonLogModel::setFromVariantList(const QVariantList &items)
{
    QList<DaemonLogItem> converted;
    converted.reserve(items.size());
    for (const QVariant &value : items) {
        const QVariantMap map = value.toMap();
        DaemonLogItem item;
        item.rawTimestamp = map.value(QLatin1String(kFieldRawTimestamp)).toString();
        item.timestamp = map.value(QLatin1String(kFieldTimestamp)).toString();
        item.message = map.value(QLatin1String(kFieldMessage)).toString();
        converted.append(item);
    }
    setItems(converted);
}
