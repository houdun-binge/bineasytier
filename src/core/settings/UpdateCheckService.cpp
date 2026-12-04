/** @file UpdateCheckService.cpp @brief Gitee 版本更新检查与安装包下载实现 */
#include "UpdateCheckService.h"

#include "log/LogBus.h"

#include <QDateTime>
#include <QDesktopServices>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFont>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QLabel>
#include <QMessageBox>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QProcess>
#include <QProgressDialog>
#include <QPushButton>
#include <QStandardPaths>
#include <QTextBrowser>
#include <QTimer>
#include <QUrl>
#include <QUrlQuery>
#include <QVBoxLayout>

#include <utility>

namespace {

// Gitee 仓库作为唯一的更新数据源。清单文件放在仓库根目录，
// 通过 raw 地址读取，便于发版时与代码一起维护。
constexpr char kRepoUrl[] = "https://gitee.com/Ru_Liu/binet";
constexpr char kManifestUrl[] = "https://gitee.com/Ru_Liu/binet/raw/master/update.json";
constexpr char kReleasesApiUrl[] = "https://gitee.com/api/v5/repos/Ru_Liu/binet/releases?per_page=30";
constexpr char kUserAgent[] = "BinEasyTier-Updater";

// 将版本号拆分为数字段列表，便于逐段比较；忽略前缀字母与预发布后缀。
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

// 语义化版本比较：返回 1 表示 a > b，-1 表示 a < b，0 表示相等。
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

// 统一构造请求：带 UA、禁用缓存、允许安全重定向（Gitee 下载会跳转到 CDN）
QNetworkRequest makeRequest(const QUrl &url)
{
    QNetworkRequest request(url);
    request.setHeader(QNetworkRequest::UserAgentHeader, QString::fromLatin1(kUserAgent));
    request.setAttribute(QNetworkRequest::CacheLoadControlAttribute, QNetworkRequest::AlwaysNetwork);
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    return request;
}

QString humanSize(qint64 bytes)
{
    if (bytes <= 0)
        return QString();
    const double mb = static_cast<double>(bytes) / (1024.0 * 1024.0);
    return QStringLiteral("%1 MB").arg(mb, 0, 'f', 1);
}

} // namespace

UpdateCheckService::UpdateCheckService(QObject *parent)
    : QObject(parent)
    , m_networkAccessManager(new QNetworkAccessManager(this))
{
}

QString UpdateCheckService::platformKey()
{
#if defined(Q_OS_WIN)
    return QStringLiteral("windows-x64");
#elif defined(Q_OS_MACOS)
    return QStringLiteral("macos");
#elif defined(Q_OS_LINUX)
    return QStringLiteral("linux-x64");
#else
    return QStringLiteral("unknown");
#endif
}

// 只认应用自身发版：tag 必须以数字或 v+数字开头，
// 以排除 server-bin-v2.6.4 这类内核资源发布。
bool UpdateCheckService::isAppReleaseTag(const QString &tag)
{
    const QString trimmed = tag.trimmed();
    if (trimmed.isEmpty())
        return false;
    QString rest = trimmed;
    if (rest.startsWith(QLatin1Char('v')) || rest.startsWith(QLatin1Char('V')))
        rest = rest.mid(1);
    return !rest.isEmpty() && rest.at(0).isDigit();
}

void UpdateCheckService::checkLatestRelease(const QString &currentVersion, bool notifyWhenUpToDate)
{
    fetchManifest(currentVersion, notifyWhenUpToDate);
}

void UpdateCheckService::fetchManifest(const QString &currentVersion, bool notifyWhenUpToDate)
{
    // 加时间戳绕开 CDN / 本地缓存，保证发版后能立刻读到新清单
    QUrl url(QString::fromLatin1(kManifestUrl));
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("t"), QString::number(QDateTime::currentMSecsSinceEpoch()));
    url.setQuery(query);

    QNetworkReply *reply = m_networkAccessManager->get(makeRequest(url));
    connect(reply, &QNetworkReply::finished, this, [this, reply, currentVersion, notifyWhenUpToDate] {
        handleManifestReply(reply, currentVersion, notifyWhenUpToDate);
    });
}

void UpdateCheckService::handleManifestReply(QNetworkReply *reply, const QString &currentVersion,
                                             bool notifyWhenUpToDate)
{
    const QNetworkReply::NetworkError error = reply->error();
    const QByteArray payload = (error == QNetworkReply::NoError) ? reply->readAll() : QByteArray();
    reply->deleteLater();

    if (!payload.isEmpty()) {
        bool ok = false;
        const UpdateInfo info = parseManifest(payload, &ok);
        if (ok) {
            finishCheck(info, currentVersion, notifyWhenUpToDate);
            return;
        }
        binet::log::warning(binet::log::Channel::Update, QStringLiteral("更新清单解析失败，回退到 Gitee releases"), "UpdateCheck");
    } else {
        binet::log::warning(binet::log::Channel::Update, QStringLiteral("更新清单读取失败（%1），回退到 Gitee releases")
                                  .arg(error == QNetworkReply::NoError ? QStringLiteral("空内容")
                                                                       : reply->errorString()), "UpdateCheck");
    }

    // 清单缺失或格式不符时回退到 releases API，避免单点失效导致完全无法检查更新
    fetchReleasesFallback(currentVersion, notifyWhenUpToDate);
}

void UpdateCheckService::fetchReleasesFallback(const QString &currentVersion, bool notifyWhenUpToDate)
{
    QNetworkReply *reply =
        m_networkAccessManager->get(makeRequest(QUrl(QString::fromLatin1(kReleasesApiUrl))));
    connect(reply, &QNetworkReply::finished, this, [this, reply, currentVersion, notifyWhenUpToDate] {
        handleReleasesReply(reply, currentVersion, notifyWhenUpToDate);
    });
}

void UpdateCheckService::handleReleasesReply(QNetworkReply *reply, const QString &currentVersion,
                                             bool notifyWhenUpToDate)
{
    const QString errorString = reply->errorString();
    const QByteArray payload = (reply->error() == QNetworkReply::NoError) ? reply->readAll() : QByteArray();
    reply->deleteLater();

    if (payload.isEmpty()) {
        failCheck(tr("检查更新失败：%1").arg(errorString), notifyWhenUpToDate);
        return;
    }

    QJsonParseError parseError;
    const QJsonDocument doc = QJsonDocument::fromJson(payload, &parseError);
    if (parseError.error != QJsonParseError::NoError || !doc.isArray()) {
        failCheck(tr("检查更新失败：无法解析服务器返回的数据"), notifyWhenUpToDate);
        return;
    }

    // 在所有应用发版中挑版本号最高的一个
    UpdateInfo best;
    bool found = false;
    const QJsonArray releases = doc.array();
    for (const QJsonValue &value : releases) {
        const QJsonObject obj = value.toObject();
        const QString tag = obj.value(QStringLiteral("tag_name")).toString().trimmed();
        if (!isAppReleaseTag(tag))
            continue;

        if (found && compareVersions(tag, best.latestVersion) <= 0)
            continue;

        best = UpdateInfo();
        best.latestVersion = tag;
        best.title = obj.value(QStringLiteral("name")).toString();
        best.body = obj.value(QStringLiteral("body")).toString();
        best.releaseUrl = QStringLiteral("%1/releases/tag/%2").arg(QString::fromLatin1(kRepoUrl), tag);

        const QJsonArray assets = obj.value(QStringLiteral("assets")).toArray();
        for (const QJsonValue &assetValue : assets) {
            const QJsonObject assetObj = assetValue.toObject();
            const QString name = assetObj.value(QStringLiteral("name")).toString();
            const QString url = assetObj.value(QStringLiteral("browser_download_url")).toString();
            if (url.isEmpty())
                continue;

            UpdateAsset asset;
            asset.name = name;
            asset.url = url;
            asset.platform = platformKey();
            asset.kind = name.endsWith(QStringLiteral(".exe"), Qt::CaseInsensitive)
                             ? QStringLiteral("setup")
                             : QStringLiteral("other");
            best.assets.append(asset);
            if (best.downloadUrl.isEmpty()
                && name.endsWith(QStringLiteral(".exe"), Qt::CaseInsensitive)) {
                best.downloadUrl = url;
            }
        }
        found = true;
    }

    if (!found) {
        failCheck(tr("Gitee 仓库中暂未找到应用发布版本"), notifyWhenUpToDate);
        return;
    }

    finishCheck(best, currentVersion, notifyWhenUpToDate);
}

UpdateCheckService::UpdateInfo UpdateCheckService::parseManifest(const QByteArray &payload, bool *ok)
{
    UpdateInfo info;
    if (ok)
        *ok = false;

    QJsonParseError parseError;
    const QJsonDocument doc = QJsonDocument::fromJson(payload, &parseError);
    if (parseError.error != QJsonParseError::NoError || !doc.isObject())
        return info;

    const QJsonObject obj = doc.object();
    info.latestVersion = obj.value(QStringLiteral("version")).toString().trimmed();
    if (info.latestVersion.isEmpty())
        return info;

    info.title = obj.value(QStringLiteral("title")).toString();
    info.body = obj.value(QStringLiteral("notes")).toString();
    if (info.body.isEmpty())
        info.body = obj.value(QStringLiteral("body")).toString();

    info.releaseUrl = obj.value(QStringLiteral("page")).toString();
    if (info.releaseUrl.isEmpty()) {
        info.releaseUrl =
            QStringLiteral("%1/releases/tag/%2").arg(QString::fromLatin1(kRepoUrl), info.latestVersion);
    }

    const QJsonArray downloads = obj.value(QStringLiteral("downloads")).toArray();
    const QString currentPlatform = platformKey();
    for (const QJsonValue &value : downloads) {
        const QJsonObject item = value.toObject();
        const QString url = item.value(QStringLiteral("url")).toString();
        if (url.isEmpty())
            continue;

        UpdateAsset asset;
        asset.platform = item.value(QStringLiteral("platform")).toString();
        asset.kind = item.value(QStringLiteral("kind")).toString();
        asset.name = item.value(QStringLiteral("name")).toString();
        asset.url = url;
        asset.size = static_cast<qint64>(item.value(QStringLiteral("size")).toDouble());
        info.assets.append(asset);
    }

    // 下载地址选择顺序：本平台 setup > 本平台任意产物 > 任意 exe 产物
    for (const UpdateAsset &asset : std::as_const(info.assets)) {
        if (asset.platform.compare(currentPlatform, Qt::CaseInsensitive) == 0
            && asset.kind.compare(QStringLiteral("setup"), Qt::CaseInsensitive) == 0) {
            info.downloadUrl = asset.url;
            break;
        }
    }
    if (info.downloadUrl.isEmpty()) {
        for (const UpdateAsset &asset : std::as_const(info.assets)) {
            if (asset.platform.compare(currentPlatform, Qt::CaseInsensitive) == 0) {
                info.downloadUrl = asset.url;
                break;
            }
        }
    }
    if (info.downloadUrl.isEmpty()) {
        for (const UpdateAsset &asset : std::as_const(info.assets)) {
            if (asset.url.endsWith(QStringLiteral(".exe"), Qt::CaseInsensitive)) {
                info.downloadUrl = asset.url;
                break;
            }
        }
    }

    if (ok)
        *ok = true;
    return info;
}

void UpdateCheckService::finishCheck(const UpdateInfo &info, const QString &currentVersion,
                                     bool notifyWhenUpToDate)
{
    UpdateInfo result = info;
    if (result.releaseUrl.isEmpty()) {
        result.releaseUrl =
            QStringLiteral("%1/releases/tag/%2").arg(QString::fromLatin1(kRepoUrl), result.latestVersion);
    }
    if (result.downloadUrl.isEmpty())
        result.downloadUrl = result.releaseUrl;
    result.available = compareVersions(result.latestVersion, currentVersion) > 0;

    if (result.available) {
        binet::log::info(binet::log::Channel::Update, QStringLiteral("发现新版本：%1 -> %2").arg(currentVersion, result.latestVersion), "UpdateCheck");
        emit updateAvailable(result);
        showUpdateDialog(result);
    } else if (notifyWhenUpToDate) {
        const QString message = tr("当前已是最新版本：%1").arg(currentVersion);
        emit noUpdateAvailable(message);
        QMessageBox::information(nullptr, tr("检查更新"), message);
    }

    emit checkFinished();
}

void UpdateCheckService::failCheck(const QString &message, bool notifyWhenUpToDate)
{
    binet::log::warning(binet::log::Channel::Update, message, "UpdateCheck");
    emit updateCheckFailed(message);
    if (notifyWhenUpToDate)
        QMessageBox::warning(nullptr, tr("检查更新"), message);
    emit checkFinished();
}

void UpdateCheckService::showUpdateDialog(const UpdateInfo &info)
{
    QDialog dialog;
    dialog.setWindowTitle(tr("发现新版本"));
    // 高度需容纳标题 + 来源行 + 发布名 + 日志区 + 按钮行，过矮会把按钮挤出可视区域
    dialog.resize(600, 580);

    auto *layout = new QVBoxLayout(&dialog);

    auto *titleLabel = new QLabel(tr("发现 BinEasyTier 新版本：%1").arg(info.latestVersion), &dialog);
    QFont titleFont = titleLabel->font();
    titleFont.setBold(true);
    titleFont.setPointSize(titleFont.pointSize() + 2);
    titleLabel->setFont(titleFont);
    layout->addWidget(titleLabel);

    // 展示产物体积，便于用户判断下载量
    QString sizeHint;
    for (const UpdateAsset &asset : info.assets) {
        if (asset.url == info.downloadUrl && asset.size > 0) {
            sizeHint = humanSize(asset.size);
            break;
        }
    }
    auto *metaLabel = new QLabel(sizeHint.isEmpty() ? tr("更新来源：Gitee 仓库")
                                                    : tr("更新来源：Gitee 仓库 · 安装包约 %1").arg(sizeHint),
                                 &dialog);
    metaLabel->setEnabled(false);
    layout->addWidget(metaLabel);

    if (!info.title.isEmpty()) {
        auto *releaseNameLabel = new QLabel(info.title, &dialog);
        releaseNameLabel->setWordWrap(true);
        layout->addWidget(releaseNameLabel);
    }

    auto *bodyBrowser = new QTextBrowser(&dialog);
    bodyBrowser->setOpenExternalLinks(true);
    bodyBrowser->setMinimumHeight(160);
    bodyBrowser->setMaximumHeight(380);
    bodyBrowser->setMarkdown(info.body.isEmpty() ? tr("暂无更新日志。") : info.body);
    layout->addWidget(bodyBrowser, 1);

    auto *buttonBox = new QDialogButtonBox(&dialog);
    const bool canDownload = !info.downloadUrl.isEmpty() && info.downloadUrl != info.releaseUrl;
    QPushButton *downloadButton =
        buttonBox->addButton(canDownload ? tr("下载并安装") : tr("前往下载"),
                             QDialogButtonBox::AcceptRole);
    QPushButton *pageButton = nullptr;
    if (canDownload)
        pageButton = buttonBox->addButton(tr("发布页"), QDialogButtonBox::ActionRole);
    buttonBox->addButton(tr("稍后"), QDialogButtonBox::RejectRole);
    layout->addWidget(buttonBox);

    int choice = 0; // 0=稍后 1=下载 2=发布页
    connect(downloadButton, &QPushButton::clicked, &dialog, [&dialog, &choice] {
        choice = 1;
        dialog.accept();
    });
    if (pageButton) {
        connect(pageButton, &QPushButton::clicked, &dialog, [&dialog, &choice] {
            choice = 2;
            dialog.accept();
        });
    }
    connect(buttonBox, &QDialogButtonBox::rejected, &dialog, [&dialog, &choice] {
        choice = 0;
        dialog.reject();
    });

    dialog.exec();

    // 对话框关闭后再启动下载，避免嵌套模态；info 为引用，需先拷贝
    const UpdateInfo captured = info;
    if (choice == 1) {
        QTimer::singleShot(0, this, [this, captured] { downloadUpdate(captured, nullptr); });
    } else if (choice == 2) {
        QDesktopServices::openUrl(QUrl(info.releaseUrl));
    }
}

void UpdateCheckService::downloadUpdate(const UpdateInfo &info, QWidget *parent)
{
    if (info.downloadUrl.isEmpty()) {
        if (!info.releaseUrl.isEmpty())
            QDesktopServices::openUrl(QUrl(info.releaseUrl));
        return;
    }

    QDir dir(QStandardPaths::writableLocation(QStandardPaths::TempLocation)
             + QStringLiteral("/bineasytier-update"));
    if (!dir.exists() && !dir.mkpath(QStringLiteral("."))) {
        const QString message = tr("下载失败：无法创建临时目录");
        emit downloadFailed(message);
        QMessageBox::warning(parent, tr("下载更新"), message);
        return;
    }

    QString fileName = QFileInfo(QUrl(info.downloadUrl).path()).fileName();
    if (fileName.isEmpty())
        fileName = QStringLiteral("bineasytier-update-setup.exe");
    const QString targetPath = dir.filePath(fileName);

    auto *file = new QFile(targetPath);
    if (!file->open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        const QString message = tr("下载失败：无法写入临时文件");
        delete file;
        emit downloadFailed(message);
        QMessageBox::warning(parent, tr("下载更新"), message);
        return;
    }

    QNetworkReply *reply = m_networkAccessManager->get(makeRequest(QUrl(info.downloadUrl)));

    auto *progress = new QProgressDialog(tr("正在从 Gitee 下载更新…"), tr("取消"), 0, 0, parent);
    progress->setWindowTitle(tr("下载更新"));
    progress->setWindowModality(Qt::ApplicationModal);
    progress->setMinimumDuration(0);
    progress->setAutoClose(false);
    progress->setAutoReset(false);
    progress->setValue(0);
    progress->show();

    connect(reply, &QNetworkReply::readyRead, file, [reply, file] { file->write(reply->readAll()); });
    connect(reply, &QNetworkReply::downloadProgress, this,
            [this, progress](qint64 received, qint64 total) {
                if (total > 0) {
                    progress->setMaximum(100);
                    progress->setValue(static_cast<int>(received * 100 / total));
                    progress->setLabelText(
                        tr("正在从 Gitee 下载更新… %1 / %2")
                            .arg(humanSize(received), humanSize(total)));
                }
                emit downloadProgress(received, total);
            });
    connect(progress, &QProgressDialog::canceled, reply, &QNetworkReply::abort);

    connect(reply, &QNetworkReply::finished, this,
            [this, reply, file, progress, targetPath, parent] {
                file->write(reply->readAll());
                file->close();
                file->deleteLater();
                progress->close();
                progress->deleteLater();

                const QNetworkReply::NetworkError error = reply->error();
                const QString errorString = reply->errorString();
                reply->deleteLater();

                if (error != QNetworkReply::NoError) {
                    QFile::remove(targetPath);
                    const QString message = (error == QNetworkReply::OperationCanceledError)
                                                ? tr("已取消下载")
                                                : tr("下载失败：%1").arg(errorString);
                    binet::log::warning(binet::log::Channel::Update, message, "UpdateCheck");
                    emit downloadFailed(message);
                    if (error != QNetworkReply::OperationCanceledError)
                        QMessageBox::warning(parent, tr("下载更新"), message);
                    return;
                }

                binet::log::info(binet::log::Channel::Update, QStringLiteral("更新安装包已下载：%1").arg(targetPath), "UpdateCheck");
                emit downloadFinished(targetPath);

                const auto answer =
                    QMessageBox::question(parent, tr("下载完成"),
                                          tr("安装包已下载到：\n%1\n\n是否立即运行安装程序？")
                                              .arg(targetPath),
                                          QMessageBox::Yes | QMessageBox::No, QMessageBox::Yes);
                if (answer == QMessageBox::Yes) {
                    if (!QProcess::startDetached(targetPath, QStringList())) {
                        QMessageBox::warning(parent, tr("下载更新"),
                                             tr("无法启动安装程序，请手动运行：\n%1").arg(targetPath));
                    }
                }
            });
}
