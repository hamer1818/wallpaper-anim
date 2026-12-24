#include "pch.h"
#include "MainWindow.xaml.h"
#if __has_include("MainWindow.g.cpp")
#include "MainWindow.g.cpp"
#endif

#include "App.xaml.h"
#include "src/config.h"
#include "src/localization.h"
#include "src/utils/thumbnail_generator.h"
#include "src/utils/youtube_downloader.h"
#include "src/utils/update_checker.h"
#include "src/version.h"
#include <winrt/Microsoft.UI.Xaml.Media.Imaging.h>
#include <winrt/Microsoft.UI.Dispatching.h>
#include <winrt/Windows.Storage.Pickers.h>
#include <winrt/Windows.Storage.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.System.h>
#include <shobjidl.h>
#include <shlobj.h>
#include <microsoft.ui.xaml.window.h>
#include <filesystem>
#include <algorithm>
#include <ctime>

void LogApp(const std::string& msg);

using namespace winrt;
using namespace winrt::Windows::Foundation;
using namespace winrt::Windows::Foundation::Collections;
using namespace winrt::Microsoft::UI::Xaml;
using namespace winrt::Microsoft::UI::Xaml::Controls;
using namespace winrt::Microsoft::UI::Xaml::Media::Imaging;

namespace winrt::WallpaperAnimWinUI::implementation
{
    MainWindow::MainWindow()
    {
        LogApp("MainWindow: Entering constructor");
        InitializeComponent();
        LogApp("MainWindow: InitializeComponent done");
        
        try {
            SystemBackdrop(winrt::Microsoft::UI::Xaml::Media::MicaBackdrop());
            LogApp("MainWindow: MicaBackdrop initialized");
        } catch (...) {
            LogApp("MainWindow: MicaBackdrop failed (handled)");
        }

        // Show the real app version from a single source of truth (version.h)
        TxtAppVersion().Text(L"v" APP_VERSION_STRING_W);

        LogApp("MainWindow: Loading Config");
        // Initialize Settings from Config
        auto& config = Config::ConfigManager::GetInstance().GetConfig();
        
        LogApp("MainWindow: Setting TglBattery");
        TglBattery().IsOn(config.pauseOnBattery);
        LogApp("MainWindow: Setting TglFullscreen");
        TglFullscreen().IsOn(config.pauseOnFullscreen);
        
        LogApp("MainWindow: Checking Startup");
        // Startup check
        HKEY hKey;
        bool isStartup = false;
        if (RegOpenKeyEx(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Run", 0, KEY_READ, &hKey) == ERROR_SUCCESS) {
            // Only its existence matters, so no buffer that a long path could overflow.
            isStartup = RegQueryValueEx(hKey, L"WallpaperAnim", NULL, NULL, NULL, NULL) == ERROR_SUCCESS;
            RegCloseKey(hKey);
        }
        TglStartup().IsOn(isStartup);

        LogApp("MainWindow: Setting FPS selector");
        // Options: 0 = Maximum (monitor Hz), 1 = 60 FPS, 2 = 30 FPS.
        int fpsIdx = 0;
        if (config.maxFPS == 60) fpsIdx = 1;
        else if (config.maxFPS == 30) fpsIdx = 2;
        else fpsIdx = 0; // 0 or anything else = Maximum
        CmbFps().SelectedIndex(fpsIdx);

        // Fit mode: 0=Fill, 1=Fit, 2=Stretch, 3=Center (matches ComboBox item order).
        int fitIdx = config.fitMode;
        if (fitIdx < 0 || fitIdx > 3) fitIdx = 0;
        CmbFitMode().SelectedIndex(fitIdx);

        // Playlist / auto-rotation.
        TglPlaylist().IsOn(config.playlistEnabled);
        TglShuffle().IsOn(config.playlistShuffle);
        int intervalIdx = 2; // default 30 min
        switch (config.playlistIntervalMin) {
            case 5:  intervalIdx = 0; break;
            case 15: intervalIdx = 1; break;
            case 30: intervalIdx = 2; break;
            case 60: intervalIdx = 3; break;
        }
        CmbPlaylistInterval().SelectedIndex(intervalIdx);

        TglAutoUpdate().IsOn(config.autoUpdateCheck);

        LogApp("MainWindow: Setting language selector");
        CmbLanguage().SelectedIndex(wcscmp(Localization::CurrentLanguage(), L"tr") == 0 ? 0 : 1);

        this->AppWindow().Closing({ this, &MainWindow::OnAppWindowClosing });

        LogApp("MainWindow: Loading Localization");
        LoadLocalization();
        LogApp("MainWindow: Refreshing Library");
        RefreshLibrary();
        LogApp("MainWindow: Exiting constructor");

        // Set Window Icon
        HWND hwnd = GetWindowHandle();
        HICON hIcon = LoadIcon(GetModuleHandle(NULL), MAKEINTRESOURCE(101)); // IDI_APP_ICON
        if (hwnd && hIcon) {
            SendMessage(hwnd, WM_SETICON, ICON_BIG, (LPARAM)hIcon);
            SendMessage(hwnd, WM_SETICON, ICON_SMALL, (LPARAM)hIcon);
            LogApp("MainWindow: Window icon set via WM_SETICON");
        }

        BarUpdate().Closed([this](auto&&, auto&&) { HideUpdateBar(); });

        // Polled hourly, so an instance left running for weeks (or started offline) still
        // gets its daily check. The first look comes shortly after startup.
        m_updateTimer = this->DispatcherQueue().CreateTimer();
        m_updateTimer.Interval(std::chrono::seconds(10));
        m_updateTimer.Tick([this](auto&&, auto&&) {
            m_updateTimer.Interval(std::chrono::hours(1));
            AutoCheckForUpdate();
        });
        m_updateTimer.Start();
    }

    void MainWindow::OnAppWindowClosing(winrt::Microsoft::UI::Windowing::AppWindow const& sender, winrt::Microsoft::UI::Windowing::AppWindowClosingEventArgs const& args)
    {
        args.Cancel(true);
        if (!Config::ConfigManager::GetInstance().GetConfig().hideMinimizeWarning) {
            ShowMinimizeWarningDialog();
        } else {
            sender.Hide();
        }
    }

    winrt::fire_and_forget MainWindow::ShowMinimizeWarningDialog()
    {
        auto lifetime = get_strong();
        // Only one ContentDialog may be open at a time; a second ShowAsync throws.
        if (m_minimizeDialogOpen) co_return;
        m_minimizeDialogOpen = true;
        auto& strings = Localization::Get();

        winrt::Microsoft::UI::Xaml::Controls::ContentDialog dialog;
        dialog.XamlRoot(this->Content().XamlRoot());
        dialog.Title(box_value(winrt::to_hstring(strings.minimizeWarningTitle)));
        dialog.PrimaryButtonText(winrt::to_hstring(strings.okBtn));

        winrt::Microsoft::UI::Xaml::Controls::StackPanel sp;
        sp.Spacing(12);

        winrt::Microsoft::UI::Xaml::Controls::TextBlock tb;
        tb.Text(winrt::to_hstring(strings.minimizeWarningDesc));
        tb.TextWrapping(winrt::Microsoft::UI::Xaml::TextWrapping::Wrap);
        sp.Children().Append(tb);

        winrt::Microsoft::UI::Xaml::Controls::CheckBox cb;
        cb.Content(box_value(winrt::to_hstring(strings.doNotShowAgain)));
        sp.Children().Append(cb);

        dialog.Content(sp);

        try {
            co_await dialog.ShowAsync();
        } catch (winrt::hresult_error const&) {
            // Could not be shown; the window should still hide.
        }
        m_minimizeDialogOpen = false;

        auto isChecked = cb.IsChecked();
        if (isChecked && isChecked.GetBoolean()) {
            auto& config = Config::ConfigManager::GetInstance().GetConfig();
            config.hideMinimizeWarning = true;
            Config::ConfigManager::GetInstance().Save();
        }

        this->AppWindow().Hide();
    }

    HWND MainWindow::GetWindowHandle()
    {
        auto windowNative = this->try_as<::IWindowNative>();
        HWND hwnd = nullptr;
        if (windowNative) {
            windowNative->get_WindowHandle(&hwnd);
        }
        return hwnd;
    }

    void MainWindow::LoadLocalization()
    {
        auto& strings = Localization::Get();

        // Title
        Title(winrt::to_hstring(strings.settingsTitle));

        // Sidebar tabs
        TxtTabLibrary().Text(winrt::to_hstring(strings.tabLibrary));
        TxtTabAdd().Text(winrt::to_hstring(strings.tabAddNew));
        TxtTabSettings().Text(winrt::to_hstring(strings.tabSettings));

        // Headers
        TxtLibraryHeader().Text(winrt::to_hstring(strings.tabLibrary));
        TxtAddHeader().Text(winrt::to_hstring(strings.tabAddNew));
        TxtSettingsHeader().Text(winrt::to_hstring(strings.tabSettings));

        // Local file UI
        TxtLocalTitle().Text(winrt::to_hstring(strings.localFile));
        TxtLocalDesc().Text(winrt::to_hstring(strings.browsePC));
        BtnBrowse().Content(box_value(winrt::to_hstring(strings.browseBtn)));

        // YouTube UI
        TxtYoutubeTitle().Text(winrt::to_hstring(strings.youtubeVideo));
        const bool canStop = m_downloadJob && m_downloadJob->videos.size() > 1;
        BtnDownload().Content(box_value(winrt::to_hstring(canStop ? strings.stopBtn : strings.downloadPlayBtn)));
        TxtYoutubeUrl().PlaceholderText(winrt::to_hstring(strings.youtubePlaceholder));

        // Settings toggles
        TglBattery().Header(box_value(winrt::to_hstring(strings.pauseBattery)));
        TxtTglBatteryDesc().Text(winrt::to_hstring(strings.pauseBatteryDesc));
        TglFullscreen().Header(box_value(winrt::to_hstring(strings.pauseFullscreen)));
        TxtTglFullscreenDesc().Text(winrt::to_hstring(strings.pauseFullscreenDesc));
        TglStartup().Header(box_value(winrt::to_hstring(strings.runAtStartup)));
        TxtTglStartupDesc().Text(winrt::to_hstring(strings.runAtStartupDesc));
        TxtFpsLabel().Text(winrt::to_hstring(strings.maxFps));
        TxtFitModeLabel().Text(winrt::to_hstring(strings.fitModeLabel));
        TglPlaylist().Header(box_value(winrt::to_hstring(strings.playlistTitle)));
        TxtPlaylistDesc().Text(winrt::to_hstring(strings.playlistDesc));
        TglShuffle().Header(box_value(winrt::to_hstring(strings.playlistShuffle)));
        TxtPlaylistIntervalLabel().Text(winrt::to_hstring(strings.playlistIntervalLabel));
        TxtPlaylistsHeader().Text(winrt::to_hstring(strings.playlistsHeader));
        TxtActivePlaylistLabel().Text(winrt::to_hstring(strings.activePlaylistLabel));
        TxtNewPlaylistName().PlaceholderText(winrt::to_hstring(strings.newPlaylistPlaceholder));
        BtnCreatePlaylist().Content(box_value(winrt::to_hstring(strings.createBtn)));
        BtnDeletePlaylist().Content(box_value(winrt::to_hstring(strings.deleteBtn)));
        TxtPlaylistHint().Text(winrt::to_hstring(strings.playlistHint));
        TxtLanguageLabel().Text(winrt::to_hstring(strings.languageLabel));

        // Update UI
        TxtUpdateHeader().Text(winrt::to_hstring(strings.checkUpdate));
        BtnUpdate().Content(box_value(winrt::to_hstring(strings.updateBtn)));
        BtnUpdateDetails().Content(box_value(winrt::to_hstring(strings.updateDetailsBtn)));
        TglAutoUpdate().Header(box_value(winrt::to_hstring(strings.autoUpdateLabel)));
        TxtTglAutoUpdateDesc().Text(winrt::to_hstring(strings.autoUpdateDesc));

        // Repopulate the playlist selector (its "Whole Library" entry is localized).
        RefreshPlaylistUI();
    }

    void MainWindow::RefreshLibrary()
    {
        auto& config = Config::ConfigManager::GetInstance().GetConfig();
        LibraryGridView().Items().Clear();

        for (const auto& item : config.history) {
            auto rootGrid = winrt::Microsoft::UI::Xaml::Controls::Grid();
            rootGrid.Width(220);
            rootGrid.Margin({0,0,12,12});
            rootGrid.CornerRadius({8,8,8,8});
            
            // Background brush for the root grid
            auto color = winrt::Microsoft::UI::ColorHelper::FromArgb(255, 45, 45, 48); // #2D2D30
            auto bgBrush = winrt::Microsoft::UI::Xaml::Media::SolidColorBrush(color);
            rootGrid.Background(bgBrush);

            auto rowDefs = rootGrid.RowDefinitions();
            auto r0 = winrt::Microsoft::UI::Xaml::Controls::RowDefinition();
            r0.Height({124, winrt::Microsoft::UI::Xaml::GridUnitType::Pixel});
            auto r1 = winrt::Microsoft::UI::Xaml::Controls::RowDefinition();
            r1.Height({1, winrt::Microsoft::UI::Xaml::GridUnitType::Auto});
            rowDefs.Append(r0);
            rowDefs.Append(r1);

            auto img = winrt::Microsoft::UI::Xaml::Controls::Image();
            img.Stretch(winrt::Microsoft::UI::Xaml::Media::Stretch::UniformToFill);
            img.Height(124);
            winrt::Microsoft::UI::Xaml::Controls::Grid::SetRow(img, 0);

            std::error_code ec;
            if (!item.thumbPath.empty() && std::filesystem::exists(item.thumbPath, ec)) {
                auto bitmap = winrt::Microsoft::UI::Xaml::Media::Imaging::BitmapImage();
                bitmap.DecodePixelWidth(220); // the card's width; full-size decodes add up quickly
                bitmap.UriSource(winrt::Windows::Foundation::Uri(L"file:///" + winrt::hstring(item.thumbPath)));
                img.Source(bitmap);
            }

            auto lowerGrid = winrt::Microsoft::UI::Xaml::Controls::Grid();
            lowerGrid.Padding({8,8,8,8});
            winrt::Microsoft::UI::Xaml::Controls::Grid::SetRow(lowerGrid, 1);
            auto colDefs = lowerGrid.ColumnDefinitions();
            auto c0 = winrt::Microsoft::UI::Xaml::Controls::ColumnDefinition();
            c0.Width({1, winrt::Microsoft::UI::Xaml::GridUnitType::Star});
            auto c1 = winrt::Microsoft::UI::Xaml::Controls::ColumnDefinition();
            c1.Width({1, winrt::Microsoft::UI::Xaml::GridUnitType::Auto});
            colDefs.Append(c0);
            colDefs.Append(c1);

            auto tb = winrt::Microsoft::UI::Xaml::Controls::TextBlock();
            tb.Text(winrt::hstring(item.name));
            tb.TextTrimming(winrt::Microsoft::UI::Xaml::TextTrimming::CharacterEllipsis);
            tb.VerticalAlignment(winrt::Microsoft::UI::Xaml::VerticalAlignment::Center);
            winrt::Microsoft::UI::Xaml::Controls::Grid::SetColumn(tb, 0);

            // Buttons live in a horizontal strip in the auto-width column.
            auto btnStrip = winrt::Microsoft::UI::Xaml::Controls::StackPanel();
            btnStrip.Orientation(winrt::Microsoft::UI::Xaml::Controls::Orientation::Horizontal);
            winrt::Microsoft::UI::Xaml::Controls::Grid::SetColumn(btnStrip, 1);

            // "Add to / remove from the active playlist" toggle — only shown when a
            // playlist is selected. A check mark means the item is already in it.
            bool inPlaylist = false;
            if (!config.activePlaylist.empty()) {
                for (const auto& pl : config.playlists) {
                    if (pl.name == config.activePlaylist) {
                        inPlaylist = std::find(pl.paths.begin(), pl.paths.end(), item.path) != pl.paths.end();
                        break;
                    }
                }
                auto plBtn = winrt::Microsoft::UI::Xaml::Controls::Button();
                plBtn.Background(winrt::Microsoft::UI::Xaml::Media::SolidColorBrush(winrt::Microsoft::UI::Colors::Transparent()));
                plBtn.BorderThickness({0,0,0,0});
                plBtn.Padding({4,4,4,4});
                plBtn.Tag(box_value(winrt::hstring(item.path)));
                plBtn.Click({this, &MainWindow::BtnTogglePlaylistItem_Click});
                auto plSym = winrt::Microsoft::UI::Xaml::Controls::SymbolIcon();
                plSym.Symbol(inPlaylist ? winrt::Microsoft::UI::Xaml::Controls::Symbol::Accept
                                        : winrt::Microsoft::UI::Xaml::Controls::Symbol::Add);
                plBtn.Content(plSym);
                btnStrip.Children().Append(plBtn);
            }

            auto btn = winrt::Microsoft::UI::Xaml::Controls::Button();
            btn.Background(winrt::Microsoft::UI::Xaml::Media::SolidColorBrush(winrt::Microsoft::UI::Colors::Transparent()));
            btn.BorderThickness({0,0,0,0});
            btn.Padding({4,4,4,4});
            btn.Tag(box_value(winrt::hstring(item.path)));
            btn.Click({this, &MainWindow::BtnDeleteWallpaper_Click});

            auto sym = winrt::Microsoft::UI::Xaml::Controls::SymbolIcon();
            sym.Symbol(winrt::Microsoft::UI::Xaml::Controls::Symbol::Delete);
            btn.Content(sym);
            btnStrip.Children().Append(btn);

            lowerGrid.Children().Append(tb);
            lowerGrid.Children().Append(btnStrip);

            rootGrid.Children().Append(img);
            rootGrid.Children().Append(lowerGrid);
            
            // Set the path to the root Grid tag so we can read it on click
            rootGrid.Tag(box_value(winrt::hstring(item.path)));

            LibraryGridView().Items().Append(rootGrid);
        }
    }

    void MainWindow::Tab_Click(IInspectable const& sender, RoutedEventArgs const&)
    {
        auto button = sender.as<Button>();
        auto tag = winrt::unbox_value<hstring>(button.Tag());

        GridLibrary().Visibility(tag == L"library" ? Visibility::Visible : Visibility::Collapsed);
        GridAdd().Visibility(tag == L"add" ? Visibility::Visible : Visibility::Collapsed);
        GridSettings().Visibility(tag == L"settings" ? Visibility::Visible : Visibility::Collapsed);
    }

    void MainWindow::LibraryGridView_ItemClick(IInspectable const&, ItemClickEventArgs const& e)
    {
        auto clickedGrid = e.ClickedItem().as<winrt::Microsoft::UI::Xaml::Controls::Grid>();
        auto path = winrt::unbox_value<hstring>(clickedGrid.Tag());

        auto& config = Config::ConfigManager::GetInstance().GetConfig();
        config.lastVideoPath = path.c_str();
        Config::ConfigManager::GetInstance().Save();

        // Notify background window
        auto appImpl = App::GetInstance();
        PostMessage(appImpl->GetWallpaperHwnd(), WM_APP_CONFIG_CHANGED, 0, 0);
    }

    void MainWindow::BtnDeleteWallpaper_Click(IInspectable const& sender, RoutedEventArgs const&)
    {
        auto button = sender.as<Button>();
        auto path = winrt::unbox_value<hstring>(button.Tag());

        auto& config = Config::ConfigManager::GetInstance().GetConfig();
        auto it = std::remove_if(config.history.begin(), config.history.end(), [&](const auto& item) {
            return item.path == path.c_str();
        });
        if (it != config.history.end()) {
            // Clean up files owned by the app before dropping the history entries.
            for (auto delIt = it; delIt != config.history.end(); ++delIt) {
                std::error_code ec;
                // Thumbnails are always generated by the app, so they are safe to remove.
                if (!delIt->thumbPath.empty()) {
                    std::filesystem::remove(delIt->thumbPath, ec);
                }
                // Only remove media the app downloaded itself (YouTube); never the user's own files.
                if (delIt->type == 3 && !delIt->path.empty()) {
                    std::filesystem::remove(delIt->path, ec);
                }
            }

            config.history.erase(it, config.history.end());
            // Playlists refer to items by path; a leftover could no longer be removed from the UI.
            for (auto& pl : config.playlists) {
                pl.paths.erase(std::remove(pl.paths.begin(), pl.paths.end(), path.c_str()), pl.paths.end());
            }
            Config::ConfigManager::GetInstance().Save();
            RefreshLibrary();
        }
    }

    winrt::fire_and_forget MainWindow::BtnBrowse_Click(IInspectable const&, RoutedEventArgs const&)
    {
        auto picker = winrt::Windows::Storage::Pickers::FileOpenPicker();
        auto initializeWithWindow = picker.as<::IInitializeWithWindow>();
        initializeWithWindow->Initialize(GetWindowHandle());

        picker.ViewMode(winrt::Windows::Storage::Pickers::PickerViewMode::Thumbnail);
        picker.SuggestedStartLocation(winrt::Windows::Storage::Pickers::PickerLocationId::VideosLibrary);
        picker.FileTypeFilter().Append(L".mp4");
        picker.FileTypeFilter().Append(L".avi");
        picker.FileTypeFilter().Append(L".mkv");
        picker.FileTypeFilter().Append(L".gif");
        picker.FileTypeFilter().Append(L".hlsl");

        auto file = co_await picker.PickSingleFileAsync();
        if (file) {
            std::wstring filePath = file.Path().c_str();
            std::wstring fileName = file.Name().c_str();

            // Generate thumbnail using native generator helper
            std::wstring thumbPath = Utils::ThumbnailGenerator::GenerateThumbnail(filePath);

            // Save to config
            auto& config = Config::ConfigManager::GetInstance().GetConfig();
            config.lastVideoPath = filePath;

            // Add to history
            Config::WallpaperHistoryItem item;
            item.name = fileName;
            item.path = filePath;
            item.thumbPath = thumbPath;
            std::wstring ext = std::filesystem::path(filePath).extension().wstring();
            for (auto& c : ext) c = towlower(c);
            item.type = ext == L".gif" ? 1 : ext == L".hlsl" ? 2 : 0;
            
            // Remove old duplicate
            auto it = std::remove_if(config.history.begin(), config.history.end(), [&](const auto& hi) {
                return hi.path == filePath;
            });
            if (it != config.history.end()) {
                config.history.erase(it, config.history.end());
            }

            config.history.insert(config.history.begin(), item);
            Config::ConfigManager::GetInstance().Save();

            // Refresh UI
            RefreshLibrary();

            // Notify app
            auto appImpl = App::GetInstance();
            PostMessage(appImpl->GetWallpaperHwnd(), WM_APP_CONFIG_CHANGED, 0, 0);
        }
    }

    static std::wstring Utf8ToWide(const std::string& s)
    {
        return std::wstring(winrt::to_hstring(s));
    }

    void MainWindow::BtnDownload_Click(IInspectable const&, RoutedEventArgs const&)
    {
        if (m_downloadJob) {
            // While several videos download this is the "Stop" button.
            m_downloadJob->stopRequested = true;
            BtnDownload().IsEnabled(false);
            return;
        }
        if (m_isDownloading) return;

        hstring url = TxtYoutubeUrl().Text();
        if (url.empty()) return;

        m_isDownloading = true;
        BtnDownload().IsEnabled(false);
        PrgDownload().Value(0);
        PrgDownload().Visibility(Visibility::Visible);
        TxtDownloadStatus().Visibility(Visibility::Visible);
        TxtDownloadStatus().Text(winrt::to_hstring(Localization::Get().downloadStarting));

        const std::string urlUtf8 = winrt::to_string(url);
        auto dispatcher = this->DispatcherQueue();

        Utils::YouTubeDownloader::FetchInfoAsync(urlUtf8, [this, urlUtf8, dispatcher](const Utils::LinkInfo& info) {
            dispatcher.TryEnqueue([this, urlUtf8, info]() {
                if (!info.success || (info.isPlaylist ? info.entries.empty() : info.resolutions.empty())) {
                    EndDownloads(winrt::to_hstring(Localization::Get().fetchInfoFailed));
                } else if (info.isPlaylist) {
                    PickPlaylistVideos(info);
                } else {
                    // Resolution/codec is chosen inside DownloadAsync (H.264 within the
                    // screen height) so the file plays on every Windows version.
                    Utils::PlaylistEntry video;
                    video.url = urlUtf8;
                    video.title = info.title;
                    StartDownloads({ video });
                }
            });
        });
    }

    // Lets the user tick the videos of a playlist to download.
    winrt::fire_and_forget MainWindow::PickPlaylistVideos(Utils::LinkInfo info)
    {
        auto lifetime = get_strong();
        auto& strings = Localization::Get();
        TxtDownloadStatus().Text(L"");

        ContentDialog dialog;
        dialog.XamlRoot(this->Content().XamlRoot());
        dialog.Title(box_value(winrt::to_hstring(info.title)));
        dialog.PrimaryButtonText(winrt::to_hstring(strings.downloadBtn));
        dialog.CloseButtonText(winrt::to_hstring(strings.cancelBtn));
        dialog.DefaultButton(ContentDialogButton::Primary);
        dialog.IsPrimaryButtonEnabled(false);

        StackPanel panel;
        panel.Spacing(8);

        TextBlock prompt;
        prompt.Text(winrt::to_hstring(strings.pickVideos));
        panel.Children().Append(prompt);

        CheckBox selectAll;
        selectAll.Content(box_value(winrt::to_hstring(strings.selectAll)));
        panel.Children().Append(selectAll);

        ListView list;
        list.SelectionMode(ListViewSelectionMode::Multiple);
        list.MaxHeight(320);
        for (const auto& entry : info.entries) {
            std::wstring text = Utf8ToWide(entry.title);
            if (entry.durationSec > 0) {
                const int s = entry.durationSec;
                wchar_t length[32];
                if (s >= 3600) swprintf_s(length, L"  (%d:%02d:%02d)", s / 3600, s / 60 % 60, s % 60);
                else swprintf_s(length, L"  (%d:%02d)", s / 60, s % 60);
                text += length;
            }
            TextBlock row;
            row.Text(text);
            row.TextTrimming(TextTrimming::CharacterEllipsis);
            list.Items().Append(row);
        }
        panel.Children().Append(list);

        TextBlock counter;
        panel.Children().Append(counter);
        dialog.Content(panel);

        // The library is capped; more than fits would push existing wallpapers out of it.
        const size_t used = Config::ConfigManager::GetInstance().GetConfig().history.size();
        const uint32_t room = (uint32_t)(used < Config::kMaxHistoryItems ? Config::kMaxHistoryItems - used : 0);
        const uint32_t limit = std::min(room, (uint32_t)info.entries.size());

        // Weak references: the controls own these handlers, and a strong one back would leak.
        auto update = [weakDialog = make_weak(dialog), weakList = make_weak(list),
                       weakAll = make_weak(selectAll), weakCounter = make_weak(counter), limit]() {
            auto d = weakDialog.get(); auto l = weakList.get(); auto a = weakAll.get(); auto c = weakCounter.get();
            if (!d || !l || !a || !c) return;
            const uint32_t count = l.SelectedItems().Size();
            d.IsPrimaryButtonEnabled(count > 0 && count <= limit);
            a.IsChecked(count == l.Items().Size());
            c.Text(winrt::to_hstring(Localization::Get().selectedCount) +
                   winrt::to_hstring(count) + L" / " + winrt::to_hstring(limit));
        };
        update();
        list.SelectionChanged([update](IInspectable const&, SelectionChangedEventArgs const&) { update(); });
        selectAll.Click([weakList = make_weak(list)](IInspectable const& sender, RoutedEventArgs const&) {
            auto l = weakList.get();
            if (!l) return;
            auto checked = sender.as<CheckBox>().IsChecked();
            if (checked && checked.Value()) l.SelectAll();
            else l.SelectedItems().Clear();
        });

        ContentDialogResult result = ContentDialogResult::None;
        try {
            result = co_await dialog.ShowAsync();
        } catch (winrt::hresult_error const&) {
            // Another dialog is open; same as cancelling.
        }

        std::vector<Utils::PlaylistEntry> chosen;
        if (result == ContentDialogResult::Primary) {
            auto selected = list.SelectedItems();
            for (uint32_t i = 0; i < list.Items().Size(); ++i) {
                uint32_t index = 0;
                if (selected.IndexOf(list.Items().GetAt(i), index)) chosen.push_back(info.entries[i]);
            }
        }
        if (chosen.empty()) EndDownloads(L"");
        else StartDownloads(std::move(chosen));
    }

    void MainWindow::StartDownloads(std::vector<Utils::PlaylistEntry> videos)
    {
        m_downloadJob = std::make_shared<DownloadJob>();
        m_downloadJob->videos = std::move(videos);
        if (m_downloadJob->videos.size() > 1) {
            BtnDownload().Content(box_value(winrt::to_hstring(Localization::Get().stopBtn)));
            BtnDownload().IsEnabled(true);
        }
        DownloadNext();
    }

    void MainWindow::EndDownloads(winrt::hstring const& status)
    {
        m_downloadJob = nullptr;
        m_isDownloading = false;
        BtnDownload().Content(box_value(winrt::to_hstring(Localization::Get().downloadPlayBtn)));
        BtnDownload().IsEnabled(true);
        PrgDownload().Visibility(Visibility::Collapsed);
        TxtDownloadStatus().Text(status);
    }

    // Starts the job's next video, or finishes the job when there is none left.
    void MainWindow::DownloadNext()
    {
        auto job = m_downloadJob;
        const size_t total = job->videos.size();
        if (job->next >= total || job->stopRequested) {
            auto& strings = Localization::Get();
            if (total == 1) {
                EndDownloads(winrt::to_hstring(job->succeeded ? strings.downloadComplete : strings.videoDownloadFailed));
            } else {
                EndDownloads(winrt::to_hstring((uint64_t)job->succeeded) + L" / " + winrt::to_hstring((uint64_t)total) +
                             winrt::to_hstring(strings.videosDownloaded));
            }
            return;
        }

        const size_t index = job->next++;
        const Utils::PlaylistEntry video = job->videos[index];
        const std::wstring title = Utf8ToWide(video.title);
        const std::wstring position = total > 1
            ? L"(" + std::to_wstring(index + 1) + L"/" + std::to_wstring(total) + L") " + title + L" - "
            : std::wstring();

        auto dispatcher = this->DispatcherQueue();
        auto progress = std::make_shared<std::atomic<float>>(0.0f);
        // `finished` belongs to this download alone and is also checked on the UI thread, so
        // a late update cannot overwrite the status of the next download or the final text.
        auto finished = std::make_shared<std::atomic<bool>>(false);

        std::thread([this, job, position, progress, finished, dispatcher]() {
            while (!*finished) {
                float pct = progress->load();
                dispatcher.TryEnqueue([this, job, position, pct, finished]() {
                    if (*finished) return;
                    PrgDownload().Value(pct * 100.0f);
                    auto& strings = Localization::Get();
                    if (job->stopRequested) {
                        TxtDownloadStatus().Text(winrt::to_hstring(strings.stoppingDownloads));
                        return;
                    }
                    std::wstring pctText = std::to_wstring((int)(pct * 100.0f)) + L"%";
                    TxtDownloadStatus().Text(winrt::hstring(position) + winrt::to_hstring(strings.downloading) + winrt::hstring(pctText));
                });
                Sleep(500);
            }
        }).detach();

        // 0 = auto-detect screen height as the cap
        Utils::YouTubeDownloader::DownloadAsync(video.url, 0, progress.get(),
            [this, job, title, progress, finished, dispatcher](bool success, const std::wstring& outPath, const std::string&) {
                dispatcher.TryEnqueue([this, job, success, outPath, title, finished]() {
                    *finished = true;
                    if (success) {
                        AddDownloadedVideo(outPath, title);
                        if (job->succeeded++ == 0) {
                            // Show the first video right away; the rest wait in the library.
                            auto& config = Config::ConfigManager::GetInstance().GetConfig();
                            config.lastVideoPath = outPath;
                            Config::ConfigManager::GetInstance().Save();
                            PostMessage(App::GetInstance()->GetWallpaperHwnd(), WM_APP_CONFIG_CHANGED, 0, 0);
                        }
                    }
                    DownloadNext();
                });
            });
    }

    void MainWindow::AddDownloadedVideo(const std::wstring& path, const std::wstring& title)
    {
        Config::WallpaperHistoryItem item;
        item.name = title.empty() ? L"YouTube Video" : title;
        item.path = path;
        item.thumbPath = Utils::ThumbnailGenerator::GenerateThumbnail(path);
        item.type = 3; // YouTube type

        auto& config = Config::ConfigManager::GetInstance().GetConfig();
        // Downloading the same video again replaces its entry.
        config.history.erase(
            std::remove_if(config.history.begin(), config.history.end(),
                [&](const auto& hi) { return hi.path == path; }),
            config.history.end());
        config.history.insert(config.history.begin(), item);
        Config::ConfigManager::GetInstance().Save();
        RefreshLibrary();
    }

    void MainWindow::TglBattery_Toggled(IInspectable const&, RoutedEventArgs const&)
    {
        auto& config = Config::ConfigManager::GetInstance().GetConfig();
        config.pauseOnBattery = TglBattery().IsOn();
        Config::ConfigManager::GetInstance().Save();
    }

    void MainWindow::TglFullscreen_Toggled(IInspectable const&, RoutedEventArgs const&)
    {
        auto& config = Config::ConfigManager::GetInstance().GetConfig();
        config.pauseOnFullscreen = TglFullscreen().IsOn();
        Config::ConfigManager::GetInstance().Save();
    }

    void MainWindow::TglStartup_Toggled(IInspectable const&, RoutedEventArgs const&)
    {
        wchar_t exePath[MAX_PATH];
        GetModuleFileName(nullptr, exePath, MAX_PATH);
        // Quoted: the user name, and so the install path, may contain spaces.
        const std::wstring runCommand = L"\"" + std::wstring(exePath) + L"\"";

        HKEY hKey;
        if (TglStartup().IsOn()) {
            if (RegCreateKeyEx(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Run", 0, nullptr, REG_OPTION_NON_VOLATILE, KEY_WRITE, nullptr, &hKey, nullptr) == ERROR_SUCCESS) {
                RegSetValueEx(hKey, L"WallpaperAnim", 0, REG_SZ, (const BYTE*)runCommand.c_str(), (DWORD)((runCommand.size() + 1) * sizeof(wchar_t)));
                RegCloseKey(hKey);
            }
        } else {
            if (RegOpenKeyEx(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Run", 0, KEY_WRITE, &hKey) == ERROR_SUCCESS) {
                RegDeleteValue(hKey, L"WallpaperAnim");
                RegCloseKey(hKey);
            }
        }
    }

    void MainWindow::CmbLanguage_SelectionChanged(IInspectable const&, SelectionChangedEventArgs const&)
    {
        const wchar_t* selected = CmbLanguage().SelectedIndex() == 0 ? L"tr" : L"en";
        // Also raised when the constructor preselects the current language; storing it then
        // would turn "follow the system" into a fixed choice.
        if (wcscmp(selected, Localization::CurrentLanguage()) == 0) return;

        auto& config = Config::ConfigManager::GetInstance().GetConfig();
        config.language = selected;
        Config::ConfigManager::GetInstance().Save();
        LoadLocalization();
    }

    void MainWindow::CmbFps_SelectionChanged(IInspectable const&, SelectionChangedEventArgs const&)
    {
        auto& config = Config::ConfigManager::GetInstance().GetConfig();
        int fps = 0; // Maximum (monitor Hz)
        switch (CmbFps().SelectedIndex()) {
            case 0: fps = 0;  break; // Maximum
            case 1: fps = 60; break;
            case 2: fps = 30; break;
        }
        config.maxFPS = fps;
        Config::ConfigManager::GetInstance().Save();
        // App::RenderLoop re-reads config.maxFPS on its next 1-second check, so the new
        // frame rate takes effect automatically within a second — no restart needed.
    }

    void MainWindow::CmbFitMode_SelectionChanged(IInspectable const&, SelectionChangedEventArgs const&)
    {
        auto& config = Config::ConfigManager::GetInstance().GetConfig();
        int idx = CmbFitMode().SelectedIndex();
        if (idx < 0) return;
        config.fitMode = idx; // 0=Fill, 1=Fit, 2=Stretch, 3=Center
        Config::ConfigManager::GetInstance().Save();
        // DX11Renderer::SetFitScale reads config.fitMode live each frame, so the change
        // is visible on the next rendered frame — no reload/restart needed.
    }

    void MainWindow::TglPlaylist_Toggled(IInspectable const&, RoutedEventArgs const&)
    {
        auto& config = Config::ConfigManager::GetInstance().GetConfig();
        config.playlistEnabled = TglPlaylist().IsOn();
        Config::ConfigManager::GetInstance().Save();
        // App::RenderLoop re-reads playlist settings on its next 1-second check.
    }

    void MainWindow::TglShuffle_Toggled(IInspectable const&, RoutedEventArgs const&)
    {
        auto& config = Config::ConfigManager::GetInstance().GetConfig();
        config.playlistShuffle = TglShuffle().IsOn();
        Config::ConfigManager::GetInstance().Save();
    }

    void MainWindow::CmbPlaylistInterval_SelectionChanged(IInspectable const&, SelectionChangedEventArgs const&)
    {
        auto& config = Config::ConfigManager::GetInstance().GetConfig();
        int minutes = 30;
        switch (CmbPlaylistInterval().SelectedIndex()) {
            case 0: minutes = 5;  break;
            case 1: minutes = 15; break;
            case 2: minutes = 30; break;
            case 3: minutes = 60; break;
        }
        config.playlistIntervalMin = minutes;
        Config::ConfigManager::GetInstance().Save();
    }

    // Rebuilds the active-playlist ComboBox from config ("Whole Library" + each playlist)
    // and reselects the active one. Guarded so it doesn't trigger the selection handler.
    void MainWindow::RefreshPlaylistUI()
    {
        auto& config = Config::ConfigManager::GetInstance().GetConfig();
        auto& strings = Localization::Get();

        m_suppressPlaylistEvents = true;
        CmbActivePlaylist().Items().Clear();
        {
            auto ci = winrt::Microsoft::UI::Xaml::Controls::ComboBoxItem();
            ci.Content(box_value(winrt::to_hstring(strings.allLibraryItem)));
            CmbActivePlaylist().Items().Append(ci);
        }
        int selectedIdx = 0;
        for (size_t i = 0; i < config.playlists.size(); ++i) {
            auto ci = winrt::Microsoft::UI::Xaml::Controls::ComboBoxItem();
            ci.Content(box_value(winrt::hstring(config.playlists[i].name)));
            CmbActivePlaylist().Items().Append(ci);
            if (config.playlists[i].name == config.activePlaylist) selectedIdx = (int)(i + 1);
        }
        CmbActivePlaylist().SelectedIndex(selectedIdx);
        m_suppressPlaylistEvents = false;
    }

    void MainWindow::CmbActivePlaylist_SelectionChanged(IInspectable const&, SelectionChangedEventArgs const&)
    {
        if (m_suppressPlaylistEvents) return;
        auto& config = Config::ConfigManager::GetInstance().GetConfig();
        int idx = CmbActivePlaylist().SelectedIndex();
        if (idx <= 0) {
            config.activePlaylist = L"";
        } else if (idx - 1 < (int)config.playlists.size()) {
            config.activePlaylist = config.playlists[idx - 1].name;
        }
        Config::ConfigManager::GetInstance().Save();
        RefreshLibrary(); // library cards' +/✓ buttons reflect the newly-selected list
    }

    void MainWindow::BtnCreatePlaylist_Click(IInspectable const&, RoutedEventArgs const&)
    {
        std::wstring name = TxtNewPlaylistName().Text().c_str();
        // Trim surrounding whitespace.
        size_t b = name.find_first_not_of(L" \t\r\n");
        size_t e = name.find_last_not_of(L" \t\r\n");
        name = (b == std::wstring::npos) ? L"" : name.substr(b, e - b + 1);
        if (name.empty()) return;

        auto& config = Config::ConfigManager::GetInstance().GetConfig();
        bool exists = false;
        for (const auto& pl : config.playlists) if (pl.name == name) { exists = true; break; }
        if (!exists) {
            Config::Playlist p;
            p.name = name;
            config.playlists.push_back(p);
        }
        config.activePlaylist = name; // select it so the user can start adding items
        Config::ConfigManager::GetInstance().Save();

        TxtNewPlaylistName().Text(L"");
        RefreshPlaylistUI();
        RefreshLibrary();
    }

    void MainWindow::BtnDeletePlaylist_Click(IInspectable const&, RoutedEventArgs const&)
    {
        auto& config = Config::ConfigManager::GetInstance().GetConfig();
        if (config.activePlaylist.empty()) return; // "Whole Library" isn't deletable
        config.playlists.erase(
            std::remove_if(config.playlists.begin(), config.playlists.end(),
                [&](const Config::Playlist& p) { return p.name == config.activePlaylist; }),
            config.playlists.end());
        config.activePlaylist = L"";
        Config::ConfigManager::GetInstance().Save();
        RefreshPlaylistUI();
        RefreshLibrary();
    }

    void MainWindow::BtnTogglePlaylistItem_Click(IInspectable const& sender, RoutedEventArgs const&)
    {
        auto button = sender.as<Button>();
        std::wstring path = winrt::unbox_value<hstring>(button.Tag()).c_str();

        auto& config = Config::ConfigManager::GetInstance().GetConfig();
        if (config.activePlaylist.empty()) return;
        for (auto& pl : config.playlists) {
            if (pl.name == config.activePlaylist) {
                auto it = std::find(pl.paths.begin(), pl.paths.end(), path);
                if (it != pl.paths.end()) pl.paths.erase(it); // toggle off
                else pl.paths.push_back(path);                 // toggle on
                break;
            }
        }
        Config::ConfigManager::GetInstance().Save();
        RefreshLibrary(); // flip this card's +/✓ icon
    }

    // Fills the single "%s" of a localized string.
    static winrt::hstring FormatVersion(const char* format, const std::string& version)
    {
        std::string text = format;
        auto pos = text.find("%s");
        if (pos != std::string::npos) text.replace(pos, 2, version);
        return winrt::to_hstring(text);
    }

    void MainWindow::TglAutoUpdate_Toggled(IInspectable const&, RoutedEventArgs const&)
    {
        auto& config = Config::ConfigManager::GetInstance().GetConfig();
        config.autoUpdateCheck = TglAutoUpdate().IsOn();
        Config::ConfigManager::GetInstance().Save();
    }

    void MainWindow::BtnUpdate_Click(IInspectable const&, RoutedEventArgs const&)
    {
        StartUpdateCheck(true);
    }

    void MainWindow::BtnUpdateDetails_Click(IInspectable const&, RoutedEventArgs const&)
    {
        ShowUpdateDialog();
    }

    void MainWindow::SetUpdateStatus(winrt::hstring const& text)
    {
        TxtUpdateStatus().Visibility(Visibility::Visible);
        TxtUpdateStatus().Text(text);
    }

    void MainWindow::ShowUpdateBar(bool closable)
    {
        BtnUpdateDetails().Visibility(closable ? Visibility::Visible : Visibility::Collapsed);
        BarUpdate().IsClosable(closable);
        BarUpdate().Visibility(Visibility::Visible);
        BarUpdate().IsOpen(true);
    }

    void MainWindow::HideUpdateBar()
    {
        BarUpdate().IsOpen(false);
        BarUpdate().Visibility(Visibility::Collapsed);
    }

    void MainWindow::AutoCheckForUpdate()
    {
        const auto& config = Config::ConfigManager::GetInstance().GetConfig();
        if (!config.autoUpdateCheck) return;
        // A timestamp in the future (clock was wrong once) must not disable checks for good.
        const int64_t elapsed = (int64_t)std::time(nullptr) - config.lastUpdateCheck;
        if (elapsed >= 0 && elapsed < 24 * 60 * 60) return;
        StartUpdateCheck(false);
    }

    void MainWindow::StartUpdateCheck(bool manual)
    {
        if (m_isUpdating) return;
        m_isUpdating = true;
        BtnUpdate().IsEnabled(false);
        if (manual) SetUpdateStatus(winrt::to_hstring(Localization::Get().checkingUpdate));

        auto dispatcher = this->DispatcherQueue();
        Utils::UpdateChecker::CheckForUpdateAsync([this, dispatcher, manual](const Utils::UpdateInfo& info) {
            dispatcher.TryEnqueue([this, info, manual]() { OnUpdateCheckFinished(info, manual); });
        });
    }

    void MainWindow::OnUpdateCheckFinished(const Utils::UpdateInfo& info, bool manual)
    {
        m_isUpdating = false;
        BtnUpdate().IsEnabled(true);
        auto& strings = Localization::Get();

        if (!info.errorMessage.empty()) {
            // The timestamp stays as it was, so the next hourly tick retries.
            if (manual) SetUpdateStatus(winrt::to_hstring(strings.updateCheckFailed));
            return;
        }

        auto& config = Config::ConfigManager::GetInstance().GetConfig();
        config.lastUpdateCheck = (int64_t)std::time(nullptr);
        Config::ConfigManager::GetInstance().Save();

        m_availableUpdate = info;
        if (!info.hasUpdate) {
            HideUpdateBar();
            if (manual) SetUpdateStatus(FormatVersion(strings.usingLatestVersion, "v" APP_VERSION_STRING));
            return;
        }

        // An explicit check always answers; the daily one respects "skip this version".
        if (!manual && config.skippedUpdateVersion == info.version) return;

        auto notice = FormatVersion(strings.newVersionAvailable, info.version);
        SetUpdateStatus(notice);
        BarUpdate().Message(notice);
        ShowUpdateBar(true);

        if (manual) {
            ShowUpdateDialog();
        } else if (!this->AppWindow().IsVisible()) {
            PostMessage(App::GetInstance()->GetWallpaperHwnd(), WM_APP_UPDATE_AVAILABLE, 0, 0);
        }
    }

    winrt::fire_and_forget MainWindow::ShowUpdateDialog()
    {
        auto lifetime = get_strong();
        if (!m_availableUpdate.hasUpdate || m_isUpdating) co_return;
        const std::string version = m_availableUpdate.version;

        try {
            auto& strings = Localization::Get();

            StackPanel panel;
            panel.Spacing(12);
            TextBlock body;
            body.Text(FormatVersion(strings.newVersionAvailable, version) + L"\nv" APP_VERSION_STRING_W L" \u2192 " +
                      winrt::to_hstring(version) + L"\n\n" +
                      winrt::to_hstring(strings.updateInstallDesc));
            body.TextWrapping(TextWrapping::Wrap);
            panel.Children().Append(body);
            HyperlinkButton notes;
            notes.Content(box_value(winrt::to_hstring(strings.updateReleaseNotes)));
            notes.NavigateUri(Uri(winrt::to_hstring(m_availableUpdate.releaseUrl)));
            panel.Children().Append(notes);

            ContentDialog dialog;
            dialog.XamlRoot(this->Content().XamlRoot());
            dialog.Title(box_value(winrt::to_hstring(strings.updateAvailable)));
            dialog.Content(panel);
            dialog.PrimaryButtonText(winrt::to_hstring(strings.updateInstallBtn));
            dialog.SecondaryButtonText(winrt::to_hstring(strings.updateSkipBtn));
            dialog.CloseButtonText(winrt::to_hstring(strings.updateLaterBtn));
            dialog.DefaultButton(ContentDialogButton::Primary);

            auto result = co_await dialog.ShowAsync();
            if (result == ContentDialogResult::Primary) {
                InstallUpdate();
            } else if (result == ContentDialogResult::Secondary) {
                Config::ConfigManager::GetInstance().GetConfig().skippedUpdateVersion = version;
                Config::ConfigManager::GetInstance().Save();
                HideUpdateBar();
            }
        } catch (winrt::hresult_error const&) {
            // Only one ContentDialog can be open at a time; the notice bar stays up, so the
            // user can come back to it.
            LogApp("MainWindow: update dialog could not be shown");
        }
    }

    void MainWindow::InstallUpdate()
    {
        if (m_isUpdating || !m_availableUpdate.hasUpdate) return;
        m_isUpdating = true;
        BtnUpdate().IsEnabled(false);
        PrgUpdate().Value(0);
        PrgUpdate().Visibility(Visibility::Visible);
        auto starting = winrt::to_hstring(Localization::Get().downloadingUpdate);
        SetUpdateStatus(starting);
        BarUpdate().Message(starting);
        ShowUpdateBar(false); // shows the progress on every tab, so it cannot be closed

        auto dispatcher = this->DispatcherQueue();
        auto progress = std::make_shared<std::atomic<float>>(0.0f);

        std::thread([this, progress, dispatcher]() {
            while (m_isUpdating) {
                float pct = progress->load();
                dispatcher.TryEnqueue([this, pct]() {
                    if (!m_isUpdating) return; // finished while this was queued
                    PrgUpdate().Value(pct * 100.0f);
                    auto& strings = Localization::Get();
                    // Fully downloaded: what is left is verifying, extracting and restarting.
                    auto text = pct >= 1.0f
                        ? winrt::to_hstring(strings.applyingUpdate)
                        : winrt::to_hstring(strings.downloading) + winrt::to_hstring((int)(pct * 100.0f)) + L"%";
                    SetUpdateStatus(text);
                    BarUpdate().Message(text);
                });
                Sleep(200);
            }
        }).detach();

        // On success the process exits and the updater script restarts it, so the callback
        // only ever reports failure. It also keeps `progress` alive for the download.
        Utils::UpdateChecker::DownloadAndApplyUpdateAsync(m_availableUpdate.downloadUrl, progress.get(),
            [this, progress, dispatcher](bool, const std::string&) {
                dispatcher.TryEnqueue([this]() {
                    m_isUpdating = false;
                    BtnUpdate().IsEnabled(true);
                    PrgUpdate().Visibility(Visibility::Collapsed);
                    auto failed = winrt::to_hstring(Localization::Get().updateFailed);
                    SetUpdateStatus(failed);
                    BarUpdate().Message(failed);
                    ShowUpdateBar(true); // "Details" doubles as retry
                });
            }, m_availableUpdate.sha256);
    }
}
