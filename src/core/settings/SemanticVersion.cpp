/**
 * @file SemanticVersion.cpp
 * @brief 语义化版本号比较实现
 */
#include "SemanticVersion.h"

#include <QList>
#include <QLatin1Char>

namespace {

/// 将版本号拆分为数字段列表；忽略前缀字母与预发布后缀
QList<int> versionParts(const QString &raw)
{
    QString version = raw.trimmed();
    int i = 0;
    while (i < version.size() && !version.at(i).isDigit())
        ++i;
    version = version.mid(i);
    const int dash = version.indexOf(QLatin1Char('-'));
    if (dash >= 0)
        version = version.left(dash);

    QList<int> parts;
    const QStringList segments = version.split(QLatin1Char('.'));
    for (const QString &segment : segments) {
        bool ok = false;
        const int number = segment.toInt(&ok);
        parts.append(ok ? number : 0);
    }
    return parts;
}

} // namespace

namespace bineasytier::update {

int compareVersions(const QString &a, const QString &b)
{
    const QList<int> partsA = versionParts(a);
    const QList<int> partsB = versionParts(b);
    const int count = qMax(partsA.size(), partsB.size());
    for (int i = 0; i < count; ++i) {
        const int x = i < partsA.size() ? partsA.at(i) : 0;
        const int y = i < partsB.size() ? partsB.at(i) : 0;
        if (x != y)
            return x < y ? -1 : 1;
    }
    return 0;
}

} // namespace bineasytier::update
