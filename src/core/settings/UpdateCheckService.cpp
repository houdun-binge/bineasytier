/** @file UpdateCheckService.cpp @brief Gitee 版本更新检查与安装包下载实现 */
#include "UpdateCheckService.h"

#include "core/settings/SemanticVersion.h"
#include "core/settings/UpdatePromptDialog.h"
#include "log/LogBus.h"
#include "platform/DownloadProgress.h"
#include "platform/MessagePrompt.h"

#include <QDateTime>
#include <QCryptographicHash>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QProcess>
#include <QStandardPaths>
#include <QTimer>
#include <QUrl>
#include <QUrlQuery>

#include <utility>

namespace {

using bineasytier::update::compareVersions;
using bineasytier::update::UpdateAsset;
using bineasytier::update::UpdateInfo;

// Gitee 仓库作为唯一的更新数据源。清单文件放在仓库根目录，
// 通过 raw 地址读取，便于发版时与代码一起维护。
constexpr char kRepoUrl[] = "https://gitee.com/Ru_Liu/bineasytier";
constexpr char kManifestUrl[] = "https://gitee.com/Ru_Liu/bineasytier/raw/master/update.json";
constexpr char kReleasesApiUrl[] = "https://gitee.com/api/v5/repos/Ru_Liu/bineasytier/releases?per_page=30";
constexpr char kUserAgent[] = "BinEasyTier-Updater";

// 统一构造请求：带 UA、禁用缓存、允许安全重定向（Gitee 下载会跳转到 CDN）
QNetworkRequest makeRequest(const QUrl &url)
{
    QNetworkRequest request(url);
    request.setHeader(QNetworkRequest::UserAgentHeader, QString::fromLatin1(kUserAgent));
    request.setAttribute(QNetworkRequest::CacheLoadControlAttribute, QNetworkRequest::AlwaysNetwork);
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    return request;
}

/// 字节数的人类可读表示（MB 保留一位小数），下载进度标签使用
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
#  if defined(Q_PROCESSOR_ARM_64)
    return QStringLiteral("linux-arm64");
#  else
    return QStringLiteral("linux-x64");
#  endif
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
        bineasytier::log::warning(bineasytier::log::Channel::Update, QStringLiteral("更新清单解析失败，回退到 Gitee releases"), "UpdateCheck");
    } else {
        bineasytier::log::warning(bineasytier::log::Channel::Update, QStringLiteral("更新清单读取失败（%1），回退到 Gitee releases")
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
        asset.sha256 = item.value(QStringLiteral("sha256")).toString().trimmed().toLower();
        asset.size = static_cast<qint64>(item.value(QStringLiteral("size")).toDouble());
        info.assets.append(asset);
    }

    // 下载地址选择顺序：本平台 setup > 本平台任意产物 > 任意 exe 产物；
    // 命中产物带 sha256 时一并带出，下载完成后做完整性校验
    for (const UpdateAsset &asset : std::as_const(info.assets)) {
        if (asset.platform.compare(currentPlatform, Qt::CaseInsensitive) == 0
            && asset.kind.compare(QStringLiteral("setup"), Qt::CaseInsensitive) == 0) {
            info.downloadUrl = asset.url;
            info.downloadSha256 = asset.sha256;
            break;
        }
    }
    if (info.downloadUrl.isEmpty()) {
        for (const UpdateAsset &asset : std::as_const(info.assets)) {
            if (asset.platform.compare(currentPlatform, Qt::CaseInsensitive) == 0) {
                info.downloadUrl = asset.url;
                info.downloadSha256 = asset.sha256;
                break;
            }
        }
    }
    if (info.downloadUrl.isEmpty()) {
        for (const UpdateAsset &asset : std::as_const(info.assets)) {
            if (asset.url.endsWith(QStringLiteral(".exe"), Qt::CaseInsensitive)) {
                info.downloadUrl = asset.url;
                info.downloadSha256 = asset.sha256;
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
    result.available = compareVersions(result.latestVersion, currentVersion) > 0;

    if (result.available) {
        bineasytier::log::info(bineasytier::log::Channel::Update, QStringLiteral("发现新版本：%1 -> %2").arg(currentVersion, result.latestVersion), "UpdateCheck");
        emit updateAvailable(result);

        // 提示弹窗只负责问一次，下载与跳页的后果由本服务承担
        using Choice = bineasytier::update::UpdatePromptDialog::Choice;
        const Choice choice = bineasytier::update::UpdatePromptDialog::prompt(result);
        // 对话框关闭后再启动下载，避免嵌套模态；result 需先拷贝
        const UpdateInfo captured = result;
        if (choice == Choice::Download) {
            QTimer::singleShot(0, this, [this, captured] { downloadUpdate(captured); });
        } else if (choice == Choice::OpenPage) {
            QDesktopServices::openUrl(QUrl(captured.releaseUrl));
        }
    } else if (notifyWhenUpToDate) {
        const QString message = tr("当前已是最新版本：%1").arg(currentVersion);
        emit noUpdateAvailable(message);
        bineasytier::platform::showInformation(tr("检查更新"), message);
    }

    emit checkFinished();
}

void UpdateCheckService::failCheck(const QString &message, bool notifyWhenUpToDate)
{
    bineasytier::log::warning(bineasytier::log::Channel::Update, message, "UpdateCheck");
    emit updateCheckFailed(message);
    if (notifyWhenUpToDate)
        bineasytier::platform::showWarning(tr("检查更新"), message);
    emit checkFinished();
}

void UpdateCheckService::downloadUpdate(const UpdateInfo &info)
{
    // 没有本平台产物时清单/回退路径会把 downloadUrl 留空；此时应当打开发布页，
    // 而不是把发布页 HTML 当安装包下载下来（旧实现会存成 v1.2.6 再问要不要运行）
    if (info.downloadUrl.isEmpty() || info.downloadUrl == info.releaseUrl) {
        if (!info.releaseUrl.isEmpty())
            QDesktopServices::openUrl(QUrl(info.releaseUrl));
        return;
    }

    QDir dir(QStandardPaths::writableLocation(QStandardPaths::TempLocation)
             + QStringLiteral("/bineasytier-update"));
    if (!dir.exists() && !dir.mkpath(QStringLiteral("."))) {
        const QString message = tr("下载失败：无法创建临时目录");
        emit downloadFailed(message);
        bineasytier::platform::showWarning(tr("下载更新"), message);
        return;
    }

    QString fileName = QFileInfo(QUrl(info.downloadUrl).path()).fileName();
    if (fileName.isEmpty())
        fileName = QStringLiteral("bineasytier-update-setup.exe");
    const QString targetPath = dir.filePath(fileName);
    const QString expectedSha256 = info.downloadSha256;

    auto *file = new QFile(targetPath);
    if (!file->open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        const QString message = tr("下载失败：无法写入临时文件");
        delete file;
        emit downloadFailed(message);
        bineasytier::platform::showWarning(tr("下载更新"), message);
        return;
    }

    QNetworkReply *reply = m_networkAccessManager->get(makeRequest(QUrl(info.downloadUrl)));

    // 进度窗走平台层：Windows 用系统 IProgressDialog，其它平台用 QProgressDialog
    auto *progress = bineasytier::platform::DownloadProgress::create(
        tr("正在从 Gitee 下载更新…"), tr("取消"), this);

    connect(reply, &QNetworkReply::readyRead, file, [reply, file] { file->write(reply->readAll()); });
    connect(reply, &QNetworkReply::downloadProgress, this,
            [this, progress](qint64 received, qint64 total) {
                progress->setProgress(received, total);
                emit downloadProgress(received, total);
            });
    connect(progress, &bineasytier::platform::DownloadProgress::canceled,
            reply, &QNetworkReply::abort);

    connect(reply, &QNetworkReply::finished, this,
            [this, reply, file, progress, targetPath, expectedSha256] {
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
                    bineasytier::log::warning(bineasytier::log::Channel::Update, message, "UpdateCheck");
                    emit downloadFailed(message);
                    if (error != QNetworkReply::OperationCanceledError)
                        bineasytier::platform::showWarning(tr("下载更新"), message);
                    return;
                }

                // 清单带 sha256 时做完整性校验，防下载损坏与劫持篡改；
                // 摘要缺失（如 releases API 回退路径）则跳过校验
                if (!expectedSha256.isEmpty()) {
                    QFile downloadedFile(targetPath);
                    QCryptographicHash hasher(QCryptographicHash::Sha256);
                    if (downloadedFile.open(QIODevice::ReadOnly)
                        && hasher.addData(&downloadedFile)) {
                        const QString actual =
                            QString::fromLatin1(hasher.result().toHex());
                        if (actual != expectedSha256) {
                            QFile::remove(targetPath);
                            const QString message = tr("下载校验失败：文件完整性不符（SHA-256 不匹配），已删除，请重试");
                            bineasytier::log::warning(
                                bineasytier::log::Channel::Update,
                                QStringLiteral("更新包 SHA-256 校验失败：期望 %1，实际 %2")
                                    .arg(expectedSha256, actual), "UpdateCheck");
                            emit downloadFailed(message);
                            bineasytier::platform::showWarning(tr("下载更新"), message);
                            return;
                        }
                        bineasytier::log::info(bineasytier::log::Channel::Update,
                                               QStringLiteral("更新包 SHA-256 校验通过"), "UpdateCheck");
                    }
                }

                bineasytier::log::info(bineasytier::log::Channel::Update, QStringLiteral("更新安装包已下载：%1").arg(targetPath), "UpdateCheck");
                emit downloadFinished(targetPath);

                // Linux 的 deb 不能像 exe 那样直接执行，给出 apt 安装命令即可
                if (targetPath.endsWith(QStringLiteral(".deb"), Qt::CaseInsensitive)) {
                    bineasytier::platform::showInformation(
                        tr("下载完成"),
                        tr("安装包已下载到：\n%1\n\n请在终端执行以下命令安装：\n%2")
                            .arg(targetPath, QStringLiteral("sudo apt install \"%1\"").arg(targetPath)));
                    return;
                }

                const bool runNow = bineasytier::platform::askConfirm(
                    tr("下载完成"),
                    tr("安装包已下载到：\n%1\n\n是否立即运行安装程序？").arg(targetPath), true);
                if (runNow) {
                    if (!QProcess::startDetached(targetPath, QStringList())) {
                        bineasytier::platform::showWarning(
                            tr("下载更新"),
                            tr("无法启动安装程序，请手动运行：\n%1").arg(targetPath));
                    }
                }
            });
}
