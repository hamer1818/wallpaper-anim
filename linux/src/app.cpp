#include "app.h"

#include "config.h"
#include "localization.h"
#include "plasma_integration.h"
#include "settings_window.h"
#include "system_monitor.h"
#include "thumbnail.h"
#include "updater.h"
#include "wallpaper_window.h"

#include <QAction>
#include <QApplication>
#include <QDateTime>
#include <QDebug>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QIcon>
#include <QMenu>
#include <QRandomGenerator>
#include <QScreen>
#include <QSystemTrayIcon>
#include <QTimer>

#include <algorithm>

namespace {

// How long the compositor may leave us without a frame before the wallpaper is
// assumed to be fully covered. Generous, so a stutter never pauses playback.
constexpr qint64 kHiddenThresholdMs = 4000;

// Automatic update checks: at most one a day, polled hourly so that a session left
// running for weeks (or one that started offline) still gets there.
constexpr qint64 kUpdateCheckIntervalSecs = 24 * 60 * 60;
constexpr int kUpdatePollMs = 60 * 60 * 1000;
constexpr int kFirstUpdatePollMs = 15 * 1000; // stay out of the way of login

QIcon appIcon()
{
    const QStringList candidates = {
        QStringLiteral("/usr/share/icons/hicolor/256x256/apps/wallpaperanim.png"),
        QStringLiteral("/usr/local/share/icons/hicolor/256x256/apps/wallpaperanim.png"),
        QCoreApplication::applicationDirPath() + QStringLiteral("/../assets/WallpaperAnim-logo.png"),
        QCoreApplication::applicationDirPath() + QStringLiteral("/../../assets/WallpaperAnim-logo.png"),
    };
    for (const QString& candidate : candidates) {
        if (QFileInfo::exists(candidate)) return QIcon(candidate);
    }
    QIcon themed = QIcon::fromTheme(QStringLiteral("wallpaperanim"));
    if (!themed.isNull()) return themed;
    return QIcon::fromTheme(QStringLiteral("preferences-desktop-wallpaper"));
}

} // namespace

App* App::s_instance = nullptr;

App::App(QObject* parent) : QObject(parent)
{
    s_instance = this;
}

App::~App()
{
    destroySurfaces();
    if (s_instance == this) s_instance = nullptr;
}

App* App::Instance() { return s_instance; }

bool App::LayerShellAvailable() const
{
#ifdef WPA_HAVE_LAYER_SHELL
    return true;
#else
    return false;
#endif
}

int App::EffectiveBackend() const
{
    const auto& cfg = Config::ConfigManager::GetInstance().GetConfig();
    int backend = cfg.backend;
    if (backend == Config::BackendAuto) {
        backend = PlasmaIntegration::IsPlasmaSession() ? Config::BackendPlasma : Config::BackendLayerShell;
    }
    if (backend == Config::BackendLayerShell && !LayerShellAvailable()) {
        backend = Config::BackendPlasma;
    }
    return backend;
}

void App::Start(bool showSettingsWindow)
{
    auto& cfg = Config::ConfigManager::GetInstance().GetConfig();

    setupTray();
    setupUpdater();

    m_rotationTimer = new QTimer(this);
    m_rotationTimer->setSingleShot(false);
    connect(m_rotationTimer, &QTimer::timeout, this, &App::onRotationTimeout);

    m_monitorTimer = new QTimer(this);
    m_monitorTimer->setInterval(3000);
    connect(m_monitorTimer, &QTimer::timeout, this, &App::onMonitorTick);
    m_monitorTimer->start();

    connect(qApp, &QGuiApplication::screenAdded, this, &App::onScreenAdded);
    connect(qApp, &QGuiApplication::screenRemoved, this, &App::onScreenRemoved);

    if (EffectiveBackend() == Config::BackendPlasma) {
        // Keep the installed copy of the QML plugin current, but never hijack a desktop
        // the user has not offered us: only an explicit action in the UI does that.
        QString installError;
        bool packageUpdated = false;
        if (!PlasmaIntegration::InstallPlugin(&installError, &packageUpdated)) {
            qWarning() << "WallpaperAnim: Plasma plugin install failed:" << installError;
        } else if (packageUpdated && PlasmaIntegration::IsActive()) {
            // The shell is still running the previous QML; only a restart picks up the
            // refreshed package.
            qWarning() << "WallpaperAnim: Plasma wallpaper plugin updated, restarting plasmashell";
            PlasmaIntegration::RestartPlasmaShell();
        }

        // Configs written before the ownership flag existed record it only in the live
        // desktop, so adopt that on the first run of a build that knows about the flag.
        if (!cfg.plasmaWallpaperActive && PlasmaIntegration::IsConfiguredAnywhere()) {
            cfg.plasmaWallpaperActive = true;
        }
        // The desktop is ours across restarts: plasmashell may well have rebound it to
        // a different containment (or come up before we did) while we were gone.
        reassertPlasmaWallpaper();
    }

    RebuildSurfaces();
    RefreshRotationTimer();

    if (!cfg.lastVideoPath.empty()) {
        const QString path = QString::fromStdString(cfg.lastVideoPath);
        if (QFileInfo::exists(path)) {
            QString error;
            for (WallpaperWindow* window : std::as_const(m_windows)) {
                window->setMedia(path, &error);
            }
        }
    }

    PushPlasmaState();
    // Materialise config.json on first run.
    Config::ConfigManager::GetInstance().Save();
    m_started = true;

    if (showSettingsWindow || cfg.isFirstRun) {
        ShowSettings();
    }
}

void App::setupTray()
{
    const auto& strings = Localization::Get();

    m_trayMenu = new QMenu();
    m_updateAction = m_trayMenu->addAction(QString());
    m_updateAction->setVisible(false);
    connect(m_updateAction, &QAction::triggered, this, &App::showUpdatePrompt);

    m_pauseAction = m_trayMenu->addAction(QString::fromUtf8(strings.trayPause));
    connect(m_pauseAction, &QAction::triggered, this, [this]() { SetUserPaused(!m_userPaused); });

    m_nextAction = m_trayMenu->addAction(QString::fromUtf8(strings.trayNext));
    connect(m_nextAction, &QAction::triggered, this, &App::NextWallpaper);

    m_trayMenu->addSeparator();

    m_settingsAction = m_trayMenu->addAction(QString::fromUtf8(strings.traySettings));
    connect(m_settingsAction, &QAction::triggered, this, &App::ShowSettings);

    m_quitAction = m_trayMenu->addAction(QString::fromUtf8(strings.trayQuit));
    connect(m_quitAction, &QAction::triggered, this, &App::Quit);

    m_tray = new QSystemTrayIcon(appIcon(), this);
    m_tray->setToolTip(QString::fromUtf8(strings.trayTooltip));
    m_tray->setContextMenu(m_trayMenu);
    connect(m_tray, &QSystemTrayIcon::activated, this, [this](QSystemTrayIcon::ActivationReason reason) {
        if (reason == QSystemTrayIcon::Trigger || reason == QSystemTrayIcon::DoubleClick) ShowSettings();
    });
    connect(m_tray, &QSystemTrayIcon::messageClicked, this, [this]() {
        if (m_updateNoticeShown) showUpdatePrompt();
    });
    m_tray->show();
}

void App::Quit()
{
    QCoreApplication::exit(0);
}

void App::updateTrayState()
{
    if (!m_pauseAction) return;
    const auto& strings = Localization::Get();
    m_pauseAction->setText(m_userPaused ? QString::fromUtf8(strings.trayResume)
                                        : QString::fromUtf8(strings.trayPause));
}

void App::destroySurfaces()
{
    for (WallpaperWindow* window : std::as_const(m_windows)) {
        window->close();
        delete window;
    }
    m_windows.clear();
}

void App::RebuildSurfaces()
{
    destroySurfaces();

    if (EffectiveBackend() != Config::BackendLayerShell) {
        // The Plasma backend renders inside plasmashell; no surfaces of our own.
        return;
    }

    const auto& cfg = Config::ConfigManager::GetInstance().GetConfig();
    const QString path = QString::fromStdString(cfg.lastVideoPath);

    const QList<QScreen*> screens = QGuiApplication::screens();
    for (QScreen* screen : screens) {
        auto* window = new WallpaperWindow(screen, cfg.layer);
        connect(window, &WallpaperWindow::mediaFailed, this, &App::onMediaFailed);
        window->setFitMode(cfg.fitMode);
        window->setMaxFps(cfg.maxFPS);
        window->setHardwareDecode(cfg.hardwareDecode);
        window->setVolume(cfg.volume);
        window->resize(screen->size());
        window->show();
        if (!path.isEmpty() && QFileInfo::exists(path)) window->setMedia(path);
        window->setPaused(m_userPaused || m_autoPaused);
        m_windows.append(window);
    }
}

void App::onScreenAdded(QScreen* screen)
{
    Q_UNUSED(screen);
    if (EffectiveBackend() == Config::BackendLayerShell) RebuildSurfaces();
}

void App::onScreenRemoved(QScreen* screen)
{
    Q_UNUSED(screen);
    if (EffectiveBackend() == Config::BackendLayerShell) RebuildSurfaces();
}

bool App::ApplyWallpaper(const QString& path, QString* errorOut)
{
    return applyWallpaper(path, true, errorOut);
}

bool App::applyWallpaper(const QString& path, bool moveToFront, QString* errorOut)
{
    if (path.isEmpty()) return false;
    if (!QFileInfo::exists(path)) {
        if (errorOut) *errorOut = QStringLiteral("File not found: %1").arg(path);
        return false;
    }

    auto& manager = Config::ConfigManager::GetInstance();
    auto& cfg = manager.GetConfig();

    QString loadError;
    bool ok = true;
    for (WallpaperWindow* window : std::as_const(m_windows)) {
        if (!window->setMedia(path, &loadError)) ok = false;
    }
    if (!ok) {
        if (errorOut) *errorOut = loadError;
        return false;
    }

    cfg.lastVideoPath = path.toStdString();
    addToHistory(path, QFileInfo(path).completeBaseName(), Config::MediaTypeForPath(path.toStdString()),
                 moveToFront);
    manager.Save();

    // The Plasma wallpaper plugin follows config.json rather than a live connection.
    if (EffectiveBackend() == Config::BackendPlasma) {
        // Picking a wallpaper *is* the request to show it, so take over the desktop
        // containment here. (Startup deliberately does not: see App::Start.)
        if (!PlasmaIntegration::IsActive()) {
            QString activateError;
            if (!PlasmaIntegration::Activate(&activateError)) {
                if (errorOut) {
                    *errorOut = activateError.isEmpty()
                                    ? QStringLiteral("Could not set the Plasma wallpaper")
                                    : activateError;
                }
                Q_EMIT wallpaperChanged(path);
                return false;
            }
        }
        SetPlasmaOwnership(true);
        PushPlasmaState();
    }

    Q_EMIT wallpaperChanged(path);
    return true;
}

void App::addToHistory(const QString& path, const QString& displayName, int type, bool moveToFront)
{
    auto& cfg = Config::ConfigManager::GetInstance().GetConfig();
    const std::string utf8Path = path.toStdString();

    auto existing = std::find_if(cfg.history.begin(), cfg.history.end(),
                                 [&](const Config::WallpaperHistoryItem& item) {
                                     return item.path == utf8Path;
                                 });
    if (existing != cfg.history.end()) {
        if (!moveToFront) return;
        // Move it to the front so the library keeps most-recent-first order.
        Config::WallpaperHistoryItem item = *existing;
        cfg.history.erase(existing);
        cfg.history.insert(cfg.history.begin(), std::move(item));
        return;
    }

    Config::WallpaperHistoryItem item;
    item.path = utf8Path;
    item.name = displayName.toStdString();
    item.type = type;
    item.thumbPath = Thumbnail::Generate(path).toStdString();
    cfg.history.insert(cfg.history.begin(), std::move(item));
}

QString App::CurrentWallpaper() const
{
    return QString::fromStdString(Config::ConfigManager::GetInstance().GetConfig().lastVideoPath);
}

void App::SetUserPaused(bool paused)
{
    if (m_userPaused == paused) return;
    m_userPaused = paused;
    applyPauseState();
    updateTrayState();
    Q_EMIT pausedChanged(paused);
}

void App::applyPauseState()
{
    const bool paused = m_userPaused || m_autoPaused;
    for (WallpaperWindow* window : std::as_const(m_windows)) {
        window->setPaused(paused);
    }
    PushPlasmaState();
}

void App::PushPlasmaState()
{
    if (EffectiveBackend() != Config::BackendPlasma) return;
    if (!PlasmaIntegration::IsActive()) return;

    const auto& cfg = Config::ConfigManager::GetInstance().GetConfig();
    PlasmaIntegration::PushState(QString::fromStdString(cfg.lastVideoPath), cfg.fitMode,
                                 m_userPaused || m_autoPaused);
}

void App::SetPlasmaOwnership(bool owned)
{
    auto& manager = Config::ConfigManager::GetInstance();
    auto& cfg = manager.GetConfig();
    if (cfg.plasmaWallpaperActive == owned) return;
    cfg.plasmaWallpaperActive = owned;
    m_plasmaCheckTicks = 0;
    manager.Save();
}

// plasmashell hands a screen to whichever desktop containment it thinks belongs
// there, and that decision is re-made on activity changes, monitor hotplug and shell
// restarts. The containment it picks carries its own wallpaperplugin, so ours simply
// stops being the wallpaper - silently, with the app still running happily. Re-take
// the desktop whenever the user has already given it to us.
void App::reassertPlasmaWallpaper()
{
    const auto& cfg = Config::ConfigManager::GetInstance().GetConfig();
    if (!cfg.plasmaWallpaperActive) return;
    if (!PlasmaIntegration::IsPlasmaShellRunning()) return;
    if (PlasmaIntegration::IsActive()) return;

    qWarning() << "WallpaperAnim: Plasma is no longer using our wallpaper plugin, re-activating";
    QString error;
    if (!PlasmaIntegration::Activate(&error)) {
        qWarning() << "WallpaperAnim: could not re-activate the Plasma wallpaper:" << error;
        return;
    }
    PushPlasmaState();
}

void App::ApplyPlaybackSettings()
{
    const auto& cfg = Config::ConfigManager::GetInstance().GetConfig();
    for (WallpaperWindow* window : std::as_const(m_windows)) {
        window->setFitMode(cfg.fitMode);
        window->setMaxFps(cfg.maxFPS);
        window->setHardwareDecode(cfg.hardwareDecode);
        window->setVolume(cfg.volume);
    }
    PushPlasmaState();
}

void App::RefreshRotationTimer()
{
    const auto& cfg = Config::ConfigManager::GetInstance().GetConfig();
    if (!m_rotationTimer) return;

    if (!cfg.playlistEnabled) {
        m_rotationTimer->stop();
        return;
    }
    const int minutes = qMax(1, cfg.playlistIntervalMin);
    m_rotationTimer->start(minutes * 60 * 1000);
}

QStringList App::rotationCandidates() const
{
    const auto& cfg = Config::ConfigManager::GetInstance().GetConfig();
    QStringList candidates;

    if (!cfg.activePlaylist.empty()) {
        for (const auto& playlist : cfg.playlists) {
            if (playlist.name != cfg.activePlaylist) continue;
            for (const auto& path : playlist.paths) {
                const QString qpath = QString::fromStdString(path);
                if (QFileInfo::exists(qpath)) candidates << qpath;
            }
            break;
        }
    }

    if (candidates.isEmpty()) {
        for (const auto& item : cfg.history) {
            const QString qpath = QString::fromStdString(item.path);
            if (QFileInfo::exists(qpath)) candidates << qpath;
        }
    }
    return candidates;
}

void App::onRotationTimeout()
{
    // Applying a wallpaper takes over the Plasma desktop, so a timer must not do it once
    // the user has handed the desktop back ("Restore Plasma wallpaper").
    if (EffectiveBackend() == Config::BackendPlasma
        && !Config::ConfigManager::GetInstance().GetConfig().plasmaWallpaperActive) {
        return;
    }
    NextWallpaper();
}

void App::NextWallpaper()
{
    const QStringList candidates = rotationCandidates();
    if (candidates.size() < 2) return;

    const auto& cfg = Config::ConfigManager::GetInstance().GetConfig();
    const QString current = QString::fromStdString(cfg.lastVideoPath);

    QStringList order;
    if (cfg.playlistShuffle) {
        order = candidates;
        std::shuffle(order.begin(), order.end(), *QRandomGenerator::global());
    } else {
        const int index = candidates.indexOf(current); // -1 (not in the list) starts at 0
        for (int step = 1; step <= candidates.size(); ++step) {
            order << candidates.at((index + step) % candidates.size());
        }
    }

    // Walk past entries that fail to load (a broken shader, say); stopping at the first
    // one would leave the rotation stuck in front of it for good.
    for (const QString& next : std::as_const(order)) {
        if (next == current) continue;
        // The library order must not change here: with every applied wallpaper moved to
        // the front, "the one after the current one" is always the previous wallpaper and
        // the rotation only ever alternates between two of them.
        if (applyWallpaper(next, false, nullptr)) return;
        // Media accepted, but plasmashell could not be switched: the next entry would hit
        // the same wall.
        if (CurrentWallpaper() == next) return;
    }
}

void App::onMonitorTick()
{
    const auto& cfg = Config::ConfigManager::GetInstance().GetConfig();

    bool shouldPause = false;
    if (cfg.pauseOnBattery && SystemMonitor::IsOnBattery()) shouldPause = true;
    if (!shouldPause && cfg.pauseOnFullscreen && SystemMonitor::IsFullscreenAppActive()) shouldPause = true;

    if (!shouldPause && cfg.pauseWhenHidden && !m_userPaused && !m_windows.isEmpty()) {
        bool allStale = true;
        for (WallpaperWindow* window : std::as_const(m_windows)) {
            if (window->msSinceLastPaint() < kHiddenThresholdMs) {
                allStale = false;
                break;
            }
        }
        shouldPause = allStale;
    }

    // Keep asking for a frame: the request only lands when the compositor considers
    // the surface visible again, which is how a hidden-pause is lifted.
    if (m_autoPaused) {
        for (WallpaperWindow* window : std::as_const(m_windows)) {
            window->requestUpdate();
        }
    }

    if (shouldPause != m_autoPaused) {
        m_autoPaused = shouldPause;
        applyPauseState();
    }

    // Every fifth tick (~15 s): cheap enough to catch a lost desktop quickly, rare
    // enough that the blocking D-Bus round trip does not ride on the pause polling.
    if (EffectiveBackend() == Config::BackendPlasma && ++m_plasmaCheckTicks >= 5) {
        m_plasmaCheckTicks = 0;
        reassertPlasmaWallpaper();
    }
}

void App::onMediaFailed(const QString& message)
{
    qWarning() << "WallpaperAnim: media error:" << message;
    if (m_tray && m_tray->isVisible()) {
        const auto& strings = Localization::Get();
        m_updateNoticeShown = false;
        m_tray->showMessage(QString::fromUtf8(strings.mediaLoadFailedTitle), message,
                            QSystemTrayIcon::Warning, 5000);
    }
}

void App::setupUpdater()
{
    m_updater = new Updater(this);
    connect(m_updater, &Updater::updateFound, this, &App::onUpdateFound);
    connect(m_updater, &Updater::upToDate, this, [this]() {
        m_updateAction->setVisible(false);
        m_manualUpdateCheck = false;
    });
    connect(m_updater, &Updater::checkFailed, this, [this](const QString& message) {
        qWarning() << "WallpaperAnim: update check failed:" << message;
        m_manualUpdateCheck = false;
    });
    connect(m_updater, &Updater::installed, this, [this]() {
        m_restartRequested = true;
        Quit();
    });

    // A failed check leaves the timestamp alone, so the next hourly poll retries it.
    const auto recordCheck = []() {
        auto& manager = Config::ConfigManager::GetInstance();
        manager.GetConfig().lastUpdateCheck = QDateTime::currentSecsSinceEpoch();
        manager.Save();
    };
    connect(m_updater, &Updater::updateFound, this, recordCheck);
    connect(m_updater, &Updater::upToDate, this, recordCheck);

    m_updateTimer = new QTimer(this);
    connect(m_updateTimer, &QTimer::timeout, this, &App::autoCheckForUpdates);
    m_updateTimer->start(kUpdatePollMs);
    QTimer::singleShot(kFirstUpdatePollMs, this, &App::autoCheckForUpdates);
}

void App::autoCheckForUpdates()
{
    const auto& cfg = Config::ConfigManager::GetInstance().GetConfig();
    if (!cfg.autoUpdateCheck) return;
    // A timestamp in the future (clock was wrong once) must not disable checks for good.
    const qint64 elapsed = QDateTime::currentSecsSinceEpoch() - cfg.lastUpdateCheck;
    if (elapsed >= 0 && elapsed < kUpdateCheckIntervalSecs) return;
    m_updater->Check();
}

void App::CheckForUpdates()
{
    m_manualUpdateCheck = true;
    m_updater->Check(); // joins an automatic check that is already in flight
}

void App::onUpdateFound()
{
    const bool manual = m_manualUpdateCheck;
    m_manualUpdateCheck = false;

    const QString version = m_updater->Available()->version;
    const auto& strings = Localization::Get();
    const QString notice = QString::fromUtf8(strings.updateAvailable).arg(version);

    const auto& cfg = Config::ConfigManager::GetInstance().GetConfig();
    if (!manual && cfg.skippedUpdateVersion == version.toStdString()) return;

    m_updateAction->setText(notice);
    m_updateAction->setVisible(true);

    if (manual) {
        // Queued: the prompt spins its own event loop, and the settings window has not
        // seen this signal yet.
        QMetaObject::invokeMethod(this, &App::showUpdatePrompt, Qt::QueuedConnection);
    } else if (m_tray->isVisible()) {
        m_updateNoticeShown = true;
        m_tray->showMessage(notice, QString::fromUtf8(strings.updateTrayBody),
                            QSystemTrayIcon::Information, 10000);
    }
}

void App::showUpdatePrompt()
{
    ShowSettings();
    m_settings->PromptUpdate();
    // "Skip this version" also retires the tray entry.
    const auto& available = m_updater->Available();
    const auto& cfg = Config::ConfigManager::GetInstance().GetConfig();
    if (!available || cfg.skippedUpdateVersion == available->version.toStdString()) {
        m_updateAction->setVisible(false);
    }
}

void App::ShowSettings()
{
    if (!m_settings) {
        m_settings = new SettingsWindow(this);
    }
    m_settings->show();
    m_settings->raise();
    m_settings->activateWindow();
}
