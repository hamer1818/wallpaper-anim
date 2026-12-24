#include "settings_window.h"

#include "app.h"
#include "autostart.h"
#include "config.h"
#include "localization.h"
#include "plasma_integration.h"
#include "ui_widgets.h"
#include "updater.h"
#include "youtube.h"
#include "version.h"

#include <QApplication>
#include <QButtonGroup>
#include <QCloseEvent>
#include <QDesktopServices>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMessageBox>
#include <QProgressBar>
#include <QPushButton>
#include <QScreen>
#include <QScrollArea>
#include <QScrollBar>
#include <QShortcut>
#include <QStackedWidget>
#include <QStyleHints>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>

#include <algorithm>

namespace {

QString tr8(const char* utf8) { return QString::fromUtf8(utf8); }

constexpr int kPageMargin = 28;
constexpr int kMaxContentWidth = 820; // long rows are hard to follow from label to control

// Title, optional explanation, and an optional button on the right.
QLayout* pageHeader(const QString& title, QLabel* subtitle, QWidget* action = nullptr)
{
    auto* texts = new QVBoxLayout();
    texts->setSpacing(4);
    texts->addWidget(Ui::Heading(title, 1.7));
    if (subtitle) texts->addWidget(subtitle);

    auto* row = new QHBoxLayout();
    row->addLayout(texts, 1);
    if (action) row->addWidget(action, 0, Qt::AlignVCenter);
    return row;
}

QLabel* sectionTitle(const QString& text)
{
    QLabel* label = Ui::Heading(text, 1.05);
    label->setContentsMargins(2, 12, 0, 0);
    return label;
}

// A page that scrolls when the window is shorter than its content.
QScrollArea* scrollPage(QVBoxLayout** contentLayout)
{
    auto* content = new QWidget();
    content->setMaximumWidth(kMaxContentWidth);
    auto* layout = new QVBoxLayout(content);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(10);

    auto* page = new QWidget();
    page->setObjectName(QStringLiteral("scrollPage"));
    auto* outer = new QHBoxLayout(page);
    outer->setContentsMargins(kPageMargin, kPageMargin, kPageMargin, kPageMargin);
    outer->addWidget(content, 100);
    outer->addStretch(1);

    auto* scrollArea = new QScrollArea();
    scrollArea->setWidgetResizable(true);
    scrollArea->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scrollArea->setFrameShape(QFrame::NoFrame);
    scrollArea->setWidget(page);
    *contentLayout = layout;
    return scrollArea;
}

QString displayName(const Config::WallpaperHistoryItem& entry)
{
    return entry.name.empty() ? QFileInfo(QString::fromStdString(entry.path)).completeBaseName()
                              : QString::fromStdString(entry.name);
}

QString typeName(int type)
{
    switch (type) {
    case 1: return QStringLiteral("GIF");
    case 2: return tr8(Localization::Get().typeShader);
    case 3: return QStringLiteral("YouTube");
    default: return QStringLiteral("Video");
    }
}

Config::Playlist* findPlaylist(const QString& name)
{
    auto& playlists = Config::ConfigManager::GetInstance().GetConfig().playlists;
    const auto it = std::find_if(playlists.begin(), playlists.end(),
                                 [name = name.toStdString()](const Config::Playlist& p) { return p.name == name; });
    return it == playlists.end() ? nullptr : &*it;
}

void addToPlaylist(Config::Playlist& playlist, const QStringList& paths)
{
    for (const QString& path : paths) {
        const std::string utf8Path = path.toStdString();
        if (std::find(playlist.paths.begin(), playlist.paths.end(), utf8Path) == playlist.paths.end()) {
            playlist.paths.push_back(utf8Path);
        }
    }
}

} // namespace

SettingsWindow::SettingsWindow(App* app, QWidget* parent) : QWidget(parent), m_app(app)
{
    const auto& strings = Localization::Get();
    setWindowTitle(tr8(strings.appName));
    setAttribute(Qt::WA_StyledBackground);
    resize(1040, 700);
    setMinimumSize(760, 500);

    m_downloader = new YoutubeDownloader(this);
    connect(m_downloader, &YoutubeDownloader::progress, this, &SettingsWindow::onDownloadProgress);
    connect(m_downloader, &YoutubeDownloader::finished, this, &SettingsWindow::onDownloadFinished);
    connect(m_downloader, &YoutubeDownloader::failed, this, &SettingsWindow::onDownloadFailed);

    m_pages = new QStackedWidget(this);
    // Same order as the Page enum.
    m_pages->addWidget(buildLibraryPage());
    m_pages->addWidget(buildAddPage());
    m_pages->addWidget(buildPlaylistPage());
    m_pages->addWidget(buildSettingsPage());
    m_pages->addWidget(buildAboutPage());

    auto* layout = new QHBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    layout->addWidget(buildSidebar());
    layout->addWidget(m_pages, 1);

    applyTheme();
    connect(QGuiApplication::styleHints(), &QStyleHints::colorSchemeChanged, this, &SettingsWindow::applyTheme);

    loadSettingsIntoUi();
    connectSettingSignals();
    RefreshLibrary();
    RefreshPlaylists();
    RefreshPlasmaStatus();
    showPage(Page::Library);
    m_nav->button(static_cast<int>(Page::Library))->setFocus();

    if (m_app) {
        connect(m_app, &App::wallpaperChanged, this, [this](const QString&) {
            RefreshLibrary();
            RefreshPlasmaStatus(); // applying a wallpaper may have taken over the desktop
        });
    }
}

SettingsWindow::~SettingsWindow() = default;

void SettingsWindow::saveConfig()
{
    Config::ConfigManager::GetInstance().Save();
}

// ---------------------------------------------------------------- Navigation

QWidget* SettingsWindow::buildSidebar()
{
    const auto& strings = Localization::Get();

    auto* sidebar = new QWidget();
    sidebar->setObjectName(QStringLiteral("sidebar"));
    sidebar->setAttribute(Qt::WA_StyledBackground);
    sidebar->setFixedWidth(212);
    auto* layout = new QVBoxLayout(sidebar);
    layout->setContentsMargins(12, 24, 12, 16);
    layout->setSpacing(4);

    QLabel* name = Ui::Heading(tr8(strings.appName), 1.25);
    name->setContentsMargins(12, 0, 0, 14);
    layout->addWidget(name);

    m_nav = new QButtonGroup(this);
    const auto add = [&](Page page, Ui::Glyph glyph, const char* text) {
        auto* button = new QPushButton(QStringLiteral("  ") + tr8(text));
        button->setCheckable(true);
        button->setCursor(Qt::PointingHandCursor);
        Ui::SetGlyph(button, glyph);
        m_nav->addButton(button, static_cast<int>(page));
        layout->addWidget(button);
    };
    add(Page::Library, Ui::Glyph::Library, strings.tabLibrary);
    add(Page::Add, Ui::Glyph::Add, strings.tabAddNew);
    add(Page::Playlists, Ui::Glyph::Playlist, strings.tabPlaylists);
    layout->addStretch(1);
    add(Page::Settings, Ui::Glyph::Settings, strings.tabSettings);
    add(Page::About, Ui::Glyph::Info, strings.tabAbout);

    connect(m_nav, &QButtonGroup::idClicked, this, [this](int id) { showPage(static_cast<Page>(id)); });
    return sidebar;
}

void SettingsWindow::showPage(Page page)
{
    m_nav->button(static_cast<int>(page))->setChecked(true);
    m_pages->setCurrentIndex(static_cast<int>(page));
}

void SettingsWindow::applyTheme()
{
    setStyleSheet(Ui::StyleSheet());
    Ui::RefreshGlyphs(this);
    if (m_link) {
        m_link->setText(QStringLiteral("<a style=\"color:%1\" href=\"https://github.com/hamer1818/wallpaper-anim\">%2</a>")
                            .arg(Ui::Colors().accentText.name(), tr8(Localization::Get().projectPage)));
    }
}

// ---------------------------------------------------------------- Library page

QWidget* SettingsWindow::buildLibraryPage()
{
    const auto& strings = Localization::Get();

    auto* page = new QWidget();
    auto* layout = new QVBoxLayout(page);
    // The grid keeps room for its own scrollbar on the right.
    layout->setContentsMargins(kPageMargin, kPageMargin, 8, 0);
    layout->setSpacing(18);

    QPushButton* addButton = Ui::PrimaryButton(tr8(strings.tabAddNew));
    Ui::SetGlyph(addButton, Ui::Glyph::Add);
    connect(addButton, &QPushButton::clicked, this, [this]() { showPage(Page::Add); });
    m_libraryHint = Ui::MutedLabel(tr8(strings.librarySubtitle));
    QLayout* header = pageHeader(tr8(strings.tabLibrary), m_libraryHint, addButton);
    header->setContentsMargins(0, 0, kPageMargin - 8, 0);
    layout->addLayout(header);

    m_library = new Ui::WallpaperGrid(Ui::WallpaperGrid::Mode::Browse);
    m_library->setAccessibleName(tr8(strings.tabLibrary));
    connect(m_library, &QListWidget::itemClicked, this, [this](QListWidgetItem* item) {
        // Ctrl/Shift clicks build a selection for the menu instead.
        if (QApplication::keyboardModifiers() & (Qt::ControlModifier | Qt::ShiftModifier)) return;
        const QString path = item->data(Ui::WallpaperGrid::PathRole).toString();
        // Queued: applying rebuilds the list, which is still handling this very click.
        QTimer::singleShot(0, this, [this, path]() { applyFromLibrary(path); });
    });
    connect(m_library, &Ui::WallpaperGrid::menuRequested, this, &SettingsWindow::showLibraryMenu);
    for (const auto key : {Qt::Key_Return, Qt::Key_Enter}) {
        auto* apply = new QShortcut(key, m_library, nullptr, nullptr, Qt::WidgetShortcut);
        connect(apply, &QShortcut::activated, this, [this]() {
            if (const QListWidgetItem* item = m_library->currentItem()) {
                applyFromLibrary(item->data(Ui::WallpaperGrid::PathRole).toString());
            }
        });
    }
    auto* remove = new QShortcut(Qt::Key_Delete, m_library, nullptr, nullptr, Qt::WidgetShortcut);
    connect(remove, &QShortcut::activated, this, [this]() { removeFromLibrary(selectedLibraryPaths()); });

    auto* empty = new QWidget();
    auto* emptyLayout = new QVBoxLayout(empty);
    emptyLayout->setContentsMargins(0, 0, kPageMargin, kPageMargin * 2);
    emptyLayout->setSpacing(10);
    emptyLayout->addStretch(1);
    emptyLayout->addWidget(Ui::Heading(tr8(strings.emptyTitle), 1.3), 0, Qt::AlignHCenter);
    QLabel* emptyHint = Ui::MutedLabel(tr8(strings.noHistory));
    emptyHint->setAlignment(Qt::AlignHCenter);
    emptyLayout->addWidget(emptyHint);
    emptyLayout->addStretch(1);

    m_libraryStack = new QStackedWidget();
    m_libraryStack->addWidget(m_library);
    m_libraryStack->addWidget(empty);
    layout->addWidget(m_libraryStack, 1);
    return page;
}

void SettingsWindow::fillGrid(Ui::WallpaperGrid* grid, const QStringList& excluded)
{
    const auto& strings = Localization::Get();
    const auto& cfg = Config::ConfigManager::GetInstance().GetConfig();
    const bool browsing = grid->mode() == Ui::WallpaperGrid::Mode::Browse;

    for (const auto& entry : cfg.history) {
        const QString path = QString::fromStdString(entry.path);
        if (excluded.contains(path)) continue;
        const bool missing = !QFileInfo::exists(path);
        const bool active = browsing && entry.path == cfg.lastVideoPath;

        QListWidgetItem* item = grid->AddWallpaper(
            path, displayName(entry), QString::fromStdString(entry.thumbPath),
            missing ? tr8(strings.fileMissing) : active ? tr8(strings.inUse) : typeName(entry.type));
        item->setData(Ui::WallpaperGrid::ActiveRole, active);
        item->setData(Ui::WallpaperGrid::MissingRole, missing);
    }
}

void SettingsWindow::RefreshLibrary()
{
    if (!m_library) return;

    // Rebuilding resets the scroll position, which would throw the user back to the top
    // on every click.
    const int scroll = m_library->verticalScrollBar()->value();
    m_library->clear();
    fillGrid(m_library, {});
    m_library->doItemsLayout();
    m_library->verticalScrollBar()->setValue(scroll);

    const bool empty = m_library->count() == 0;
    m_libraryStack->setCurrentIndex(empty ? 1 : 0);
    m_libraryHint->setVisible(!empty);
}

QStringList SettingsWindow::selectedLibraryPaths() const
{
    QStringList paths;
    const QList<QListWidgetItem*> selected = m_library->selectedItems();
    for (const QListWidgetItem* item : selected) paths << item->data(Ui::WallpaperGrid::PathRole).toString();
    return paths;
}

void SettingsWindow::showLibraryMenu(QListWidgetItem* item, const QPoint& globalPos)
{
    const auto& strings = Localization::Get();
    const QString path = item->data(Ui::WallpaperGrid::PathRole).toString();
    // The menu acts on the whole selection when it was opened on part of it.
    QStringList paths = selectedLibraryPaths();
    if (!paths.contains(path)) paths = {path};

    QMenu menu(this);
    QAction* apply = menu.addAction(tr8(strings.applyBtn));
    apply->setEnabled(paths.size() == 1);

    QMenu* playlistMenu = menu.addMenu(tr8(strings.addSelectedBtn));
    for (const auto& playlist : Config::ConfigManager::GetInstance().GetConfig().playlists) {
        const QString name = QString::fromStdString(playlist.name);
        QAction* action = playlistMenu->addAction(QString(name).replace(QLatin1Char('&'), QStringLiteral("&&")));
        action->setData(name);
        const bool all = std::all_of(paths.cbegin(), paths.cend(), [&](const QString& p) {
            return std::find(playlist.paths.begin(), playlist.paths.end(), p.toStdString()) != playlist.paths.end();
        });
        action->setCheckable(true);
        action->setChecked(all);
    }
    if (!playlistMenu->isEmpty()) playlistMenu->addSeparator();
    QAction* newPlaylist = playlistMenu->addAction(tr8(strings.newPlaylistBtn));

    menu.addSeparator();
    QAction* remove = menu.addAction(tr8(strings.remove));

    QAction* chosen = menu.exec(globalPos);
    if (!chosen) return;
    if (chosen == apply) {
        applyFromLibrary(path);
    } else if (chosen == remove) {
        removeFromLibrary(paths);
    } else {
        const QString name = chosen == newPlaylist ? createPlaylist() : chosen->data().toString();
        Config::Playlist* playlist = findPlaylist(name);
        if (!playlist) return;
        if (chosen == newPlaylist || chosen->isChecked()) {
            addToPlaylist(*playlist, paths);
        } else {
            // It was ticked: everything here is already in the list, so take it out.
            std::erase_if(playlist->paths,
                          [&](const std::string& p) { return paths.contains(QString::fromStdString(p)); });
        }
        saveConfig();
        RefreshPlaylists();
    }
}

void SettingsWindow::applyFromLibrary(const QString& path)
{
    // The card stays where it is; moving it to the front would pull it from under the mouse.
    applyWallpaper(path, false);
    m_library->clearSelection();
}

bool SettingsWindow::applyWallpaper(const QString& path, bool moveToFront)
{
    if (path.isEmpty() || !m_app) return false;

    const auto& strings = Localization::Get();
    QString error;
    if (!m_app->ApplyWallpaper(path, &error, moveToFront)) {
        QMessageBox::warning(this, tr8(strings.mediaLoadFailedTitle),
                             error.isEmpty() ? tr8(strings.mediaLoadFailed) : error);
        return false;
    }
    return true;
}

void SettingsWindow::removeFromLibrary(const QStringList& paths)
{
    if (paths.isEmpty()) return;

    const auto& strings = Localization::Get();
    QMessageBox box(this);
    box.setIcon(QMessageBox::Question);
    box.setWindowTitle(tr8(strings.removeConfirmTitle));
    box.setText(paths.size() == 1 ? tr8(strings.removeConfirmBody)
                                  : tr8(strings.removeConfirmMany).arg(paths.size()));
    box.setInformativeText(tr8(strings.removeConfirmFiles));
    auto* accept = box.addButton(tr8(strings.remove), QMessageBox::AcceptRole);
    box.setDefaultButton(box.addButton(tr8(strings.cancelBtn), QMessageBox::RejectRole));
    box.exec();
    if (box.clickedButton() != accept) return;

    auto& manager = Config::ConfigManager::GetInstance();
    auto& cfg = manager.GetConfig();
    const QString downloadsDir = QString::fromStdString(Config::DownloadsDir());

    for (const QString& path : paths) {
        const std::string utf8Path = path.toStdString();
        auto entry = std::find_if(cfg.history.begin(), cfg.history.end(),
                                  [&](const Config::WallpaperHistoryItem& item) { return item.path == utf8Path; });
        if (entry == cfg.history.end()) continue;

        // The thumbnail is ours, so it always goes. The media file only goes when the app
        // downloaded it: a user's own file is never deleted.
        if (!entry->thumbPath.empty()) QFile::remove(QString::fromStdString(entry->thumbPath));
        if (path.startsWith(downloadsDir + QLatin1Char('/'))) QFile::remove(path);

        cfg.history.erase(entry);

        for (auto& playlist : cfg.playlists) std::erase(playlist.paths, utf8Path);

        if (cfg.lastVideoPath == utf8Path) cfg.lastVideoPath.clear();
    }
    manager.Save();

    RefreshLibrary();
    RefreshPlaylists();
}

// ---------------------------------------------------------------- Add page

QWidget* SettingsWindow::buildAddPage()
{
    const auto& strings = Localization::Get();

    QVBoxLayout* layout = nullptr;
    QWidget* page = scrollPage(&layout);
    layout->addLayout(pageHeader(tr8(strings.tabAddNew), Ui::MutedLabel(tr8(strings.addSubtitle))));
    layout->addSpacing(8);

    const auto addCard = [&](const char* title, const char* description) {
        auto* card = new Ui::Card();
        auto* cardLayout = new QVBoxLayout(card);
        cardLayout->setContentsMargins(20, 18, 20, 20);
        cardLayout->setSpacing(6);
        cardLayout->addWidget(Ui::Heading(tr8(title), 1.1));
        cardLayout->addWidget(Ui::MutedLabel(tr8(description)));
        cardLayout->addSpacing(8);
        layout->addWidget(card);
        return cardLayout;
    };

    QVBoxLayout* localLayout = addCard(strings.localFile, strings.localFileDesc);
    QPushButton* browseButton = Ui::PrimaryButton(tr8(strings.browseBtn));
    Ui::SetGlyph(browseButton, Ui::Glyph::File);
    connect(browseButton, &QPushButton::clicked, this, &SettingsWindow::onBrowseFile);
    localLayout->addWidget(browseButton, 0, Qt::AlignLeft);

    QVBoxLayout* youtubeLayout = addCard(strings.youtubeVideo, strings.youtubeDesc);
    auto* urlRow = new QHBoxLayout();
    m_urlEdit = new QLineEdit();
    m_urlEdit->setAccessibleName(tr8(strings.urlLabel));
    m_urlEdit->setPlaceholderText(tr8(strings.youtubePlaceholder));
    urlRow->addWidget(m_urlEdit, 1);
    m_downloadButton = Ui::PrimaryButton(tr8(strings.downloadPlayBtn));
    Ui::SetGlyph(m_downloadButton, Ui::Glyph::Download);
    connect(m_downloadButton, &QPushButton::clicked, this, &SettingsWindow::onDownloadClicked);
    connect(m_urlEdit, &QLineEdit::returnPressed, m_downloadButton, &QPushButton::click);
    urlRow->addWidget(m_downloadButton);
    youtubeLayout->addLayout(urlRow);

    m_downloadProgress = new QProgressBar();
    m_downloadProgress->setTextVisible(false); // the line below says it
    m_downloadProgress->setRange(0, 100);
    m_downloadProgress->setValue(0);
    m_downloadProgress->setVisible(false);
    youtubeLayout->addWidget(m_downloadProgress);

    m_downloadStatus = Ui::MutedLabel(QString());
    m_downloadStatus->setVisible(false);
    youtubeLayout->addWidget(m_downloadStatus);

    if (!YoutubeDownloader::IsAvailable()) {
        m_downloadButton->setEnabled(false);
        setDownloadStatus(tr8(strings.ytDlpMissing));
    }

    layout->addStretch(1);
    return page;
}

void SettingsWindow::setDownloadStatus(const QString& text)
{
    m_downloadStatus->setText(text);
    m_downloadStatus->setVisible(!text.isEmpty());
}

void SettingsWindow::onBrowseFile()
{
    const auto& strings = Localization::Get();
    const QString path = QFileDialog::getOpenFileName(this, tr8(strings.fileDialogTitle), QDir::homePath(),
                                                      tr8(strings.fileDialogFilter));
    if (path.isEmpty() || !m_app) return;

    if (applyWallpaper(path, true)) showPage(Page::Library);
}

void SettingsWindow::onDownloadClicked()
{
    const auto& strings = Localization::Get();
    const QString url = m_urlEdit->text().trimmed();
    if (url.isEmpty()) return;

    if (!YoutubeDownloader::IsAvailable()) {
        setDownloadStatus(tr8(strings.ytDlpMissing));
        return;
    }

    int maxHeight = 1080;
    for (QScreen* screen : QApplication::screens()) {
        maxHeight = qMax(maxHeight, static_cast<int>(screen->size().height() * screen->devicePixelRatio()));
    }

    m_downloadButton->setEnabled(false);
    m_downloadProgress->setVisible(true);
    m_downloadProgress->setValue(0);
    setDownloadStatus(tr8(strings.downloadStarting));
    m_downloader->Start(url, maxHeight);
}

void SettingsWindow::onDownloadProgress(int percent, const QString& statusLine)
{
    Q_UNUSED(statusLine);
    const auto& strings = Localization::Get();
    m_downloadProgress->setValue(qBound(0, percent, 100));
    setDownloadStatus(QStringLiteral("%1 %2%").arg(tr8(strings.downloading)).arg(percent));
}

void SettingsWindow::onDownloadFinished(const QString& filePath, const QString& title)
{
    const auto& strings = Localization::Get();
    m_downloadButton->setEnabled(true);
    setDownloadStatus(tr8(strings.downloadComplete));

    m_downloadProgress->setVisible(false);

    if (!applyWallpaper(filePath, true)) return;

    // Mark it as an app-managed download so removing it also deletes the file.
    auto& manager = Config::ConfigManager::GetInstance();
    auto& cfg = manager.GetConfig();
    const std::string utf8Path = filePath.toStdString();
    for (auto& item : cfg.history) {
        if (item.path != utf8Path) continue;
        item.type = 3;
        if (!title.isEmpty()) item.name = title.toStdString();
        break;
    }
    manager.Save();

    m_urlEdit->clear();
    RefreshLibrary();
    showPage(Page::Library);
}

void SettingsWindow::onDownloadFailed(const QString& message)
{
    const auto& strings = Localization::Get();
    m_downloadButton->setEnabled(true);
    m_downloadProgress->setVisible(false);
    setDownloadStatus(QStringLiteral("%1: %2").arg(tr8(strings.videoDownloadFailed), message));
}

// ---------------------------------------------------------------- Playlists page

QWidget* SettingsWindow::buildPlaylistPage()
{
    const auto& strings = Localization::Get();

    QVBoxLayout* layout = nullptr;
    QWidget* page = scrollPage(&layout);
    layout->addLayout(pageHeader(tr8(strings.tabPlaylists), Ui::MutedLabel(tr8(strings.playlistDesc))));

    auto* rotation = new Ui::Card();
    m_rotateEnabled = new Ui::ToggleSwitch();
    rotation->AddRow(tr8(strings.playlistTitle), QString(), m_rotateEnabled);
    m_activePlaylist = new Ui::ComboBox();
    m_activePlaylist->setMinimumWidth(200);
    rotation->AddRow(tr8(strings.activePlaylistLabel), tr8(strings.playlistHint), m_activePlaylist);
    m_rotateInterval = new Ui::SpinBox();
    m_rotateInterval->setRange(1, 1440);
    m_rotateInterval->setSuffix(tr8(strings.minutesSuffix));
    m_rotateInterval->setMinimumWidth(110);
    rotation->AddRow(tr8(strings.playlistIntervalLabel), QString(), m_rotateInterval);
    m_rotateShuffle = new Ui::ToggleSwitch();
    rotation->AddRow(tr8(strings.playlistShuffle), QString(), m_rotateShuffle);
    layout->addSpacing(8);
    layout->addWidget(rotation);

    auto* newButton = new QPushButton(tr8(strings.newPlaylistBtn));
    Ui::SetGlyph(newButton, Ui::Glyph::Add);
    connect(newButton, &QPushButton::clicked, this, [this]() { createPlaylist(); });
    auto* listsHeader = new QHBoxLayout();
    listsHeader->setContentsMargins(0, 12, 0, 0);
    listsHeader->addWidget(Ui::Heading(tr8(strings.playlistsHeader), 1.05), 1);
    listsHeader->addWidget(newButton);
    layout->addLayout(listsHeader);

    auto* noLists = new Ui::Card();
    auto* noListsLayout = new QVBoxLayout(noLists);
    noListsLayout->setContentsMargins(20, 24, 20, 24);
    noListsLayout->addWidget(Ui::MutedLabel(tr8(strings.noPlaylists)));
    m_noPlaylists = noLists;
    layout->addWidget(noLists);

    // Lists on the left, the wallpapers of the selected one on the right.
    auto* lists = new Ui::Card();
    m_playlistPanel = lists;
    auto* listsLayout = new QHBoxLayout(lists);
    listsLayout->setContentsMargins(12, 12, 18, 14);
    listsLayout->setSpacing(18);

    m_playlists = new QListWidget();
    m_playlists->setProperty("plain", true);
    m_playlists->setAccessibleName(tr8(strings.playlistsHeader));
    m_playlists->setFixedWidth(190);
    connect(m_playlists, &QListWidget::currentRowChanged, this, [this](int) { onPlaylistSelectionChanged(); });
    listsLayout->addWidget(m_playlists);

    auto* right = new QVBoxLayout();
    right->setSpacing(8);
    auto* titleRow = new QHBoxLayout();
    m_playlistTitle = Ui::Heading(QString(), 1.1);
    m_playlistTitle->setTextFormat(Qt::PlainText);
    m_playlistTitle->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    titleRow->addWidget(m_playlistTitle, 1);
    auto* addButton = new QPushButton(tr8(strings.addBtn));
    addButton->setToolTip(tr8(strings.addWallpapersBtn));
    Ui::SetGlyph(addButton, Ui::Glyph::Add);
    connect(addButton, &QPushButton::clicked, this, &SettingsWindow::onAddToPlaylist);
    titleRow->addWidget(addButton);
    auto* deleteButton = new QPushButton();
    Ui::SetGlyph(deleteButton, Ui::Glyph::Trash);
    deleteButton->setToolTip(tr8(strings.deletePlaylistBtn));
    deleteButton->setAccessibleName(tr8(strings.deletePlaylistBtn));
    connect(deleteButton, &QPushButton::clicked, this, &SettingsWindow::onDeletePlaylist);
    titleRow->addWidget(deleteButton);
    right->addLayout(titleRow);

    m_playlistEmpty = Ui::MutedLabel(tr8(strings.playlistEmpty));
    m_playlistEmpty->setAlignment(Qt::AlignTop | Qt::AlignLeft);
    m_playlistItems = new QListWidget();
    m_playlistItems->setProperty("plain", true);
    m_playlistItems->setAccessibleName(tr8(strings.playlistsHeader));
    m_playlistItems->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_playlistItems->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_playlistItems->setMinimumHeight(170);
    right->addWidget(m_playlistEmpty, 1);
    right->addWidget(m_playlistItems, 1);

    m_playlistRemove = new QPushButton(tr8(strings.removeSelectedBtn));
    m_playlistRemove->setEnabled(false);
    connect(m_playlistRemove, &QPushButton::clicked, this, &SettingsWindow::onRemoveSelectedFromPlaylist);
    connect(m_playlistItems, &QListWidget::itemSelectionChanged, this,
            [this]() { m_playlistRemove->setEnabled(!m_playlistItems->selectedItems().isEmpty()); });
    right->addWidget(m_playlistRemove, 0, Qt::AlignLeft);
    listsLayout->addLayout(right, 1);
    layout->addWidget(lists, 1);
    layout->addStretch(0);
    return page;
}

QString SettingsWindow::currentPlaylistName() const
{
    if (!m_playlists) return {};
    QListWidgetItem* item = m_playlists->currentItem();
    return item ? item->text() : QString();
}

void SettingsWindow::RefreshPlaylists()
{
    if (!m_playlists || !m_activePlaylist) return;

    const auto& strings = Localization::Get();
    const auto& cfg = Config::ConfigManager::GetInstance().GetConfig();
    const QString previousSelection = currentPlaylistName();

    m_loading = true;

    m_playlists->clear();
    for (const auto& playlist : cfg.playlists) {
        m_playlists->addItem(QString::fromStdString(playlist.name));
    }

    m_activePlaylist->clear();
    m_activePlaylist->addItem(tr8(strings.allLibraryItem), QString());
    for (const auto& playlist : cfg.playlists) {
        const QString name = QString::fromStdString(playlist.name);
        m_activePlaylist->addItem(name, name);
    }
    const QString active = QString::fromStdString(cfg.activePlaylist);
    const int activeIndex = qMax(0, m_activePlaylist->findData(active));
    m_activePlaylist->setCurrentIndex(activeIndex);

    if (!previousSelection.isEmpty()) {
        const auto matches = m_playlists->findItems(previousSelection, Qt::MatchExactly);
        if (!matches.isEmpty()) m_playlists->setCurrentItem(matches.first());
    }
    if (!m_playlists->currentItem() && m_playlists->count() > 0) m_playlists->setCurrentRow(0);

    m_noPlaylists->setVisible(cfg.playlists.empty());
    m_playlistPanel->setVisible(!cfg.playlists.empty());

    m_loading = false;
    onPlaylistSelectionChanged();
}

void SettingsWindow::onPlaylistSelectionChanged()
{
    if (!m_playlistItems) return;
    m_playlistItems->clear();

    const QString name = currentPlaylistName();
    m_playlistTitle->setText(name);
    if (const Config::Playlist* playlist = findPlaylist(name)) {
        const auto& history = Config::ConfigManager::GetInstance().GetConfig().history;
        for (const auto& path : playlist->paths) {
            const auto entry = std::find_if(history.begin(), history.end(),
                                            [&](const Config::WallpaperHistoryItem& h) { return h.path == path; });
            const QString qpath = QString::fromStdString(path);
            auto* item = new QListWidgetItem(entry != history.end() ? displayName(*entry)
                                                                    : QFileInfo(qpath).completeBaseName());
            item->setData(Qt::UserRole, qpath);
            item->setToolTip(qpath);
            m_playlistItems->addItem(item);
        }
    }
    const bool empty = m_playlistItems->count() == 0;
    m_playlistEmpty->setVisible(empty);
    m_playlistItems->setVisible(!empty);
    m_playlistRemove->setVisible(!empty);
    m_playlistRemove->setEnabled(false);
}

// Asks for a name and returns it, or an empty string if the user backed out. An existing
// name selects that list.
QString SettingsWindow::createPlaylist()
{
    const auto& strings = Localization::Get();
    QInputDialog dialog(this);
    dialog.setWindowTitle(tr8(strings.newPlaylistBtn));
    dialog.setLabelText(tr8(strings.newPlaylistPlaceholder));
    dialog.setOkButtonText(tr8(strings.createBtn));
    dialog.setCancelButtonText(tr8(strings.cancelBtn));
    if (dialog.exec() != QDialog::Accepted) return {};
    const QString name = dialog.textValue().trimmed();
    if (name.isEmpty()) return {};

    if (!findPlaylist(name)) {
        Config::Playlist playlist;
        playlist.name = name.toStdString();
        Config::ConfigManager::GetInstance().GetConfig().playlists.push_back(std::move(playlist));
        saveConfig();
    }
    RefreshPlaylists();
    const auto matches = m_playlists->findItems(name, Qt::MatchExactly | Qt::MatchCaseSensitive);
    if (!matches.isEmpty()) m_playlists->setCurrentItem(matches.first());
    return name;
}

void SettingsWindow::onDeletePlaylist()
{
    const QString name = currentPlaylistName();
    if (name.isEmpty()) return;

    const auto& strings = Localization::Get();
    QMessageBox box(this);
    box.setIcon(QMessageBox::Question);
    box.setWindowTitle(tr8(strings.deletePlaylistBtn));
    box.setTextFormat(Qt::PlainText);
    box.setText(tr8(strings.deletePlaylistConfirm).arg(name));
    auto* accept = box.addButton(tr8(strings.deleteBtn), QMessageBox::AcceptRole);
    box.setDefaultButton(box.addButton(tr8(strings.cancelBtn), QMessageBox::RejectRole));
    box.exec();
    if (box.clickedButton() != accept) return;

    auto& manager = Config::ConfigManager::GetInstance();
    auto& cfg = manager.GetConfig();
    const std::string utf8Name = name.toStdString();

    cfg.playlists.erase(std::remove_if(cfg.playlists.begin(), cfg.playlists.end(),
                                       [&](const Config::Playlist& p) { return p.name == utf8Name; }),
                        cfg.playlists.end());
    if (cfg.activePlaylist == utf8Name) cfg.activePlaylist.clear();
    manager.Save();

    RefreshPlaylists();
    if (m_app) m_app->RefreshRotationTimer();
}

void SettingsWindow::onAddToPlaylist()
{
    const auto& strings = Localization::Get();
    const QString name = currentPlaylistName();
    const Config::Playlist* playlist = findPlaylist(name);
    if (!playlist) return;

    QStringList present;
    for (const auto& path : playlist->paths) present << QString::fromStdString(path);

    QDialog dialog(this);
    dialog.setWindowTitle(tr8(strings.addWallpapersBtn));
    dialog.resize(760, 560);
    auto* layout = new QVBoxLayout(&dialog);
    layout->setContentsMargins(20, 18, 12, 18);
    layout->setSpacing(12);

    auto* grid = new Ui::WallpaperGrid(Ui::WallpaperGrid::Mode::Picker);
    fillGrid(grid, present);
    layout->addWidget(Ui::MutedLabel(tr8(grid->count() > 0 ? strings.pickWallpapers : strings.nothingToAdd)));
    layout->addWidget(grid, 1);

    auto* buttons = new QDialogButtonBox();
    QPushButton* accept = Ui::PrimaryButton(tr8(strings.addBtn));
    accept->setEnabled(false);
    buttons->addButton(accept, QDialogButtonBox::AcceptRole);
    buttons->addButton(new QPushButton(tr8(strings.cancelBtn)), QDialogButtonBox::RejectRole);
    layout->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    connect(grid, &QListWidget::itemSelectionChanged, &dialog,
            [grid, accept]() { accept->setEnabled(!grid->selectedItems().isEmpty()); });

    if (dialog.exec() != QDialog::Accepted) return;

    QStringList chosen;
    for (int i = 0; i < grid->count(); ++i) { // library order, not click order
        if (grid->item(i)->isSelected()) chosen << grid->item(i)->data(Ui::WallpaperGrid::PathRole).toString();
    }
    // Looked up again: rotation or a finished download may have run while the dialog was open.
    if (Config::Playlist* target = findPlaylist(name)) {
        addToPlaylist(*target, chosen);
        saveConfig();
        onPlaylistSelectionChanged();
    }
}

void SettingsWindow::onRemoveSelectedFromPlaylist()
{
    Config::Playlist* playlist = findPlaylist(currentPlaylistName());
    if (!playlist) return;

    const QList<QListWidgetItem*> selected = m_playlistItems->selectedItems();
    if (selected.isEmpty()) return;
    for (const QListWidgetItem* item : selected) {
        std::erase(playlist->paths, item->data(Qt::UserRole).toString().toStdString());
    }
    saveConfig();
    onPlaylistSelectionChanged();
}

void SettingsWindow::onActivePlaylistChanged(int index)
{
    if (m_loading || !m_activePlaylist) return;
    auto& manager = Config::ConfigManager::GetInstance();
    manager.GetConfig().activePlaylist = m_activePlaylist->itemData(index).toString().toStdString();
    manager.Save();
    if (m_app) m_app->RefreshRotationTimer();
}

// ---------------------------------------------------------------- Settings page

QWidget* SettingsWindow::buildSettingsPage()
{
    const auto& strings = Localization::Get();

    QVBoxLayout* layout = nullptr;
    QWidget* page = scrollPage(&layout);
    layout->addLayout(pageHeader(tr8(strings.tabSettings), nullptr));

    const auto addSection = [&](const char* title) {
        layout->addWidget(sectionTitle(tr8(title)));
        auto* card = new Ui::Card();
        layout->addWidget(card);
        return card;
    };
    const auto comboBox = []() {
        auto* box = new Ui::ComboBox();
        box->setMinimumWidth(230);
        return box;
    };

    // Playback
    Ui::Card* playback = addSection(strings.performance);
    m_fitMode = comboBox();
    m_fitMode->addItem(tr8(strings.fitFill), 0);
    m_fitMode->addItem(tr8(strings.fitFitLetterbox), 1);
    m_fitMode->addItem(tr8(strings.fitStretch), 2);
    m_fitMode->addItem(tr8(strings.fitCenter), 3);
    playback->AddRow(tr8(strings.fitModeLabel), tr8(strings.fitModeDesc), m_fitMode);

    m_maxFps = new Ui::SpinBox();
    m_maxFps->setMinimumWidth(230);
    m_maxFps->setRange(0, 240);
    m_maxFps->setSpecialValueText(tr8(strings.fpsAuto));
    playback->AddRow(tr8(strings.maxFps), tr8(strings.maxFpsDesc), m_maxFps);

    m_hardwareDecode = new Ui::ToggleSwitch();
    playback->AddRow(tr8(strings.hwdecLabel), tr8(strings.hwdecDesc), m_hardwareDecode);

    // Power saving
    Ui::Card* power = addSection(strings.powerSaving);
    m_pauseHidden = new Ui::ToggleSwitch();
    power->AddRow(tr8(strings.pauseHidden), tr8(strings.pauseHiddenDesc), m_pauseHidden);
    m_pauseBattery = new Ui::ToggleSwitch();
    power->AddRow(tr8(strings.pauseBattery), tr8(strings.pauseBatteryDesc), m_pauseBattery);
    m_pauseFullscreen = new Ui::ToggleSwitch();
    power->AddRow(tr8(strings.pauseFullscreen), tr8(strings.pauseFullscreenDesc), m_pauseFullscreen);

    // General
    Ui::Card* general = addSection(strings.systemGroup);
    m_autostart = new Ui::ToggleSwitch();
    general->AddRow(tr8(strings.runAtStartup), tr8(strings.runAtStartupDesc), m_autostart);
    m_language = comboBox();
    m_language->addItem(tr8(strings.langAuto), QString());
    m_language->addItem(tr8(strings.langTurkish), QStringLiteral("tr"));
    m_language->addItem(tr8(strings.langEnglish), QStringLiteral("en"));
    general->AddRow(tr8(strings.languageLabel), tr8(strings.restartHint), m_language);

    // Display method, last: the automatic choice is right for nearly everyone. The rows
    // that do not apply to this session are hidden by RefreshPlasmaStatus().
    Ui::Card* display = addSection(strings.displayGroup);
    m_backend = comboBox();
    m_backend->addItem(tr8(strings.backendAuto), Config::BackendAuto);
    m_backend->addItem(tr8(strings.backendPlasma), Config::BackendPlasma);
    m_backend->addItem(tr8(strings.backendLayerShell), Config::BackendLayerShell);
    m_backendRow = display->AddRow(tr8(strings.backendLabel), QString(), m_backend);

    m_layer = comboBox();
    m_layer->addItem(tr8(strings.layerBackground), Config::LayerBackground);
    m_layer->addItem(tr8(strings.layerBottom), Config::LayerBottom);
    m_layerRow = display->AddRow(tr8(strings.layerLabel), QString(), m_layer);

    m_plasmaActivate = new QPushButton(tr8(strings.plasmaActivateBtn));
    connect(m_plasmaActivate, &QPushButton::clicked, this, &SettingsWindow::onPlasmaActivate);
    m_plasmaRestore = new QPushButton(tr8(strings.plasmaRestoreBtn));
    connect(m_plasmaRestore, &QPushButton::clicked, this, &SettingsWindow::onPlasmaRestore);
    m_plasmaRow = display->AddRow(tr8(strings.plasmaRowTitle), QString(), m_plasmaActivate, m_plasmaRestore);

    layout->addStretch(1);
    return page;
}

void SettingsWindow::loadSettingsIntoUi()
{
    m_loading = true;
    const auto& cfg = Config::ConfigManager::GetInstance().GetConfig();

    m_fitMode->setCurrentIndex(qMax(0, m_fitMode->findData(cfg.fitMode)));
    m_maxFps->setValue(cfg.maxFPS);
    m_hardwareDecode->setChecked(cfg.hardwareDecode);
    m_backend->setCurrentIndex(qMax(0, m_backend->findData(cfg.backend)));
    m_layer->setCurrentIndex(qMax(0, m_layer->findData(cfg.layer)));
    m_pauseFullscreen->setChecked(cfg.pauseOnFullscreen);
    m_pauseBattery->setChecked(cfg.pauseOnBattery);
    m_pauseHidden->setChecked(cfg.pauseWhenHidden);
    m_autostart->setChecked(Autostart::IsEnabled());
    m_language->setCurrentIndex(qMax(0, m_language->findData(QString::fromStdString(cfg.language))));

    m_rotateEnabled->setChecked(cfg.playlistEnabled);
    m_rotateInterval->setValue(qMax(1, cfg.playlistIntervalMin));
    m_rotateShuffle->setChecked(cfg.playlistShuffle);

    m_loading = false;
}

void SettingsWindow::connectSettingSignals()
{
    auto save = [this]() {
        if (m_loading) return;
        auto& manager = Config::ConfigManager::GetInstance();
        auto& cfg = manager.GetConfig();

        cfg.fitMode = m_fitMode->currentData().toInt();
        cfg.maxFPS = m_maxFps->value();
        cfg.hardwareDecode = m_hardwareDecode->isChecked();
        cfg.pauseOnFullscreen = m_pauseFullscreen->isChecked();
        cfg.pauseOnBattery = m_pauseBattery->isChecked();
        cfg.pauseWhenHidden = m_pauseHidden->isChecked();
        cfg.playlistEnabled = m_rotateEnabled->isChecked();
        cfg.playlistIntervalMin = m_rotateInterval->value();
        cfg.playlistShuffle = m_rotateShuffle->isChecked();
        cfg.language = m_language->currentData().toString().toStdString();
        manager.Save();

        if (m_app) {
            m_app->ApplyPlaybackSettings();
            m_app->RefreshRotationTimer();
        }
    };

    connect(m_fitMode, &QComboBox::currentIndexChanged, this, [save](int) { save(); });
    connect(m_maxFps, &QSpinBox::valueChanged, this, [save](int) { save(); });
    connect(m_hardwareDecode, &QCheckBox::toggled, this, [save](bool) { save(); });
    connect(m_pauseFullscreen, &QCheckBox::toggled, this, [save](bool) { save(); });
    connect(m_pauseBattery, &QCheckBox::toggled, this, [save](bool) { save(); });
    connect(m_pauseHidden, &QCheckBox::toggled, this, [save](bool) { save(); });
    connect(m_rotateEnabled, &QCheckBox::toggled, this, [save](bool) { save(); });
    connect(m_rotateInterval, &QSpinBox::valueChanged, this, [save](int) { save(); });
    connect(m_rotateShuffle, &QCheckBox::toggled, this, [save](bool) { save(); });
    connect(m_language, &QComboBox::currentIndexChanged, this, [save](int) { save(); });

    connect(m_activePlaylist, &QComboBox::currentIndexChanged, this,
            &SettingsWindow::onActivePlaylistChanged);

    connect(m_autostart, &QCheckBox::toggled, this, [this](bool checked) {
        if (m_loading) return;
        QString error;
        if (!Autostart::SetEnabled(checked, &error)) {
            const auto& strings = Localization::Get();
            QMessageBox::warning(this, tr8(strings.errorTitle), error);
        }
    });

    // Backend and layer changes recreate the surfaces, so they are handled apart from
    // the plain "write the value and carry on" settings above.
    connect(m_backend, &QComboBox::currentIndexChanged, this, [this](int) {
        if (m_loading) return;
        auto& manager = Config::ConfigManager::GetInstance();
        manager.GetConfig().backend = m_backend->currentData().toInt();
        manager.Save();
        if (m_app) m_app->RebuildSurfaces();
        RefreshPlasmaStatus();
    });
    connect(m_layer, &QComboBox::currentIndexChanged, this, [this](int) {
        if (m_loading) return;
        auto& manager = Config::ConfigManager::GetInstance();
        manager.GetConfig().layer = m_layer->currentData().toInt();
        manager.Save();
        if (m_app) m_app->RebuildSurfaces();
    });
}

void SettingsWindow::RefreshPlasmaStatus()
{
    if (!m_plasmaRow) return;
    const auto& strings = Localization::Get();

    const bool layerShell = m_app && m_app->EffectiveBackend() == Config::BackendLayerShell;
    m_backendRow->SetDescription(tr8(layerShell ? strings.backendLayerDesc : strings.backendPlasmaDesc));

    m_layerRow->setVisible(layerShell);
    // The layer only has a catch on Plasma, where neither choice is behind the icons.
    m_layerRow->SetDescription(PlasmaIntegration::IsPlasmaSession() ? tr8(strings.layerHint) : QString());

    const bool plasma = PlasmaIntegration::IsPlasmaSession() && PlasmaIntegration::IsPlasmaShellRunning();
    m_plasmaRow->setVisible(plasma || !layerShell);
    m_plasmaActivate->setEnabled(plasma);

    const bool active = plasma && PlasmaIntegration::IsActive();
    m_plasmaActivate->setVisible(!active);
    m_plasmaRestore->setVisible(active);
    m_plasmaRow->SetDescription(tr8(!plasma  ? strings.plasmaNotRunning
                                    : active ? strings.plasmaActive
                                             : strings.plasmaInactive));
    if (QWidget* card = m_plasmaRow->parentWidget()) card->update(); // dividers
}

void SettingsWindow::onPlasmaActivate()
{
    const auto& strings = Localization::Get();
    QString error;
    if (!PlasmaIntegration::Activate(&error)) {
        QMessageBox::warning(this, tr8(strings.errorTitle),
                             error.isEmpty() ? tr8(strings.plasmaInstallFailed) : error);
    } else if (m_app) {
        m_app->SetPlasmaOwnership(true);
    }
    if (m_app) m_app->PushPlasmaState();
    RefreshPlasmaStatus();
}

void SettingsWindow::onPlasmaRestore()
{
    const auto& strings = Localization::Get();
    QString error;
    // Give the desktop back before dropping ownership, so the watchdog cannot race in
    // and re-take it between the two.
    if (m_app) m_app->SetPlasmaOwnership(false);
    if (!PlasmaIntegration::Restore(&error) && !error.isEmpty()) {
        QMessageBox::warning(this, tr8(strings.errorTitle), error);
    }
    RefreshPlasmaStatus();
}

// ---------------------------------------------------------------- About page

QWidget* SettingsWindow::buildAboutPage()
{
    const auto& strings = Localization::Get();

    QVBoxLayout* layout = nullptr;
    QWidget* page = scrollPage(&layout);
    layout->addLayout(pageHeader(tr8(strings.tabAbout), nullptr));
    layout->addSpacing(8);

    auto* about = new Ui::Card();
    m_link = new QLabel(); // filled in by applyTheme(), which knows the link colour
    m_link->setOpenExternalLinks(true);
    about->AddRow(QStringLiteral("%1 %2").arg(tr8(strings.appName), m_app->GetUpdater()->CurrentVersion()),
                  tr8(strings.aboutBody), m_link);
    auto* openFolder = new QPushButton(tr8(strings.openFolderBtn));
    connect(openFolder, &QPushButton::clicked, this, []() {
        QDesktopServices::openUrl(QUrl::fromLocalFile(QString::fromStdString(Config::ConfigDir())));
    });
    about->AddRow(tr8(strings.configFile), QString::fromStdString(Config::ConfigManager::GetInstance().Path()),
                  openFolder);
    layout->addWidget(about);

    layout->addWidget(sectionTitle(tr8(strings.updateGroup)));
    layout->addWidget(buildUpdateCard());
    layout->addStretch(1);
    return page;
}

QWidget* SettingsWindow::buildUpdateCard()
{
    const auto& strings = Localization::Get();
    Updater* updater = m_app->GetUpdater();

    auto* card = new Ui::Card();
    m_updateCheck = new QPushButton(tr8(strings.updateCheckBtn));
    connect(m_updateCheck, &QPushButton::clicked, m_app, &App::CheckForUpdates);
    m_updateInstall = Ui::PrimaryButton(QString());
    connect(m_updateInstall, &QPushButton::clicked, this, &SettingsWindow::PromptUpdate);
    m_updateRow = card->AddRow(tr8(strings.updateRowTitle), QString(), m_updateCheck, m_updateInstall);

    m_updateProgress = new QProgressBar();
    m_updateProgress->setTextVisible(false);
    m_updateProgress->setFixedWidth(200);
    m_updateProgressRow = card->AddRow(tr8(strings.updateProgressTitle), QString(), m_updateProgress);

    m_updateAuto = new Ui::ToggleSwitch();
    m_updateAuto->setChecked(Config::ConfigManager::GetInstance().GetConfig().autoUpdateCheck);
    connect(m_updateAuto, &QCheckBox::toggled, this, [this](bool checked) {
        Config::ConfigManager::GetInstance().GetConfig().autoUpdateCheck = checked;
        saveConfig();
    });
    card->AddRow(tr8(strings.updateAuto), tr8(strings.updateAutoDesc), m_updateAuto);

    connect(updater, &Updater::checkStarted, this, [this]() {
        refreshUpdateUi();
        m_updateRow->SetDescription(tr8(Localization::Get().updateChecking));
    });
    connect(updater, &Updater::updateFound, this, &SettingsWindow::refreshUpdateUi);
    connect(updater, &Updater::upToDate, this, [this]() {
        refreshUpdateUi();
        m_updateRow->SetDescription(tr8(Localization::Get().updateNone));
    });
    connect(updater, &Updater::checkFailed, this, [this](const QString& message) {
        refreshUpdateUi();
        m_updateRow->SetDescription(tr8(Localization::Get().updateCheckFailed).arg(message));
    });
    connect(updater, &Updater::downloadProgress, this, [this](int percent) {
        refreshUpdateUi();
        m_updateProgress->setRange(0, 100);
        m_updateProgress->setValue(percent);
        m_updateProgressRow->setVisible(true);
        m_updateRow->SetDescription(tr8(Localization::Get().updateDownloading));
    });
    connect(updater, &Updater::installing, this, [this]() {
        m_updateProgress->setRange(0, 0); // pacman gives no usable percentage
        m_updateRow->SetDescription(tr8(Localization::Get().updateInstalling));
    });
    connect(updater, &Updater::installFailed, this, [this](const QString& message) {
        refreshUpdateUi();
        QMessageBox::warning(this, tr8(Localization::Get().updateFailed), message);
    });

    refreshUpdateUi();
    return card;
}

// Resting state: which buttons apply, and whether a known update is waiting. The signal
// handlers above put the transient text on top of it.
void SettingsWindow::refreshUpdateUi()
{
    const Updater* updater = m_app->GetUpdater();
    const auto& available = updater->Available();

    m_updateCheck->setEnabled(!updater->IsBusy());
    m_updateInstall->setEnabled(!updater->IsBusy());
    m_updateInstall->setVisible(available.has_value());
    m_updateInstall->setText(tr8(updater->CanInstall() ? Localization::Get().updateInstallBtn
                                                      : Localization::Get().updateOpenPageBtn));
    m_updateProgressRow->setVisible(false);
    m_updateRow->SetDescription(available ? tr8(Localization::Get().updateAvailable).arg(available->version)
                                      : tr8(Localization::Get().updateIdle));
}

void SettingsWindow::PromptUpdate()
{
    Updater* updater = m_app->GetUpdater();
    // Copied: a background check may replace the updater's copy while the dialog is open.
    const auto available = updater->Available();
    if (!available || updater->IsBusy()) return;

    const auto& strings = Localization::Get();
    const bool canInstall = updater->CanInstall();

    QMessageBox box(this);
    box.setIcon(QMessageBox::Information);
    box.setWindowTitle(tr8(strings.updateGroup));
    box.setText(tr8(strings.updatePrompt).arg(available->version, updater->CurrentVersion()));
    box.setInformativeText(QStringLiteral("%1<br><br><a href=\"%2\">%3</a>")
                               .arg(tr8(canInstall ? strings.updatePromptInstall : strings.updatePromptManual),
                                    available->pageUrl.toString().toHtmlEscaped(),
                                    tr8(strings.updateReleaseNotes)));

    auto* accept = box.addButton(tr8(canInstall ? strings.updateInstallBtn : strings.updateOpenPageBtn),
                                 QMessageBox::AcceptRole);
    auto* skip = box.addButton(tr8(strings.updateSkipBtn), QMessageBox::DestructiveRole);
    auto* later = box.addButton(tr8(strings.updateLaterBtn), QMessageBox::RejectRole);
    box.setDefaultButton(accept);
    box.setEscapeButton(later);
    box.exec();

    if (box.clickedButton() == accept) {
        if (canInstall) {
            showPage(Page::About); // progress shows there
            updater->Install();
        } else {
            QDesktopServices::openUrl(available->pageUrl);
        }
    } else if (box.clickedButton() == skip) {
        Config::ConfigManager::GetInstance().GetConfig().skippedUpdateVersion =
            available->version.toStdString();
        saveConfig();
    }
}

void SettingsWindow::closeEvent(QCloseEvent* event)
{
    // Closing the window only hides it; the wallpaper keeps running from the tray.
    auto& manager = Config::ConfigManager::GetInstance();
    auto& cfg = manager.GetConfig();

    if (!cfg.hideMinimizeWarning) {
        const auto& strings = Localization::Get();
        QMessageBox box(this);
        box.setIcon(QMessageBox::Information);
        box.setWindowTitle(tr8(strings.minimizeWarningTitle));
        box.setText(tr8(strings.minimizeWarningDesc));
        auto* dontShow = box.addButton(tr8(strings.doNotShowAgain), QMessageBox::ActionRole);
        box.addButton(tr8(strings.okBtn), QMessageBox::AcceptRole);
        box.exec();
        if (box.clickedButton() == dontShow) {
            cfg.hideMinimizeWarning = true;
        }
    }

    if (cfg.isFirstRun) {
        cfg.isFirstRun = false;
    }
    manager.Save();

    hide();
    event->ignore();
}
