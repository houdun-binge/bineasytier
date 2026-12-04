/**
 * @file AppState.cpp
 * @brief AppState 实现：主目录取值 + 错误信号转发。
 */
#include "AppState.h"

#include <QStandardPaths>

AppState::AppState(QObject *parent)
    : QObject(parent)
    , m_homeDirectory(QStandardPaths::writableLocation(QStandardPaths::HomeLocation))
{
}

QString AppState::homeDirectory() const
{
    return m_homeDirectory;
}

void AppState::showError(const QString &message)
{
    // 纯转发：本类不决定「怎么显示」，只保证「所有错误走同一条路」
    emit errorOccurred(message);
}
