/**
 * @file FontHelper.h
 * @brief 系统字体的 QML 侧统一入口
 *
 * 目的是让 QML 不硬编码字号：不同桌面环境（KDE 小字、GNOME 缩放）对
 * 「小号字」的定义差异很大，统一取 QFontDatabase 的系统值最稳妥。
 *
 * 所有权注意：注册为 QML 单例时必须把 QQmlApplicationEngine 作为父对象，
 * 否则 QGuiApplication 析构时会二次删除 engine 的子对象。
 */
#pragma once

#include <QFont>
#include <QObject>

#include <optional>

class FontHelper : public QObject {
    Q_OBJECT

    /// 系统设置中的小号字体，对应 QFontDatabase::SmallestReadableFont。
    /// CONSTANT 表示运行期不变，与下方的取值缓存保持一致。
    Q_PROPERTY(QFont smallFont READ smallFont CONSTANT FINAL)

public:
    explicit FontHelper(QObject *parent = nullptr);

    /// 取系统最小可读字体；首次访问时向 QFontDatabase 询问，之后直接返回缓存
    QFont smallFont() const;

private:
    /// 惰性缓存：构造期可能早于 QGuiApplication 完成初始化，故不在构造函数里取值
    mutable std::optional<QFont> m_smallFont;
};
