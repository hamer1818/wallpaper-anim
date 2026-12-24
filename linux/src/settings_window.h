#pragma once

#include <QWidget>

class App;
class YoutubeDownloader;

class QButtonGroup;
class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QListWidgetItem;
class QProgressBar;
class QPushButton;
class QSpinBox;
class QStackedWidget;

namespace Ui {
    class SettingRow;
    class WallpaperGrid;
}

// Qt Widgets replacement for the WinUI 3 MainWindow: library, add-new, playlists,
// settings and about, all writing to the same config.json the Windows build uses.
// Colours, icons and custom controls live in ui_theme.* and ui_widgets.*.
class SettingsWindow : public QWidget {
    Q_OBJECT

public:
    explicit SettingsWindow(App* app, QWidget* parent = nullptr);
    ~SettingsWindow() override;

    void RefreshLibrary();
    void RefreshPlaylists();
    void RefreshPlasmaStatus();

    // Asks whether to install the update the updater has found, and acts on the answer.
    void PromptUpdate();

protected:
    void closeEvent(QCloseEvent* event) override;

private Q_SLOTS:
    void onBrowseFile();
    void onDownloadClicked();
    void onDownloadProgress(int percent, const QString& statusLine);
    void onDownloadFinished(const QString& filePath, const QString& title);
    void onDownloadFailed(const QString& message);
    void onDeletePlaylist();
    void onPlaylistSelectionChanged();
    void onAddToPlaylist();
    void onRemoveSelectedFromPlaylist();
    void onActivePlaylistChanged(int index);
    void onPlasmaActivate();
    void onPlasmaRestore();

private:
    enum class Page { Library, Add, Playlists, Settings, About };

    QWidget* buildSidebar();
    QWidget* buildLibraryPage();
    QWidget* buildAddPage();
    QWidget* buildPlaylistPage();
    QWidget* buildSettingsPage();
    QWidget* buildAboutPage();
    QWidget* buildUpdateCard();
    void showPage(Page page);
    void applyTheme();
    void refreshUpdateUi();

    void loadSettingsIntoUi();
    void connectSettingSignals();
    void saveConfig();

    // Lists the library in `grid`, leaving out `excluded` paths.
    void fillGrid(Ui::WallpaperGrid* grid, const QStringList& excluded);
    QStringList selectedLibraryPaths() const;
    void showLibraryMenu(QListWidgetItem* item, const QPoint& globalPos);
    void applyFromLibrary(const QString& path);
    bool applyWallpaper(const QString& path, bool moveToFront);
    void removeFromLibrary(const QStringList& paths);
    void setDownloadStatus(const QString& text);
    QString createPlaylist();
    QString currentPlaylistName() const;

    App* m_app = nullptr;
    QStackedWidget* m_pages = nullptr;
    QButtonGroup* m_nav = nullptr;

    // Library
    QLabel* m_libraryHint = nullptr;
    QStackedWidget* m_libraryStack = nullptr; // the grid, or the "nothing here yet" page
    Ui::WallpaperGrid* m_library = nullptr;

    // Add
    QLineEdit* m_urlEdit = nullptr;
    QPushButton* m_downloadButton = nullptr;
    QProgressBar* m_downloadProgress = nullptr;
    QLabel* m_downloadStatus = nullptr;
    YoutubeDownloader* m_downloader = nullptr;

    // Playlists
    QWidget* m_noPlaylists = nullptr;
    QWidget* m_playlistPanel = nullptr;
    QListWidget* m_playlists = nullptr;
    QLabel* m_playlistTitle = nullptr;
    QLabel* m_playlistEmpty = nullptr;
    QListWidget* m_playlistItems = nullptr;
    QPushButton* m_playlistRemove = nullptr;
    QComboBox* m_activePlaylist = nullptr;
    QCheckBox* m_rotateEnabled = nullptr;
    QSpinBox* m_rotateInterval = nullptr;
    QCheckBox* m_rotateShuffle = nullptr;

    // Settings
    QComboBox* m_fitMode = nullptr;
    QSpinBox* m_maxFps = nullptr;
    QCheckBox* m_hardwareDecode = nullptr;
    QCheckBox* m_pauseFullscreen = nullptr;
    QCheckBox* m_pauseBattery = nullptr;
    QCheckBox* m_pauseHidden = nullptr;
    QCheckBox* m_autostart = nullptr;
    QComboBox* m_language = nullptr;
    QComboBox* m_backend = nullptr;
    QComboBox* m_layer = nullptr;
    Ui::SettingRow* m_backendRow = nullptr;
    Ui::SettingRow* m_layerRow = nullptr;
    Ui::SettingRow* m_plasmaRow = nullptr;
    QPushButton* m_plasmaActivate = nullptr;
    QPushButton* m_plasmaRestore = nullptr;

    // About and updates
    QLabel* m_link = nullptr;
    Ui::SettingRow* m_updateRow = nullptr; // its description is the update status
    Ui::SettingRow* m_updateProgressRow = nullptr;
    QPushButton* m_updateCheck = nullptr;
    QPushButton* m_updateInstall = nullptr;
    QProgressBar* m_updateProgress = nullptr;
    QCheckBox* m_updateAuto = nullptr;

    bool m_loading = false;
};
