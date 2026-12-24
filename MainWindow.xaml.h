#pragma once
#include "MainWindow.g.h"
#include <winrt/Microsoft.UI.Xaml.Controls.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Microsoft.UI.Windowing.h>
#include <winrt/Microsoft.UI.Dispatching.h>
#include <string>
#include <atomic>
#include <memory>
#include <vector>
#include "src/utils/youtube_downloader.h"
#include "src/utils/update_checker.h"

namespace winrt::WallpaperAnimWinUI::implementation
{
    struct MainWindow : MainWindowT<MainWindow>
    {
        MainWindow();

        void Nav_SelectionChanged(winrt::Microsoft::UI::Xaml::Controls::NavigationView const& sender, winrt::Microsoft::UI::Xaml::Controls::NavigationViewSelectionChangedEventArgs const& e);
        void BtnGoToAdd_Click(winrt::Windows::Foundation::IInspectable const& sender, winrt::Microsoft::UI::Xaml::RoutedEventArgs const& e);
        void LibraryGridView_ItemClick(winrt::Windows::Foundation::IInspectable const& sender, winrt::Microsoft::UI::Xaml::Controls::ItemClickEventArgs const& e);
        winrt::fire_and_forget BtnBrowse_Click(winrt::Windows::Foundation::IInspectable const& sender, winrt::Microsoft::UI::Xaml::RoutedEventArgs const& e);
        void BtnDownload_Click(winrt::Windows::Foundation::IInspectable const& sender, winrt::Microsoft::UI::Xaml::RoutedEventArgs const& e);
        void TglBattery_Toggled(winrt::Windows::Foundation::IInspectable const& sender, winrt::Microsoft::UI::Xaml::RoutedEventArgs const& e);
        void TglFullscreen_Toggled(winrt::Windows::Foundation::IInspectable const& sender, winrt::Microsoft::UI::Xaml::RoutedEventArgs const& e);
        void TglStartup_Toggled(winrt::Windows::Foundation::IInspectable const& sender, winrt::Microsoft::UI::Xaml::RoutedEventArgs const& e);
        void CmbLanguage_SelectionChanged(winrt::Windows::Foundation::IInspectable const& sender, winrt::Microsoft::UI::Xaml::Controls::SelectionChangedEventArgs const& e);
        void CmbFps_SelectionChanged(winrt::Windows::Foundation::IInspectable const& sender, winrt::Microsoft::UI::Xaml::Controls::SelectionChangedEventArgs const& e);
        void CmbFitMode_SelectionChanged(winrt::Windows::Foundation::IInspectable const& sender, winrt::Microsoft::UI::Xaml::Controls::SelectionChangedEventArgs const& e);
        void TglPlaylist_Toggled(winrt::Windows::Foundation::IInspectable const& sender, winrt::Microsoft::UI::Xaml::RoutedEventArgs const& e);
        void TglShuffle_Toggled(winrt::Windows::Foundation::IInspectable const& sender, winrt::Microsoft::UI::Xaml::RoutedEventArgs const& e);
        void CmbPlaylistInterval_SelectionChanged(winrt::Windows::Foundation::IInspectable const& sender, winrt::Microsoft::UI::Xaml::Controls::SelectionChangedEventArgs const& e);
        void CmbActivePlaylist_SelectionChanged(winrt::Windows::Foundation::IInspectable const& sender, winrt::Microsoft::UI::Xaml::Controls::SelectionChangedEventArgs const& e);
        winrt::fire_and_forget BtnCreatePlaylist_Click(winrt::Windows::Foundation::IInspectable const& sender, winrt::Microsoft::UI::Xaml::RoutedEventArgs const& e);
        winrt::fire_and_forget BtnDeletePlaylist_Click(winrt::Windows::Foundation::IInspectable const& sender, winrt::Microsoft::UI::Xaml::RoutedEventArgs const& e);
        void LstPlaylists_SelectionChanged(winrt::Windows::Foundation::IInspectable const& sender, winrt::Microsoft::UI::Xaml::Controls::SelectionChangedEventArgs const& e);
        void LstPlaylistItems_SelectionChanged(winrt::Windows::Foundation::IInspectable const& sender, winrt::Microsoft::UI::Xaml::Controls::SelectionChangedEventArgs const& e);
        winrt::fire_and_forget BtnAddToPlaylist_Click(winrt::Windows::Foundation::IInspectable const& sender, winrt::Microsoft::UI::Xaml::RoutedEventArgs const& e);
        void BtnRemoveFromPlaylist_Click(winrt::Windows::Foundation::IInspectable const& sender, winrt::Microsoft::UI::Xaml::RoutedEventArgs const& e);
        void BtnUpdate_Click(winrt::Windows::Foundation::IInspectable const& sender, winrt::Microsoft::UI::Xaml::RoutedEventArgs const& e);
        void BtnUpdateDetails_Click(winrt::Windows::Foundation::IInspectable const& sender, winrt::Microsoft::UI::Xaml::RoutedEventArgs const& e);
        void TglAutoUpdate_Toggled(winrt::Windows::Foundation::IInspectable const& sender, winrt::Microsoft::UI::Xaml::RoutedEventArgs const& e);
        void OnAppWindowClosing(winrt::Microsoft::UI::Windowing::AppWindow const& sender, winrt::Microsoft::UI::Windowing::AppWindowClosingEventArgs const& args);
        winrt::fire_and_forget ShowMinimizeWarningDialog();

        // Moves the "in use" mark to config.lastVideoPath. App calls it when auto-rotation
        // switches the wallpaper.
        void UpdateActiveCard();

    private:
        void NavigateTo(winrt::Microsoft::UI::Xaml::Controls::NavigationViewItem const& item);
        void SetInitialSize();
        void ApplyWallpaper(std::wstring const& path);

        void RefreshLibrary();
        winrt::Microsoft::UI::Xaml::Controls::MenuFlyout BuildCardMenu(std::wstring const& path);
        winrt::fire_and_forget ConfirmRemoveWallpaper(std::wstring path);
        void RemoveWallpaper(std::wstring const& path);
        winrt::fire_and_forget AddToNewPlaylist(std::wstring path);

        // Both resolve to "no" when the dialog could not be shown.
        winrt::Windows::Foundation::IAsyncOperation<bool> Confirm(winrt::hstring title, winrt::hstring body, winrt::hstring action);
        winrt::Windows::Foundation::IAsyncOperation<winrt::hstring> AskPlaylistName();
        void CreatePlaylist(std::wstring const& name);
        void ShowSelectedPlaylist();
        std::wstring SelectedPlaylistName();
        void SetDownloadStatus(winrt::hstring const& text);
        void RefreshPlaylistUI();
        void LoadLocalization();
        HWND GetWindowHandle();

        // Videos being downloaded one after the other. UI thread only.
        struct DownloadJob {
            std::vector<Utils::PlaylistEntry> videos;
            size_t next = 0;      // index of the video to start next
            size_t succeeded = 0;
            bool stopRequested = false;
        };
        winrt::fire_and_forget PickPlaylistVideos(Utils::LinkInfo info);
        void StartDownloads(std::vector<Utils::PlaylistEntry> videos);
        void DownloadNext();
        void AddDownloadedVideo(const std::wstring& path, const std::wstring& title);
        void EndDownloads(winrt::hstring const& status);
        std::shared_ptr<DownloadJob> m_downloadJob;

        // Updates: a check only ever reports; InstallUpdate runs solely from the dialog.
        void AutoCheckForUpdate();
        void StartUpdateCheck(bool manual);
        void OnUpdateCheckFinished(const Utils::UpdateInfo& info, bool manual);
        winrt::fire_and_forget ShowUpdateDialog();
        void InstallUpdate();
        void SetUpdateStatus(winrt::hstring const& text);
        void ShowUpdateBar(bool closable);
        void HideUpdateBar();

        std::atomic<bool> m_isUpdating{ false }; // checking or installing
        Utils::UpdateInfo m_availableUpdate;     // UI thread only
        winrt::Microsoft::UI::Dispatching::DispatcherQueueTimer m_updateTimer{ nullptr };
        std::atomic<bool> m_isDownloading{ false };
        bool m_minimizeDialogOpen{ false };
        bool m_updatingUi{ false }; // guards programmatic ComboBox/ListView updates
    };
}
namespace winrt::WallpaperAnimWinUI::factory_implementation
{
    struct MainWindow : MainWindowT<MainWindow, implementation::MainWindow>
    {
    };
}
