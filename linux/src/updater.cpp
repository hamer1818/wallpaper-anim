#include "updater.h"

#include "localization.h"
#include "version.h"

#include <QCoreApplication>
#include <QDir>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkProxyFactory>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QProcess>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QSysInfo>
#include <QVersionNumber>

namespace {

// Not /releases/latest: that endpoint hides pre-releases, and the Linux package ships as
// one whenever the Windows build of the same version is not out yet. install.sh looks at
// the same list for the same reason.
constexpr auto kReleasesUrl = "https://api.github.com/repos/hamer1818/wallpaper-anim/releases?per_page=30";
constexpr auto kInstalledBinary = "/usr/bin/wallpaperanim";
constexpr int kNetworkTimeoutMs = 30000; // without any traffic, not in total

QString text(const char* utf8) { return QString::fromUtf8(utf8); }

// Runs a short local query and returns its trimmed stdout, empty on any failure.
QString runQuery(const QString& program, const QStringList& arguments)
{
    QProcess process;
    process.start(program, arguments);
    if (!process.waitForFinished(5000)) return {};
    if (process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0) return {};
    return QString::fromUtf8(process.readAllStandardOutput()).trimmed();
}

// "wallpaperanim 1.6.0-2" -> "1.6.0-2"; empty when the package is not installed.
QString installedPackageVersion(const QString& package)
{
    return runQuery(QStringLiteral("pacman"), {QStringLiteral("-Q"), package}).section(QLatin1Char(' '), 1, 1);
}

QNetworkRequest makeRequest(const QUrl& url)
{
    QNetworkRequest request(url);
    // GitHub rejects API requests that carry no User-Agent.
    request.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("WallpaperAnim"));
    request.setTransferTimeout(kNetworkTimeoutMs);
    return request;
}

} // namespace

Updater::Updater(QObject* parent) : QObject(parent), m_currentVersion(QStringLiteral(APP_VERSION_STRING))
{
    // Qt ignores http(s)_proxy unless told otherwise.
    QNetworkProxyFactory::setUseSystemConfiguration(true);

    // Resolved once, up front: after pacman replaces the binary, /proc/self/exe reads
    // "... (deleted)" and pacman reports the new version instead of the running one.
    if (QCoreApplication::applicationFilePath() == QLatin1String(kInstalledBinary)) {
        const QString packageVersion = installedPackageVersion(QStringLiteral("wallpaperanim"));
        // The package may already have been upgraded under a running instance's feet, or
        // the file may come from elsewhere; only trust it when it matches this build.
        if (!packageVersion.isEmpty()) {
            m_packageManaged = true;
            if (CompareVersions(packageVersion, m_currentVersion) == 0) m_currentVersion = packageVersion;
        }
    }
}

int Updater::CompareVersions(const QString& a, const QString& b)
{
    const auto part = [](const QString& version, int index) {
        return QVersionNumber::fromString(version.section(QLatin1Char('-'), index, index)).normalized();
    };
    const int upstream = QVersionNumber::compare(part(a, 0), part(b, 0));
    if (upstream != 0) return upstream;
    if (!a.contains(QLatin1Char('-')) || !b.contains(QLatin1Char('-'))) return 0;
    return QVersionNumber::compare(part(a, 1), part(b, 1));
}

bool Updater::CanInstall() const
{
    return m_available && !m_available->sha256.isEmpty() && m_packageManaged &&
           QSysInfo::currentCpuArchitecture() == QLatin1String("x86_64") &&
           !QStandardPaths::findExecutable(QStringLiteral("pkexec")).isEmpty();
}

// ------------------------------------------------------------------------ check

void Updater::Check()
{
    if (m_busy) return;
    m_busy = true;
    Q_EMIT checkStarted();

    QNetworkRequest request = makeRequest(QUrl(QString::fromLatin1(kReleasesUrl)));
    request.setRawHeader("Accept", "application/vnd.github+json");
    QNetworkReply* reply = m_network.get(request);
    connect(reply, &QNetworkReply::finished, this, [this, reply]() { onCheckFinished(reply); });
}

void Updater::onCheckFinished(QNetworkReply* reply)
{
    reply->deleteLater();
    m_busy = false;

    if (reply->error() != QNetworkReply::NoError) {
        Q_EMIT checkFailed(reply->errorString());
        return;
    }
    const QJsonDocument document = QJsonDocument::fromJson(reply->readAll());
    if (!document.isArray()) {
        Q_EMIT checkFailed(QStringLiteral("Unexpected response from GitHub"));
        return;
    }

    // The strict pattern also keeps the asset name safe to use as a local file name.
    static const QRegularExpression packagePattern(
        QStringLiteral("^wallpaperanim-(\\d+(?:\\.\\d+)*-\\d+(?:\\.\\d+)?)-x86_64\\.pkg\\.tar\\.zst$"));

    std::optional<UpdateInfo> best;
    const QJsonArray releases = document.array();
    for (const QJsonValue& releaseValue : releases) {
        const QJsonObject release = releaseValue.toObject();
        if (release.value(QLatin1String("draft")).toBool()) continue;

        const QJsonArray assets = release.value(QLatin1String("assets")).toArray();
        for (const QJsonValue& assetValue : assets) {
            const QJsonObject asset = assetValue.toObject();
            const QString name = asset.value(QLatin1String("name")).toString();
            const auto match = packagePattern.match(name);
            if (!match.hasMatch()) continue;

            const QString version = match.captured(1);
            if (best && CompareVersions(version, best->version) <= 0) continue;

            const QUrl assetUrl(asset.value(QLatin1String("browser_download_url")).toString());
            if (assetUrl.scheme() != QLatin1String("https")) continue;

            UpdateInfo info;
            info.version = version;
            info.pageUrl = QUrl(release.value(QLatin1String("html_url")).toString());
            info.assetUrl = assetUrl;
            info.assetName = name;
            const QString digest = asset.value(QLatin1String("digest")).toString().toLower();
            if (digest.startsWith(QLatin1String("sha256:"))) info.sha256 = digest.mid(7);
            best = info;
        }
    }

    if (best && CompareVersions(best->version, m_currentVersion) > 0) {
        m_available = best;
        Q_EMIT updateFound();
    } else {
        m_available.reset();
        Q_EMIT upToDate();
    }
}

// ---------------------------------------------------------------------- install

void Updater::Install()
{
    if (m_busy || !CanInstall()) return;
    m_busy = true;

    const QString directory =
        QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + QStringLiteral("/update");
    QDir().mkpath(directory);
    m_download.setFileName(directory + QLatin1Char('/') + m_available->assetName);
    m_hash.reset();
    if (!m_download.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        failInstall(m_download.errorString());
        return;
    }

    Q_EMIT downloadProgress(0);
    QNetworkReply* reply = m_network.get(makeRequest(m_available->assetUrl));
    connect(reply, &QNetworkReply::readyRead, this, [this, reply]() {
        if (!storeChunk(reply)) reply->abort(); // disk full
    });
    connect(reply, &QNetworkReply::downloadProgress, this, [this](qint64 received, qint64 total) {
        if (total > 0) Q_EMIT downloadProgress(static_cast<int>(received * 100 / total));
    });
    connect(reply, &QNetworkReply::finished, this, [this, reply]() { onDownloadFinished(reply); });
}

bool Updater::storeChunk(QNetworkReply* reply)
{
    const QByteArray chunk = reply->readAll();
    m_hash.addData(chunk);
    return m_download.write(chunk) == chunk.size();
}

void Updater::onDownloadFinished(QNetworkReply* reply)
{
    reply->deleteLater();
    if (reply->error() == QNetworkReply::NoError) storeChunk(reply); // whatever is left
    const bool written = m_download.error() == QFileDevice::NoError && m_download.flush();
    const QString writeError = m_download.errorString();
    m_download.close();

    if (!written) {
        failInstall(writeError);
        return;
    }
    if (reply->error() != QNetworkReply::NoError) {
        failInstall(reply->errorString());
        return;
    }

    const auto& strings = Localization::Get();
    if (QString::fromLatin1(m_hash.result().toHex()) != m_available->sha256) {
        failInstall(text(strings.updateChecksumMismatch));
        return;
    }
    const QStringList outdated = outdatedLibraries();
    if (!outdated.isEmpty()) {
        failInstall(text(strings.updateSystemOutdated).arg(outdated.join(QLatin1Char('\n'))));
        return;
    }

    runPacman();
}

// Arch makes no ABI promise across versions and the package's depends carry no bounds,
// so a system that is behind installs it happily and then cannot start the app. The
// package records what it was compiled against (see packaging/PKGBUILD); install.sh
// performs the same check.
QStringList Updater::outdatedLibraries() const
{
    static const QRegularExpression baselinePattern(
        QStringLiteral("^BUILD_BASELINE=\"([^\"@]*)\"$"), QRegularExpression::MultilineOption);
    const QString script = runQuery(QStringLiteral("bsdtar"),
                                    {QStringLiteral("-xOf"), m_download.fileName(),
                                     QStringLiteral("usr/bin/wallpaperanim-diagnose")});

    QStringList outdated;
    const QStringList baseline =
        baselinePattern.match(script).captured(1).split(QLatin1Char(' '), Qt::SkipEmptyParts);
    for (const QString& entry : baseline) {
        const QString package = entry.section(QLatin1Char('='), 0, 0);
        const QString wanted = entry.section(QLatin1Char('='), 1);
        const QString present = installedPackageVersion(package);
        if (present.isEmpty()) continue; // pacman pulls it in as a dependency
        if (runQuery(QStringLiteral("vercmp"), {present, wanted}).startsWith(QLatin1Char('-'))) {
            outdated << QStringLiteral("%1: %2 < %3").arg(package, present, wanted);
        }
    }
    return outdated;
}

void Updater::runPacman()
{
    Q_EMIT installing();

    // The app keeps running (and the wallpaper keeps playing) meanwhile: replacing the
    // binary of a live process is fine on Linux, and a cancelled password prompt then
    // costs nothing.
    auto* process = new QProcess(this);
    process->setProcessChannelMode(QProcess::MergedChannels);
    connect(process, &QProcess::errorOccurred, this, [this, process](QProcess::ProcessError error) {
        if (error != QProcess::FailedToStart) return; // finished() reports the rest
        process->deleteLater();
        failInstall(process->errorString());
    });
    connect(process, &QProcess::finished, this, [this, process](int exitCode, QProcess::ExitStatus status) {
        process->deleteLater();
        if (status == QProcess::NormalExit && exitCode == 0) {
            m_download.remove();
            m_busy = false;
            Q_EMIT installed();
            return;
        }

        const auto& strings = Localization::Get();
        const QString output = QString::fromUtf8(process->readAll()).trimmed();
        // pkexec's own codes: 126 = the prompt was dismissed, 127 = no authorisation,
        // typically because the session runs no polkit agent.
        if (status == QProcess::NormalExit && exitCode == 126) {
            failInstall(text(strings.updateCancelled));
        } else if (status == QProcess::NormalExit && exitCode == 127) {
            failInstall(text(strings.updateNotAuthorized) + QStringLiteral("\n\n") + output);
        } else {
            failInstall(output.isEmpty() ? QStringLiteral("pacman exited with code %1").arg(exitCode) : output);
        }
    });
    process->start(QStringLiteral("pkexec"),
                   {QStringLiteral("pacman"), QStringLiteral("-U"), QStringLiteral("--noconfirm"),
                    m_download.fileName()});
}

void Updater::failInstall(const QString& message)
{
    m_download.close();
    m_download.remove();
    m_busy = false;
    Q_EMIT installFailed(message.trimmed());
}
