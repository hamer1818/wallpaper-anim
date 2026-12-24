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
#include <winrt/Microsoft.UI.Composition.SystemBackdrops.h>
#include <winrt/Microsoft.UI.Xaml.Automation.h>
#include <winrt/Microsoft.UI.Xaml.Input.h>
#include <winrt/Windows.Graphics.h>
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
    // Built from XAML text rather than in code so that the theme resources keep following
    // the system's light/dark mode.
    static constexpr wchar_t kCardXaml[] = LR"(
<Grid xmlns="http://schemas.microsoft.com/winfx/2006/xaml/presentation"
      xmlns:x="http://schemas.microsoft.com/winfx/2006/xaml"
      Width="228" CornerRadius="8" Background="{ThemeResource CardBackgroundFillColorDefaultBrush}">
    <Grid.RowDefinitions>
        <RowDefinition Height="128"/>
        <RowDefinition Height="Auto"/>
    </Grid.RowDefinitions>
    <Grid Background="{ThemeResource ControlFillColorSecondaryBrush}">
        <FontIcon Glyph="&#xEB9F;" FontSize="28" Foreground="{ThemeResource TextFillColorTertiaryBrush}"/>
        <Image x:Name="CardThumb" Stretch="UniformToFill" HorizontalAlignment="Center" VerticalAlignment="Center"/>
    </Grid>
    <Border x:Name="CardBadge" Visibility="Collapsed" Width="24" Height="24" CornerRadius="12" Margin="10"
            HorizontalAlignment="Left" VerticalAlignment="Top" Background="{ThemeResource AccentFillColorDefaultBrush}">
        <FontIcon Glyph="&#xE73E;" FontSize="12" Foreground="{ThemeResource TextOnAccentFillColorPrimaryBrush}"/>
    </Border>
    <Button x:Name="CardMore" Width="32" Height="32" Padding="0" Margin="8" BorderThickness="0" CornerRadius="6"
            HorizontalAlignment="Right" VerticalAlignment="Top">
        <Button.Resources>
            <SolidColorBrush x:Key="ButtonBackground" Color="#A0000000"/>
            <SolidColorBrush x:Key="ButtonBackgroundPointerOver" Color="#D0000000"/>
            <SolidColorBrush x:Key="ButtonBackgroundPressed" Color="#E0000000"/>
            <SolidColorBrush x:Key="ButtonForeground" Color="White"/>
            <SolidColorBrush x:Key="ButtonForegroundPointerOver" Color="White"/>
            <SolidColorBrush x:Key="ButtonForegroundPressed" Color="White"/>
        </Button.Resources>
        <FontIcon Glyph="&#xE712;" FontSize="14"/>
    </Button>
    <StackPanel Grid.Row="1" Padding="12,8,12,10">
        <TextBlock x:Name="CardName" TextTrimming="CharacterEllipsis" TextWrapping="NoWrap"/>
        <TextBlock x:Name="CardCaption" Style="{ThemeResource CaptionTextBlockStyle}" TextWrapping="NoWrap"
                   TextTrimming="CharacterEllipsis" Foreground="{ThemeResource TextFillColorSecondaryBrush}"/>
        <TextBlock x:Name="CardMissing" Visibility="Collapsed" Style="{ThemeResource CaptionTextBlockStyle}"
                   TextWrapping="NoWrap" Foreground="{ThemeResource SystemFillColorCriticalBrush}"/>
    </StackPanel>
    <Border Grid.RowSpan="2" IsHitTestVisible="False" BorderThickness="1" CornerRadius="8"
            BorderBrush="{ThemeResource CardStrokeColorDefaultBrush}"/>
    <Border x:Name="CardActive" Grid.RowSpan="2" IsHitTestVisible="False" Visibility="Collapsed" BorderThickness="2"
            CornerRadius="8" BorderBrush="{ThemeResource AccentFillColorDefaultBrush}"/>
</Grid>)";

    // Wallpaper name with a small thumbnail, for the lists on the playlists page.
    static constexpr wchar_t kRowXaml[] = LR"(
<StackPanel xmlns="http://schemas.microsoft.com/winfx/2006/xaml/presentation"
            xmlns:x="http://schemas.microsoft.com/winfx/2006/xaml"
            Orientation="Horizontal" Spacing="12" Padding="0,6">
    <Border Width="64" Height="36" CornerRadius="4" Background="{ThemeResource ControlFillColorSecondaryBrush}">
        <Image x:Name="RowThumb" Stretch="UniformToFill"/>
    </Border>
    <TextBlock x:Name="RowName" VerticalAlignment="Center"/>
</StackPanel>)";

    static hstring Loc(const char* utf8) { return winrt::to_hstring(utf8); }

    // Fills the single "%s" of a localized string.
    static hstring LocFormat(const char* format, std::wstring_view value)
    {
        std::wstring text{ winrt::to_hstring(format) };
        const auto pos = text.find(L"%s");
        if (pos != std::wstring::npos) text.replace(pos, 2, value);
        return hstring(text);
    }

    // The title of a row is a separate TextBlock, so screen readers need to be told.
    static void SetName(DependencyObject const& control, const char* utf8)
    {
        winrt::Microsoft::UI::Xaml::Automation::AutomationProperties::SetName(control, Loc(utf8));
    }

    static void SetThumbnail(Image const& image, std::wstring const& thumbPath, int width)
    {
        std::error_code ec;
        if (thumbPath.empty() || !std::filesystem::exists(thumbPath, ec)) return;
        BitmapImage bitmap;
        // Decode at display size; full-size decodes add up quickly.
        bitmap.DecodePixelType(DecodePixelType::Logical);
        bitmap.DecodePixelWidth(width);
        bitmap.UriSource(Uri(L"file:///" + hstring(thumbPath)));
        image.Source(bitmap);
    }

    static UIElement MakeRow(std::wstring const& name, std::wstring const& thumbPath)
    {
        auto row = Markup::XamlReader::Load(kRowXaml).as<StackPanel>();
        row.FindName(L"RowName").as<TextBlock>().Text(name);
        SetThumbnail(row.FindName(L"RowThumb").as<Image>(), thumbPath, 64);
        return row;
    }

    static Config::Playlist* FindPlaylist(std::wstring const& name)
    {
        for (auto& playlist : Config::ConfigManager::GetInstance().GetConfig().playlists) {
            if (playlist.name == name) return &playlist;
        }
        return nullptr;
    }

    static bool Contains(Config::Playlist const& playlist, std::wstring const& path)
    {
        return std::find(playlist.paths.begin(), playlist.paths.end(), path) != playlist.paths.end();
    }

    // Replaces the entries, keeping the selected position.
    static void SetItems(ComboBox const& box, std::initializer_list<const char*> items)
    {
        const int32_t selected = box.SelectedIndex();
        box.Items().Clear();
        for (const char* item : items) box.Items().Append(box_value(Loc(item)));
        box.SelectedIndex(selected);
    }

    MainWindow::MainWindow()
    {
        LogApp("MainWindow: Entering constructor");
        InitializeComponent();
        LogApp("MainWindow: InitializeComponent done");
        
        ExtendsContentIntoTitleBar(true);
        SetTitleBar(AppTitleBar());

        // Windows 10 has no Mica; there the solid background set in XAML stays.
        try {
            if (winrt::Microsoft::UI::Composition::SystemBackdrops::MicaController::IsSupported()) {
                SystemBackdrop(winrt::Microsoft::UI::Xaml::Media::MicaBackdrop());
                RootGrid().Background(nullptr);
            }
        } catch (...) {
            LogApp("MainWindow: MicaBackdrop failed (handled)");
        }

        LogApp("MainWindow: Loading Config");
        // Initialize Settings from Config
        auto& config = Config::ConfigManager::GetInstance().GetConfig();
        
        // The selectors need their entries before a position can be selected.
        LoadLocalization();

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

        NavigateTo(NavLibrary());
        SetInitialSize();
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

    void MainWindow::SetInitialSize()
    {
        const auto area = winrt::Microsoft::UI::Windowing::DisplayArea::GetFromWindowId(
            this->AppWindow().Id(), winrt::Microsoft::UI::Windowing::DisplayAreaFallback::Primary).WorkArea();
        const double scale = GetDpiForWindow(GetWindowHandle()) / 96.0; // AppWindow uses pixels
        const int32_t width = std::min((int32_t)(1080 * scale), area.Width);
        const int32_t height = std::min((int32_t)(740 * scale), area.Height);
        this->AppWindow().MoveAndResize({ area.X + (area.Width - width) / 2, area.Y + (area.Height - height) / 2,
                                          width, height });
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

        m_updatingUi = true;

        Title(Loc(strings.settingsTitle));

        // Navigation and page headers
        NavLibrary().Content(box_value(Loc(strings.tabLibrary)));
        NavAdd().Content(box_value(Loc(strings.tabAddNew)));
        NavPlaylists().Content(box_value(Loc(strings.playlistsHeader)));
        NavSettings().Content(box_value(Loc(strings.tabSettings)));
        NavAbout().Content(box_value(Loc(strings.aboutTitle)));
        TxtLibraryHeader().Text(Loc(strings.tabLibrary));
        TxtAddHeader().Text(Loc(strings.tabAddNew));
        TxtPlaylistsPageHeader().Text(Loc(strings.playlistsHeader));
        TxtSettingsHeader().Text(Loc(strings.tabSettings));
        TxtAboutHeader().Text(Loc(strings.aboutTitle));

        // Library
        TxtLibraryHint().Text(Loc(strings.libraryHint));
        TxtGoToAdd().Text(Loc(strings.tabAddNew));
        TxtLibraryEmptyTitle().Text(Loc(strings.libraryEmptyTitle));
        TxtLibraryEmptyDesc().Text(Loc(strings.noHistory));

        // Add
        TxtAddSubtitle().Text(Loc(strings.addSubtitle));
        TxtLocalTitle().Text(Loc(strings.localFile));
        TxtLocalDesc().Text(Loc(strings.browsePC));
        TxtBrowse().Text(Loc(strings.browseBtn));
        TxtYoutubeTitle().Text(Loc(strings.youtubeVideo));
        TxtYoutubeDesc().Text(Loc(strings.youtubeDesc));
        const bool canStop = m_downloadJob && m_downloadJob->videos.size() > 1;
        BtnDownload().Content(box_value(Loc(canStop ? strings.stopBtn : strings.downloadPlayBtn)));
        TxtYoutubeUrl().PlaceholderText(Loc(strings.youtubePlaceholder));
        SetName(TxtYoutubeUrl(), strings.youtubeDesc);

        // Playlists
        TxtPlaylistDesc().Text(Loc(strings.playlistDesc));
        TxtPlaylistTitle().Text(Loc(strings.playlistTitle));
        SetName(TglPlaylist(), strings.playlistTitle);
        TxtActivePlaylistLabel().Text(Loc(strings.activePlaylistLabel));
        TxtPlaylistHint().Text(Loc(strings.playlistHint));
        SetName(CmbActivePlaylist(), strings.activePlaylistLabel);
        TxtPlaylistIntervalLabel().Text(Loc(strings.playlistIntervalLabel));
        SetName(CmbPlaylistInterval(), strings.playlistIntervalLabel);
        SetItems(CmbPlaylistInterval(), { strings.interval5, strings.interval15, strings.interval30, strings.interval60 });
        TxtShuffle().Text(Loc(strings.playlistShuffle));
        SetName(TglShuffle(), strings.playlistShuffle);
        TxtPlaylistsHeader().Text(Loc(strings.myPlaylists));
        TxtCreatePlaylist().Text(Loc(strings.newPlaylistBtn));
        TxtNoPlaylists().Text(Loc(strings.noPlaylists));
        TxtPlaylistEmpty().Text(Loc(strings.playlistEmpty));
        TxtAddToPlaylist().Text(Loc(strings.addBtn));
        BtnRemoveFromPlaylist().Content(box_value(Loc(strings.removeFromPlaylist)));
        SetName(BtnDeletePlaylist(), strings.deletePlaylistTitle);
        ToolTipService::SetToolTip(BtnDeletePlaylist(), box_value(Loc(strings.deletePlaylistTitle)));

        // Settings
        TxtSectionPlayback().Text(Loc(strings.performance));
        TxtFitModeLabel().Text(Loc(strings.fitModeLabel));
        TxtFitModeDesc().Text(Loc(strings.fitModeDesc));
        SetName(CmbFitMode(), strings.fitModeLabel);
        SetItems(CmbFitMode(), { strings.fitFill, strings.fitFit, strings.fitStretch, strings.fitCenter });
        TxtFpsLabel().Text(Loc(strings.maxFps));
        TxtFpsDesc().Text(Loc(strings.fpsDesc));
        SetName(CmbFps(), strings.maxFps);
        SetItems(CmbFps(), { strings.fpsMax, "60 FPS", "30 FPS" });
        TxtSectionPower().Text(Loc(strings.powerSaving));
        TxtTglFullscreen().Text(Loc(strings.pauseFullscreen));
        TxtTglFullscreenDesc().Text(Loc(strings.pauseFullscreenDesc));
        SetName(TglFullscreen(), strings.pauseFullscreen);
        TxtTglBattery().Text(Loc(strings.pauseBattery));
        TxtTglBatteryDesc().Text(Loc(strings.pauseBatteryDesc));
        SetName(TglBattery(), strings.pauseBattery);
        TxtSectionGeneral().Text(Loc(strings.generalSection));
        TxtTglStartup().Text(Loc(strings.runAtStartup));
        TxtTglStartupDesc().Text(Loc(strings.runAtStartupDesc));
        SetName(TglStartup(), strings.runAtStartup);
        TxtLanguageLabel().Text(Loc(strings.languageLabel));
        SetName(CmbLanguage(), strings.languageLabel);
        if (CmbLanguage().Items().Size() == 0) { // the same in every language
            CmbLanguage().Items().Append(box_value(L"T\u00FCrk\u00E7e"));
            CmbLanguage().Items().Append(box_value(L"English"));
        }

        // About and updates
        TxtAppVersion().Text(L"WallpaperAnim " APP_VERSION_STRING_W);
        TxtAboutBody().Text(Loc(strings.aboutBody));
        LnkProject().Content(box_value(Loc(strings.projectPage)));
        TxtUpdateHeader().Text(Loc(strings.checkUpdate));
        TxtUpdateRow().Text(Loc(strings.updateRowTitle));
        TxtUpdateStatus().Text(Loc(strings.updateIdle));
        BtnUpdate().Content(box_value(Loc(strings.updateBtn)));
        BtnUpdateDetails().Content(box_value(Loc(strings.updateDetailsBtn)));
        TxtTglAutoUpdate().Text(Loc(strings.autoUpdateLabel));
        TxtTglAutoUpdateDesc().Text(Loc(strings.autoUpdateDesc));
        SetName(TglAutoUpdate(), strings.autoUpdateLabel);

        m_updatingUi = false;

        // These show localized text of their own ("Whole library", "In use").
        RefreshPlaylistUI();
        RefreshLibrary();
    }

    void MainWindow::NavigateTo(NavigationViewItem const& item)
    {
        Nav().SelectedItem(item); // Nav_SelectionChanged shows the page
    }

    void MainWindow::Nav_SelectionChanged(NavigationView const&, NavigationViewSelectionChangedEventArgs const& e)
    {
        auto item = e.SelectedItem().try_as<NavigationViewItem>();
        if (!item) return;
        const auto tag = unbox_value<hstring>(item.Tag());
        const auto show = [&](UIElement const& page, std::wstring_view name) {
            page.Visibility(tag == name ? Visibility::Visible : Visibility::Collapsed);
        };
        show(PageLibrary(), L"library");
        show(PageAdd(), L"add");
        show(PagePlaylists(), L"playlists");
        show(PageSettings(), L"settings");
        show(PageAbout(), L"about");
    }

    void MainWindow::BtnGoToAdd_Click(IInspectable const&, RoutedEventArgs const&)
    {
        NavigateTo(NavAdd());
    }

    void MainWindow::RefreshLibrary()
    {
        auto& strings = Localization::Get();
        const auto& history = Config::ConfigManager::GetInstance().GetConfig().history;
        LibraryGridView().Items().Clear();

        for (const auto& item : history) {
            auto card = Markup::XamlReader::Load(kCardXaml).as<Grid>();
            card.Tag(box_value(hstring(item.path))); // read back on click
            card.FindName(L"CardName").as<TextBlock>().Text(item.name);
            ToolTipService::SetToolTip(card, box_value(hstring(item.name)));
            SetThumbnail(card.FindName(L"CardThumb").as<Image>(), item.thumbPath, 228);

            // The menu is built when opened: it lists the playlists of that moment.
            auto more = card.FindName(L"CardMore").as<Button>();
            SetName(more, strings.moreOptions);
            more.Click([this, path = item.path](IInspectable const& sender, RoutedEventArgs const&) {
                BuildCardMenu(path).ShowAt(sender.as<FrameworkElement>());
            });
            card.RightTapped([this, path = item.path](IInspectable const& sender, Input::RightTappedRoutedEventArgs const& e) {
                auto target = sender.as<FrameworkElement>();
                BuildCardMenu(path).ShowAt(target, e.GetPosition(target));
                e.Handled(true);
            });

            LibraryGridView().Items().Append(card);
        }

        PanelLibraryEmpty().Visibility(history.empty() ? Visibility::Visible : Visibility::Collapsed);
        TxtLibraryHint().Visibility(history.empty() ? Visibility::Collapsed : Visibility::Visible);
        UpdateActiveCard();
    }

    void MainWindow::UpdateActiveCard()
    {
        auto& strings = Localization::Get();
        const auto& config = Config::ConfigManager::GetInstance().GetConfig();
        auto cards = LibraryGridView().Items();
        // Cards are in history order; every change of the history rebuilds them.
        const uint32_t count = std::min(cards.Size(), (uint32_t)config.history.size());
        for (uint32_t i = 0; i < count; ++i) {
            const auto& item = config.history[i];
            auto card = cards.GetAt(i).as<Grid>();
            const bool active = item.path == config.lastVideoPath;
            const auto visibility = active ? Visibility::Visible : Visibility::Collapsed;
            card.FindName(L"CardBadge").as<Border>().Visibility(visibility);
            card.FindName(L"CardActive").as<Border>().Visibility(visibility);

            std::error_code ec;
            const bool missing = !std::filesystem::exists(item.path, ec);
            card.FindName(L"CardCaption").as<TextBlock>().Visibility(missing ? Visibility::Collapsed : Visibility::Visible);
            card.FindName(L"CardMissing").as<TextBlock>().Visibility(missing ? Visibility::Visible : Visibility::Collapsed);
            card.FindName(L"CardMissing").as<TextBlock>().Text(Loc(strings.fileMissing));

            hstring caption;
            if (active) caption = Loc(strings.inUse);
            else if (item.type == 1) caption = L"GIF";
            else if (item.type == 2) caption = Loc(strings.typeShader);
            else if (item.type == 3) caption = L"YouTube";
            else caption = L"Video";
            card.FindName(L"CardCaption").as<TextBlock>().Text(caption);
        }
    }

    MenuFlyout MainWindow::BuildCardMenu(std::wstring const& path)
    {
        auto& strings = Localization::Get();
        MenuFlyout menu;

        MenuFlyoutItem apply;
        apply.Text(Loc(strings.applyBtn));
        apply.Click([this, path](auto&&, auto&&) { ApplyWallpaper(path); });
        menu.Items().Append(apply);

        MenuFlyoutSubItem lists;
        lists.Text(Loc(strings.addToPlaylist));
        for (const auto& playlist : Config::ConfigManager::GetInstance().GetConfig().playlists) {
            ToggleMenuFlyoutItem entry;
            entry.Text(playlist.name);
            entry.IsChecked(Contains(playlist, path));
            entry.Click([this, path, name = playlist.name](auto&&, auto&&) {
                Config::Playlist* target = FindPlaylist(name);
                if (!target) return;
                if (Contains(*target, path)) std::erase(target->paths, path);
                else target->paths.push_back(path);
                Config::ConfigManager::GetInstance().Save();
                ShowSelectedPlaylist();
            });
            lists.Items().Append(entry);
        }
        if (lists.Items().Size() > 0) lists.Items().Append(MenuFlyoutSeparator());
        MenuFlyoutItem create;
        create.Text(Loc(strings.newPlaylistBtn));
        create.Click([this, path](auto&&, auto&&) { AddToNewPlaylist(path); });
        lists.Items().Append(create);
        menu.Items().Append(lists);

        menu.Items().Append(MenuFlyoutSeparator());
        MenuFlyoutItem remove;
        remove.Text(Loc(strings.remove));
        remove.Click([this, path](auto&&, auto&&) { ConfirmRemoveWallpaper(path); });
        menu.Items().Append(remove);
        return menu;
    }

    winrt::fire_and_forget MainWindow::AddToNewPlaylist(std::wstring path)
    {
        auto lifetime = get_strong();
        const std::wstring name{ co_await AskPlaylistName() };
        if (name.empty()) co_return;
        CreatePlaylist(name);
        Config::Playlist* playlist = FindPlaylist(name);
        if (!playlist || Contains(*playlist, path)) co_return;
        playlist->paths.push_back(path);
        Config::ConfigManager::GetInstance().Save();
        ShowSelectedPlaylist();
    }

    IAsyncOperation<bool> MainWindow::Confirm(hstring title, hstring body, hstring action)
    {
        auto lifetime = get_strong();
        TextBlock text;
        text.Text(body);
        text.TextWrapping(TextWrapping::Wrap);

        ContentDialog dialog;
        dialog.XamlRoot(this->Content().XamlRoot());
        dialog.Title(box_value(title));
        dialog.Content(text);
        dialog.PrimaryButtonText(action);
        dialog.CloseButtonText(Loc(Localization::Get().cancelBtn));
        dialog.DefaultButton(ContentDialogButton::Close);
        try {
            co_return co_await dialog.ShowAsync() == ContentDialogResult::Primary;
        } catch (winrt::hresult_error const&) {
            // Another dialog is open; same as cancelling.
        }
        co_return false;
    }

    // The trimmed name, or empty when cancelled.
    IAsyncOperation<hstring> MainWindow::AskPlaylistName()
    {
        auto lifetime = get_strong();
        auto& strings = Localization::Get();
        TextBox input;
        input.PlaceholderText(Loc(strings.newPlaylistPlaceholder));

        ContentDialog dialog;
        dialog.XamlRoot(this->Content().XamlRoot());
        dialog.Title(box_value(Loc(strings.newPlaylistBtn)));
        dialog.Content(input);
        dialog.PrimaryButtonText(Loc(strings.createBtn));
        dialog.CloseButtonText(Loc(strings.cancelBtn));
        dialog.DefaultButton(ContentDialogButton::Primary);
        try {
            if (co_await dialog.ShowAsync() != ContentDialogResult::Primary) co_return hstring();
        } catch (winrt::hresult_error const&) {
            co_return hstring();
        }
        const std::wstring name{ input.Text() };
        const size_t first = name.find_first_not_of(L" \t\r\n");
        if (first == std::wstring::npos) co_return hstring();
        const size_t last = name.find_last_not_of(L" \t\r\n");
        co_return hstring(name.substr(first, last - first + 1));
    }

    void MainWindow::LibraryGridView_ItemClick(IInspectable const&, ItemClickEventArgs const& e)
    {
        auto clickedGrid = e.ClickedItem().as<winrt::Microsoft::UI::Xaml::Controls::Grid>();
        auto path = winrt::unbox_value<hstring>(clickedGrid.Tag());

        ApplyWallpaper(std::wstring(path));
    }

    void MainWindow::ApplyWallpaper(std::wstring const& path)
    {
        Config::ConfigManager::GetInstance().GetConfig().lastVideoPath = path;
        Config::ConfigManager::GetInstance().Save();
        UpdateActiveCard();

        // Notify background window
        PostMessage(App::GetInstance()->GetWallpaperHwnd(), WM_APP_CONFIG_CHANGED, 0, 0);
    }

    winrt::fire_and_forget MainWindow::ConfirmRemoveWallpaper(std::wstring path)
    {
        auto lifetime = get_strong();
        auto& strings = Localization::Get();
        hstring body;
        for (const auto& item : Config::ConfigManager::GetInstance().GetConfig().history) {
            if (item.path != path) continue;
            // Only downloads are deleted from disk; see RemoveWallpaper.
            body = LocFormat(item.type == 3 ? strings.removeConfirmDownload : strings.removeConfirmFile, item.name);
            break;
        }
        if (co_await Confirm(Loc(strings.removeConfirmTitle), body, Loc(strings.remove))) RemoveWallpaper(path);
    }

    void MainWindow::RemoveWallpaper(std::wstring const& path)
    {
        auto& config = Config::ConfigManager::GetInstance().GetConfig();
        auto it = std::remove_if(config.history.begin(), config.history.end(), [&](const auto& item) {
            return item.path == path;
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
                std::erase(pl.paths, path);
            }
            Config::ConfigManager::GetInstance().Save();
            RefreshLibrary();
            ShowSelectedPlaylist();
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
            NavigateTo(NavLibrary());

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
        SetDownloadStatus(winrt::to_hstring(Localization::Get().downloadStarting));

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
        SetDownloadStatus(L"");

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

    void MainWindow::SetDownloadStatus(winrt::hstring const& text)
    {
        TxtDownloadStatus().Text(text);
        TxtDownloadStatus().Visibility(text.empty() ? Visibility::Collapsed : Visibility::Visible);
    }

    void MainWindow::EndDownloads(winrt::hstring const& status)
    {
        m_downloadJob = nullptr;
        m_isDownloading = false;
        BtnDownload().Content(box_value(winrt::to_hstring(Localization::Get().downloadPlayBtn)));
        BtnDownload().IsEnabled(true);
        PrgDownload().Visibility(Visibility::Collapsed);
        SetDownloadStatus(status);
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
            // Show the result, unless the user has moved on to another page meanwhile.
            if (job->succeeded > 0 && PageAdd().Visibility() == Visibility::Visible) {
                TxtYoutubeUrl().Text(L"");
                NavigateTo(NavLibrary());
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
                        SetDownloadStatus(winrt::to_hstring(strings.stoppingDownloads));
                        return;
                    }
                    std::wstring pctText = std::to_wstring((int)(pct * 100.0f)) + L"%";
                    SetDownloadStatus(winrt::hstring(position) + winrt::to_hstring(strings.downloading) + winrt::hstring(pctText));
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
                            UpdateActiveCard();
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
        if (m_updatingUi || CmbLanguage().SelectedIndex() < 0) return;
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
        if (m_updatingUi || CmbFps().SelectedIndex() < 0) return;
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
        if (m_updatingUi || CmbFitMode().SelectedIndex() < 0) return;
        auto& config = Config::ConfigManager::GetInstance().GetConfig();
        int idx = CmbFitMode().SelectedIndex();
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
        if (m_updatingUi || CmbPlaylistInterval().SelectedIndex() < 0) return;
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

    // Rebuilds the rotation source ("Whole library" + each playlist) and the list of playlists
    // from config, keeping what is selected. Guarded so it doesn't trigger their handlers.
    void MainWindow::RefreshPlaylistUI()
    {
        auto& config = Config::ConfigManager::GetInstance().GetConfig();
        auto& strings = Localization::Get();

        m_updatingUi = true;
        const std::wstring shown = SelectedPlaylistName();
        CmbActivePlaylist().Items().Clear();
        LstPlaylists().Items().Clear();
        CmbActivePlaylist().Items().Append(box_value(Loc(strings.allLibraryItem)));
        int shownIdx = config.playlists.empty() ? -1 : 0;
        int selectedIdx = 0;
        for (size_t i = 0; i < config.playlists.size(); ++i) {
            const auto name = box_value(hstring(config.playlists[i].name));
            CmbActivePlaylist().Items().Append(name);
            LstPlaylists().Items().Append(name);
            if (config.playlists[i].name == shown) shownIdx = (int)i;
            if (config.playlists[i].name == config.activePlaylist) selectedIdx = (int)(i + 1);
        }
        CmbActivePlaylist().SelectedIndex(selectedIdx);
        LstPlaylists().SelectedIndex(shownIdx);
        m_updatingUi = false;

        const bool none = config.playlists.empty();
        PanelNoPlaylists().Visibility(none ? Visibility::Visible : Visibility::Collapsed);
        PanelPlaylists().Visibility(none ? Visibility::Collapsed : Visibility::Visible);
        ShowSelectedPlaylist();
    }

    void MainWindow::CmbActivePlaylist_SelectionChanged(IInspectable const&, SelectionChangedEventArgs const&)
    {
        if (m_updatingUi) return;
        auto& config = Config::ConfigManager::GetInstance().GetConfig();
        int idx = CmbActivePlaylist().SelectedIndex();
        if (idx <= 0) {
            config.activePlaylist = L"";
        } else if (idx - 1 < (int)config.playlists.size()) {
            config.activePlaylist = config.playlists[idx - 1].name;
        }
        Config::ConfigManager::GetInstance().Save();
    }

    std::wstring MainWindow::SelectedPlaylistName()
    {
        auto selected = LstPlaylists().SelectedItem();
        return selected ? std::wstring(unbox_value<hstring>(selected)) : std::wstring();
    }

    // Fills the right half of the playlists panel.
    void MainWindow::ShowSelectedPlaylist()
    {
        const std::wstring name = SelectedPlaylistName();
        const auto& history = Config::ConfigManager::GetInstance().GetConfig().history;
        TxtPlaylistName().Text(name);
        LstPlaylistItems().Items().Clear();
        if (const Config::Playlist* playlist = FindPlaylist(name)) {
            for (const auto& path : playlist->paths) {
                const auto item = std::find_if(history.begin(), history.end(),
                                               [&](const auto& hi) { return hi.path == path; });
                LstPlaylistItems().Items().Append(item != history.end()
                    ? MakeRow(item->name, item->thumbPath)
                    : MakeRow(std::filesystem::path(path).filename().wstring(), L""));
            }
        }
        const bool empty = LstPlaylistItems().Items().Size() == 0;
        TxtPlaylistEmpty().Visibility(empty ? Visibility::Visible : Visibility::Collapsed);
        BtnRemoveFromPlaylist().Visibility(empty ? Visibility::Collapsed : Visibility::Visible);
        BtnRemoveFromPlaylist().IsEnabled(false);
    }

    void MainWindow::LstPlaylists_SelectionChanged(IInspectable const&, SelectionChangedEventArgs const&)
    {
        if (!m_updatingUi) ShowSelectedPlaylist();
    }

    void MainWindow::LstPlaylistItems_SelectionChanged(IInspectable const&, SelectionChangedEventArgs const&)
    {
        BtnRemoveFromPlaylist().IsEnabled(LstPlaylistItems().SelectedItems().Size() > 0);
    }

    // Creates the playlist unless the name is taken, and selects it either way.
    void MainWindow::CreatePlaylist(std::wstring const& name)
    {
        if (!FindPlaylist(name)) {
            Config::Playlist playlist;
            playlist.name = name;
            Config::ConfigManager::GetInstance().GetConfig().playlists.push_back(playlist);
            Config::ConfigManager::GetInstance().Save();
            RefreshPlaylistUI();
        }
        const auto& playlists = Config::ConfigManager::GetInstance().GetConfig().playlists;
        for (size_t i = 0; i < playlists.size(); ++i) {
            if (playlists[i].name == name) LstPlaylists().SelectedIndex((int32_t)i);
        }
    }

    winrt::fire_and_forget MainWindow::BtnCreatePlaylist_Click(IInspectable const&, RoutedEventArgs const&)
    {
        auto lifetime = get_strong();
        const std::wstring name{ co_await AskPlaylistName() };
        if (!name.empty()) CreatePlaylist(name);
    }

    winrt::fire_and_forget MainWindow::BtnDeletePlaylist_Click(IInspectable const&, RoutedEventArgs const&)
    {
        auto lifetime = get_strong();
        auto& strings = Localization::Get();
        const std::wstring name = SelectedPlaylistName();
        if (name.empty()) co_return;
        if (!co_await Confirm(Loc(strings.deletePlaylistTitle), LocFormat(strings.deletePlaylistConfirm, name),
                              Loc(strings.deleteBtn))) co_return;

        auto& config = Config::ConfigManager::GetInstance().GetConfig();
        std::erase_if(config.playlists, [&](const Config::Playlist& p) { return p.name == name; });
        if (config.activePlaylist == name) config.activePlaylist.clear(); // back to the whole library
        Config::ConfigManager::GetInstance().Save();
        RefreshPlaylistUI();
    }

    // Lets the user tick library wallpapers that are not in the selected playlist yet.
    winrt::fire_and_forget MainWindow::BtnAddToPlaylist_Click(IInspectable const&, RoutedEventArgs const&)
    {
        auto lifetime = get_strong();
        auto& strings = Localization::Get();
        const std::wstring name = SelectedPlaylistName();
        const Config::Playlist* playlist = FindPlaylist(name);
        if (!playlist) co_return;

        std::vector<std::wstring> offered;
        ListView list;
        list.SelectionMode(ListViewSelectionMode::Multiple);
        list.MaxHeight(360);
        for (const auto& item : Config::ConfigManager::GetInstance().GetConfig().history) {
            if (Contains(*playlist, item.path)) continue;
            offered.push_back(item.path);
            list.Items().Append(MakeRow(item.name, item.thumbPath));
        }

        StackPanel panel;
        panel.Spacing(12);
        TextBlock prompt;
        prompt.Text(Loc(offered.empty() ? strings.nothingToAdd : strings.pickWallpapers));
        prompt.TextWrapping(TextWrapping::Wrap);
        panel.Children().Append(prompt);
        panel.Children().Append(list);

        ContentDialog dialog;
        dialog.XamlRoot(this->Content().XamlRoot());
        dialog.Title(box_value(hstring(name)));
        dialog.Content(panel);
        dialog.PrimaryButtonText(Loc(strings.addBtn));
        dialog.CloseButtonText(Loc(strings.cancelBtn));
        dialog.DefaultButton(ContentDialogButton::Primary);
        dialog.IsPrimaryButtonEnabled(false);
        // Weak: the list belongs to the dialog, so a strong reference back would leak both.
        list.SelectionChanged([weakDialog = make_weak(dialog)](IInspectable const& sender, SelectionChangedEventArgs const&) {
            if (auto d = weakDialog.get()) d.IsPrimaryButtonEnabled(sender.as<ListView>().SelectedItems().Size() > 0);
        });

        try {
            if (co_await dialog.ShowAsync() != ContentDialogResult::Primary) co_return;
        } catch (winrt::hresult_error const&) {
            co_return; // another dialog is open
        }

        // Looked up again: the config may have changed while the dialog was open.
        Config::Playlist* target = FindPlaylist(name);
        if (!target) co_return;
        for (const auto& range : list.SelectedRanges()) {
            for (int32_t i = range.FirstIndex(); i <= range.LastIndex(); ++i) {
                if (!Contains(*target, offered[i])) target->paths.push_back(offered[i]);
            }
        }
        Config::ConfigManager::GetInstance().Save();
        ShowSelectedPlaylist();
    }

    void MainWindow::BtnRemoveFromPlaylist_Click(IInspectable const&, RoutedEventArgs const&)
    {
        Config::Playlist* playlist = FindPlaylist(SelectedPlaylistName());
        if (!playlist) return;
        // The rows are in playlist order.
        std::vector<std::wstring> removed;
        for (const auto& range : LstPlaylistItems().SelectedRanges()) {
            for (int32_t i = range.FirstIndex(); i <= range.LastIndex(); ++i) {
                if (i < (int32_t)playlist->paths.size()) removed.push_back(playlist->paths[i]);
            }
        }
        for (const auto& path : removed) std::erase(playlist->paths, path);
        Config::ConfigManager::GetInstance().Save();
        ShowSelectedPlaylist();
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
            if (manual) SetUpdateStatus(LocFormat(strings.usingLatestVersion, L"v" APP_VERSION_STRING_W));
            return;
        }

        // An explicit check always answers; the daily one respects "skip this version".
        if (!manual && config.skippedUpdateVersion == info.version) return;

        auto notice = LocFormat(strings.newVersionAvailable, Utf8ToWide(info.version));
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
            body.Text(LocFormat(strings.newVersionAvailable, Utf8ToWide(version)) + L"\nv" APP_VERSION_STRING_W L" \u2192 " +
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
