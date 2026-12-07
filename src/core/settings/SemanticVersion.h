/**
 * @file SemanticVersion.h
 * @brief 语义化版本号比较（纯函数）
 *
 * 解析规则：跳过前缀字母（如 v），截断预发布后缀（- 后内容），
 * 按 '.' 分段逐段数值比较，缺段补 0。
 */
#pragma once

#include <QString>

namespace bineasytier::update {

/// 返回 1 表示 a > b，-1 表示 a < b，0 表示相等
int compareVersions(const QString &a, const QString &b);

} // namespace bineasytier::update
