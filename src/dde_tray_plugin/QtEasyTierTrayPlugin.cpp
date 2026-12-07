/** @file BinEasyTierTrayPlugin.cpp @brief DDE 托盘插件接口实现占位 */
#include "BinEasyTierTrayPlugin.h"

#include "TrayStatusService.h"
#include "TrayStatusWidget.h"

#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonObject>
#include <QLabel>
#include <QPixmap>
#include <QProcess>

#ifdef BINEASYTIER_DDE_TRAY_HAS_DTK
#include <DciIcon>
#endif

BinEasyTierTrayPlugin::BinEasyTierTrayPlugin(QObject *parent)
    : QObject(parent)
    , m_icon(new QLabel)
    , m_tips(new QLabel)
{
    m_icon->setFixedSize(16, 16);
    m_icon->setScaledContents(true);
}

BinEasyTierTrayPlugin::~BinEasyTierTrayPlugin()
{
    // 控件可能已被 loader 容器接管并销毁（reparent 后由容器删除），
    // 用 QPointer 判空避免双重释放
    if (m_popup)
        delete m_popup;
    if (m_tips)
        delete m_tips;
    if (m_icon)
        delete m_icon;
}

const QString BinEasyTierTrayPlugin::pluginName() const
{
    return QStringLiteral("bineasytier-dde-tray-plugin");
}

const QString BinEasyTierTrayPlugin::pluginDisplayName() const
{
    return tr("BinEasyTier 网络状态");
}

void BinEasyTierTrayPlugin::init(PluginProxyInterface *proxyInter)
{
    m_proxyInter = proxyInter;
    if (m_service)
        return;
    m_service = new TrayStatusService(QString(), this);
    m_popup = new TrayStatusWidget(m_service, nullptr);
    m_popup->setAttribute(Qt::WA_DeleteOnClose, false);
    connect(m_service, &TrayStatusService::snapshotChanged,
            this, &BinEasyTierTrayPlugin::updateIcon);
    m_proxyInter->itemAdded(this, QString::fromLatin1(kItemKey));
    updateIcon();
}

QWidget *BinEasyTierTrayPlugin::itemWidget(const QString &itemKey)
{
    return itemKey == QLatin1String(kItemKey) ? m_icon : nullptr;
}

QWidget *BinEasyTierTrayPlugin::itemTipsWidget(const QString &itemKey)
{
    if (itemKey != QLatin1String(kItemKey))
        return nullptr;
    const auto snapshot = m_service ? m_service->snapshot() : TrayStatusSnapshot{};
    int running = 0;
    int nodes = 0;
    for (const auto &instance : snapshot.instances) {
        if (instance.state == ConfigRunState::Running)
            ++running;
        if (instance.nodeCount)
            nodes += *instance.nodeCount;
    }
    m_tips->setText(tr("后端：%1，运行实例：%2 个，节点连接：%3 个")
                        .arg(snapshot.daemonState == DaemonClient::ConnectionState::Connected
                                 ? tr("已连接") : tr("未连接"))
                        .arg(running).arg(nodes));
    return m_tips;
}

QWidget *BinEasyTierTrayPlugin::itemPopupApplet(const QString &itemKey)
{
    return itemKey == QLatin1String(kItemKey) ? m_popup : nullptr;
}

const QString BinEasyTierTrayPlugin::itemContextMenu(const QString &itemKey)
{
    if (itemKey != QLatin1String(kItemKey))
        return {};
    const QVariantMap item{{QStringLiteral("itemId"), QString::fromLatin1(kOpenMainMenuId)},
                           {QStringLiteral("itemText"), tr("打开 BinEasyTier")},
                           {QStringLiteral("isCheckable"), false},
                           {QStringLiteral("isActive"), true},
                           {QStringLiteral("checked"), false}};
    return QString::fromUtf8(QJsonDocument(QJsonObject{
        {QStringLiteral("items"), QJsonArray{QJsonObject::fromVariantMap(item)}},
        {QStringLiteral("checkableMenu"), false},
        {QStringLiteral("singleCheck"), false}
    }).toJson());
}

void BinEasyTierTrayPlugin::invokedMenuItem(const QString &, const QString &menuId, bool)
{
    if (menuId == QLatin1String(kOpenMainMenuId))
        QProcess::startDetached(QStringLiteral("dde-am"), {QStringLiteral("bineasytier")});
}

Dock::PluginFlags BinEasyTierTrayPlugin::flags() const
{
    return Dock::PluginFlag::Type_Tray | Dock::PluginFlag::Attribute_CanSetting;
}

QIcon BinEasyTierTrayPlugin::icon(Dock::IconType, Dock::ThemeType) const
{
#ifdef BINEASYTIER_DDE_TRAY_HAS_DTK
    // 使用 DTK DciIcon 加载多尺寸 DCI 图标（含亮暗主题变体）
    return DciIcon(QStringLiteral(":/dde-tray/bineasytier.dci"));
#else
    return QIcon(QStringLiteral(":/dde-tray/bineasytier.png"));
#endif
}

void BinEasyTierTrayPlugin::refreshIcon(const QString &itemKey)
{
    if (itemKey == QLatin1String(kItemKey))
        updateIcon();
}

QString BinEasyTierTrayPlugin::message(const QString &message)
{
    const QJsonObject msg = QJsonDocument::fromJson(message.toUtf8()).object();
    if (msg.value(Dock::MSG_TYPE).toString() == Dock::MSG_GET_SUPPORT_FLAG) {
        return QString::fromUtf8(QJsonDocument(QJsonObject{
            {Dock::MSG_TYPE, Dock::MSG_GET_SUPPORT_FLAG},
            {Dock::MSG_DATA, QJsonObject{{Dock::MSG_SUPPORT_FLAG, true}}}
        }).toJson());
    }
    return QStringLiteral("{}");
}

void BinEasyTierTrayPlugin::updateIcon()
{
    if (!m_service)
        return;
    const auto snapshot = m_service->snapshot();
    QString path = QStringLiteral(":/dde-tray/bineasytier.png");
    if (snapshot.daemonState != DaemonClient::ConnectionState::Connected)
        path = QStringLiteral(":/dde-tray/bineasytier-red.png");
    else {
        for (const auto &instance : snapshot.instances) {
            if (instance.state == ConfigRunState::Running) {
                path = QStringLiteral(":/dde-tray/bineasytier-green.png");
                break;
            }
        }
    }
    m_icon->setPixmap(QPixmap(path));
    if (m_proxyInter)
        m_proxyInter->itemUpdate(this, QString::fromLatin1(kItemKey));
}
