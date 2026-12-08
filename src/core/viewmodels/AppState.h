/**
 * @file AppState.h
 * @brief 全局应用门面：错误通道 + 常用路径
 *
 * 只放「所有页面都要用、又不属于任何业务对象」的东西：
 * - errorOccurred：C++ 与 QML 都能往这里推错误，由提示层统一消费
 * - homeDirectory：文件对话框的起始目录
 *
 * 曾经还有一个 currentPage（导航状态），但页面切换实际由 MainV2.qml 自己的
 * 布局状态维护，该属性从无读写方，已删除——CONSTANT 属性也不必再假装会变。
 *
 * 所有权归属于 QQmlApplicationEngine（非 QGuiApplication），
 * 防止 app 析构时对 engine 子对象调用 delete 导致 double free。
 */
#pragma once
#include <QObject>
#include <QString>

/**
 * @brief 全局应用门面，QML 中通过 "AppState" 单例访问
 */
class AppState : public QObject {
    Q_OBJECT

    /// 用户主目录路径（构造时取值，之后不再变化，故为 CONSTANT）
    Q_PROPERTY(QString homeDirectory READ homeDirectory CONSTANT FINAL)

public:
    explicit AppState(QObject *parent = nullptr);

    /// 用户主目录（文件对话框的默认起始位置）
    QString homeDirectory() const;

    /// 向 UI 层推送一条全局错误消息（C++ 侧与 QML 侧共用同一入口）
    Q_INVOKABLE void showError(const QString &message);

signals:
    /// 全局错误发生，QML 监听后展示统一提示
    void errorOccurred(const QString &message);

private:
    const QString m_homeDirectory;
};
