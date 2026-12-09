/**
 * @file QmlSingletonRegistrar.cpp
 * @brief QML 单例注册实现
 *
 * 统一把 AppServices 预创建的对象注册为 QML 单例：所有权留在 C++（CppOwnership），
 * QML 侧通过 import BinEasyTier 直接按名字访问。
 */
#include "QmlSingletonRegistrar.h"

#include "AppServices.h"
#include "ClipboardConfigWatcher.h"
#include "LanguageController.h"
#include "core/settings/DangerousOperationService.h"
#include "core/nettools/NodeLatencyTester.h"
#include "core/runtime/VpnRuntimeService.h"
#include "platform/FontHelper.h"
#include "core/viewmodels/AppState.h"
#include "core/viewmodels/ConfigEditorViewModel.h"
#include "core/viewmodels/ConfigFilterProxyModel.h"
#include "core/viewmodels/ConfigListModel.h"
#include "core/viewmodels/credential/CredentialViewModel.h"
#include "core/viewmodels/FavoriteNodeViewModel.h"
#include "core/viewmodels/LogViewModel.h"
#include "core/viewmodels/SettingsViewModel.h"
#include "core/viewmodels/nodes/ImportNodesViewModel.h"
#include "core/viewmodels/runtime/BackendStatusViewModel.h"
#include "core/viewmodels/runtime/NetworkPageViewModel.h"

#include <QDebug>
#include <QQmlApplicationEngine>

namespace {

constexpr char kModuleUri[] = "BinEasyTier";
constexpr int kModuleMajor = 1;
constexpr int kModuleMinor = 0;

/**
 * @brief 将已有 C++ 对象注册为 QML 单例
 * @tparam T     对象的静态类型（决定 QML 侧看到的属性表）
 * @param name   在 QML 中使用的单例名称
 * @param object 已创建的 C++ 对象指针
 *
 * 空指针不再静默注册：缺服务的 QML 属性访问会得到 undefined 而不是明确的
 * 注册缺失，排查成本极高，这里直接告警并跳过。
 */
template <typename T>
void registerPrecreatedSingleton(const char *name, T *object)
{
    if (!object) {
        qWarning() << "QmlSingletonRegistrar: 单例对象为空，跳过注册" << name;
        return;
    }

    // QML 引擎清理时不得 delete：对象由 AppServices 持有
    QQmlEngine::setObjectOwnership(object, QQmlEngine::CppOwnership);
    qmlRegisterSingletonInstance<T>(kModuleUri, kModuleMajor, kModuleMinor, name, object);
}

} // namespace

void registerQmlSingletons(QQmlApplicationEngine &, AppServices &services)
{
    registerPrecreatedSingleton("AppState", services.appState());
    registerPrecreatedSingleton("ConfigListModel", services.configListModel());
    // 总览页关键字 / 状态 / 标签过滤
    registerPrecreatedSingleton("ConfigFilterProxyModel", services.configFilterProxyModel());
    registerPrecreatedSingleton("ConfigEditorViewModel", services.configEditorViewModel());
    // 网络页综合视图：启停、节点、日志
    registerPrecreatedSingleton("NetworkPageViewModel", services.networkPageViewModel());
    registerPrecreatedSingleton("SettingsViewModel", services.settingsViewModel());
    registerPrecreatedSingleton("FavoriteNodeViewModel", services.favoriteNodeViewModel());
    // 从收藏节点导入（不再内置公共节点）
    registerPrecreatedSingleton("ImportNodesViewModel", services.importNodesViewModel());
    // TCP 拨测
    registerPrecreatedSingleton("NodeLatencyTester", services.nodeLatencyTester());
    registerPrecreatedSingleton("LogViewModel", services.logViewModel());
    registerPrecreatedSingleton("BackendStatusViewModel", services.backendStatusViewModel());
    registerPrecreatedSingleton("VpnRuntimeService", services.vpnRuntimeService());
    registerPrecreatedSingleton("CredentialViewModel", services.credentialViewModel());
    // 注册名沿用 DangerousOperationViewModel：QML 侧既有引用不改
    registerPrecreatedSingleton("DangerousOperationViewModel", services.dangerousOperationService());
    registerPrecreatedSingleton("FontHelper", services.fontHelper());
    registerPrecreatedSingleton("LanguageController", services.languageController());
    // 剪贴板分享链接检测：QML 侧监听 configDetected 弹确认框
    registerPrecreatedSingleton("ClipboardConfigWatcher", services.clipboardConfigWatcher());
}
