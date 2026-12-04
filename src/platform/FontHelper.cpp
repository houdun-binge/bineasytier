/**
 * @file FontHelper.cpp
 * @brief FontHelper 实现
 */
#include "platform/FontHelper.h"

#include <QFontDatabase>

FontHelper::FontHelper(QObject *parent)
    : QObject(parent)
{
}

QFont FontHelper::smallFont() const
{
    if (!m_smallFont)
        m_smallFont = QFontDatabase::systemFont(QFontDatabase::SmallestReadableFont);
    return *m_smallFont;
}
