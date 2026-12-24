#pragma once

#include <QCryptographicHash>
#include <QFile>
#include <QNetworkAccessManager>
#include <QObject>
#include <QString>
#include <QUrl>

#include <optional>

class QNetworkReply;

struct UpdateInfo {
    QString version;  // pacman form, "1.7.0-1"
    QUrl pageUrl;     // the release on github.com
    QUrl assetUrl;    // the .pkg.tar.zst
    QString assetName;
    QString sha256;   // lowercase hex, from the GitHub asset digest
};

// In-app updater: looks for a newer Linux package on GitHub Releases and, only when
// Install() is called, downloads, verifies and installs it through pkexec + pacman.
// It never downloads anything on its own; asking the user is the caller's job.
class Updater : public QObject {
    Q_OBJECT

public:
    explicit Updater(QObject* parent = nullptr);

    // "1.6.0-2" when this binary is the pacman-installed one, "1.6.0" otherwise.
    const QString& CurrentVersion() const { return m_currentVersion; }
    const std::optional<UpdateInfo>& Available() const { return m_available; }
    bool IsBusy() const { return m_busy; }

    // False for source builds, other distros and releases without a digest: those can
    // only be pointed at the release page.
    bool CanInstall() const;

    void Check();
    void Install();

    // <0, 0, >0. A missing pkgrel on either side compares equal, so a source build of
    // 1.6.0 is not told that 1.6.0-2 is newer.
    static int CompareVersions(const QString& a, const QString& b);

Q_SIGNALS:
    void checkStarted();
    void updateFound();
    void upToDate();
    void checkFailed(const QString& message);

    void downloadProgress(int percent);
    void installing(); // download verified, waiting for the password prompt / pacman
    void installed();
    void installFailed(const QString& message);

private:
    void onCheckFinished(QNetworkReply* reply);
    bool storeChunk(QNetworkReply* reply);
    void onDownloadFinished(QNetworkReply* reply);
    void runPacman();
    void failInstall(const QString& message);
    // Libraries on this machine older than the ones the package was compiled against.
    QStringList outdatedLibraries() const;

    QNetworkAccessManager m_network;
    std::optional<UpdateInfo> m_available;
    QString m_currentVersion;
    bool m_packageManaged = false;
    bool m_busy = false;

    QFile m_download;
    QCryptographicHash m_hash{QCryptographicHash::Sha256};
};
