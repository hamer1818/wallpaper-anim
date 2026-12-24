#pragma once
#include <windows.h>
#include <string>
#include "config.h"

#pragma execution_character_set("utf-8")

namespace Localization {

    inline bool IsSystemTurkish() {
        LANGID langId = GetUserDefaultUILanguage();
        // Turkish language ID primary = 0x1F
        return (PRIMARYLANGID(langId) == LANG_TURKISH);
    }

    // The language in effect: the user's choice, or the system's when none was made.
    inline const wchar_t* CurrentLanguage() {
        const std::wstring& lang = Config::ConfigManager::GetInstance().GetConfig().language;
        if (lang.empty()) return IsSystemTurkish() ? L"tr" : L"en";
        return lang == L"tr" ? L"tr" : L"en";
    }

    struct Strings {
        // Window / Header
        const char* settingsTitle;
        const char* closeBtn;

        // Welcome
        const char* welcomeTitle;
        const char* welcomeBody;
        const char* welcomeBtn;

        // Tabs
        const char* tabLibrary;
        const char* tabAddNew;
        const char* tabSettings;

        // Library
        const char* yourWallpapers;
        const char* noHistory;
        const char* remove;

        // Add New
        const char* localFile;
        const char* browsePC;
        const char* browseBtn;
        const char* youtubeVideo;
        const char* urlLabel;
        const char* fetchBtn;
        const char* fetchingMsg;
        const char* titleLabel;
        const char* qualityLabel;
        const char* downloadPlayBtn;
        const char* youtubePlaceholder;

        // Settings
        const char* performance;
        const char* maxFps;
        const char* powerSaving;
        const char* pauseFullscreen;
        const char* pauseFullscreenDesc;
        const char* pauseBattery;
        const char* pauseBatteryDesc;
        const char* runAtStartup;
        const char* runAtStartupDesc;
        const char* languageLabel;

        // About
        const char* aboutTitle;
        const char* checkUpdate;
        const char* checkingUpdate;
        const char* updateAvailable;
        const char* newVersionAvailable;
        const char* clickToDownload;
        const char* downloadBtn;
        const char* appUpToDate;
        const char* usingLatestVersion;
        
        const char* updateBtn;
        const char* downloadingUpdate;
        const char* applyingUpdate;
        const char* updateFailed;

        // Minimize Warning
        const char* minimizeWarningTitle;
        const char* minimizeWarningDesc;
        const char* doNotShowAgain;

        // Common
        const char* errorTitle;
        const char* okBtn;
        const char* close;

        // Download / progress status
        const char* downloadStarting;
        const char* fetchInfoFailed;
        const char* downloading;        // prefix; a "<pct>%" is appended
        const char* downloadComplete;
        const char* videoDownloadFailed;

        // Media playback errors
        const char* mediaLoadFailedTitle;
        const char* mediaLoadFailed;

        // Fit mode (label only; ComboBox items are set in XAML)
        const char* fitModeLabel;

        // Playlist / auto-rotation
        const char* playlistTitle;
        const char* playlistDesc;
        const char* playlistShuffle;
        const char* playlistIntervalLabel;

        // Named playlists
        const char* playlistsHeader;
        const char* activePlaylistLabel;
        const char* newPlaylistPlaceholder;
        const char* createBtn;
        const char* deleteBtn;
        const char* playlistHint;
        const char* allLibraryItem;

        // Tray menu
        const char* trayPlay;
        const char* trayPause;

        const char* updateCheckFailed;

        // Playlist download
        const char* pickVideos;
        const char* selectAll;
        const char* selectedCount;      // prefix; "<n> / <max>" is appended
        const char* cancelBtn;
        const char* stopBtn;
        const char* stoppingDownloads;
        const char* videosDownloaded;   // suffix; "<ok> / <total>" is prepended

        // Updates
        const char* updateInstallDesc;
        const char* updateInstallBtn;
        const char* updateSkipBtn;
        const char* updateLaterBtn;
        const char* updateReleaseNotes;
        const char* updateDetailsBtn;
        const char* updateTrayHint;
        const char* autoUpdateLabel;
        const char* autoUpdateDesc;
    };

    inline const Strings& Get() {
        static const Strings tr = {
            "WallpaperAnim Ayarları",
            "Kapat",

            "WallpaperAnim'e Hoş Geldiniz!",
            "Merhaba! WallpaperAnim'i yüklediğiniz için teşekkürler.\n\n"
            "İlk hareketli duvar kağıdınızı ayarlamak için:\n"
            "1. 'Duvar Kağıdı Ekle' sekmesine gidin.\n"
            "2. Bir video seçin veya YouTube linki yapıştırın.\n",
            "Anladım, başlayalım!",

            "Kütüphane",
            "Duvar Kağıdı Ekle",
            "Ayarlar",

            "Duvar Kağıtlarınız:",
            "Henüz geçmişte duvar kağıdı yok.",
            "Kaldır",

            "Yerel Dosya",
            "Bilgisayardan Seç:",
            "Gözat...",
            "YouTube Videosu",
            "URL:",
            "Getir",
            "Çözünürlükler getiriliyor... Lütfen bekleyin.",
            "Başlık:",
            "Kalite",
            "İndir ve Oynat",
            "YouTube video bağlantısını yapıştırın (ör. https://www.youtube.com/watch?...)",

            "--- PERFORMANS ---",
            "Maks. FPS:",
            "--- GÜÇ TASARRUFU ---",
            "Tam Ekranda Oynatmayı Duraklat",
            "Başka bir uygulama tam ekran olduğunda duvar kağıdını duraklatır.",
            "Pil Gücünde Oynatmayı Duraklat",
            "Cihaz pildeyken CPU/GPU tasarrufu için duvar kağıdını duraklatır.",
            "Windows Başlangıcında Çalıştır",
            "Bilgisayar açıldığında uygulamayı otomatik başlatır.",
            "Dil",

            "--- HAKKINDA ---",
            "Uygulama Güncellemesi",
            "Güncellemeler kontrol ediliyor...",
            "Güncelleme Mevcut!",
            "Yeni bir sürüm (%s) mevcut!",
            "İndirmek için aşağıdaki butona tıklayabilirsiniz.",
            "İndir",
            "Uygulama Güncel",
            "Harika! En güncel sürümü (%s) kullanıyorsunuz.",

            "Güncellemeleri Kontrol Et",
            "Güncelleme indiriliyor...",
            "Güncelleme uygulanıyor, uygulama yeniden başlatılacak...",
            "Güncelleme sırasında hata oluştu.",

            "Uygulama Küçültüldü",
            "Uygulama arka planda çalışmaya devam edecek ve sistem tepsisinden erişilebilecek.",
            "Bir daha gösterme",

            "Hata Oluştu",
            "Tamam",
            "Kapat",

            "İndirme başlatılıyor...",
            "Hata: Video bilgileri alınamadı.",
            "İndiriliyor: ",
            "İndirme tamamlandı!",
            "Hata: Video indirilemedi.",

            "Oynatılamadı",
            "Bu video oynatılamadı. Codec'i (ör. VP9/AV1) bu Windows sürümünde desteklenmiyor olabilir. Lütfen farklı bir video deneyin.",

            "Sığdırma Modu",

            "Duvar Kağıtlarını Otomatik Değiştir",
            "Kütüphanedeki duvar kağıtlarını belirli aralıklarla sırayla değiştirir.",
            "Karıştır",
            "Değiştirme Aralığı",

            "Oynatma Listeleri",
            "Aktif Liste (döngü bunu kullanır)",
            "Yeni liste adı",
            "Oluştur",
            "Sil",
            "Bir liste seçip Kütüphane'de kartların '+' düğmesiyle wallpaper ekleyin.",
            "Tüm Kütüphane",

            "Oynat",
            "Duraklat",

            "Güncellemeler kontrol edilemedi. İnternet bağlantınızı kontrol edip tekrar deneyin.",

            "İndirmek istediğiniz videoları seçin:",
            "Tümünü seç",
            "Seçilen: ",
            "İptal",
            "Durdur",
            "Bu video bitince durdurulacak...",
            " video indirildi.",

            "Güncelleme indirilip doğrulanacak, ardından uygulama yeniden başlatılacak.",
            "İndir ve Kur",
            "Bu Sürümü Atla",
            "Daha Sonra",
            "Sürüm notları",
            "Ayrıntılar",
            "Ayrıntılar için tıklayın.",
            "Yeni Sürümleri Otomatik Kontrol Et",
            "Günde bir kez GitHub'a bakar ve yeni sürüm varsa haber verir. Siz onaylamadan hiçbir şey indirilmez.",
        };

        static const Strings en = {
            "WallpaperAnim Settings",
            "Close",

            "Welcome to WallpaperAnim!",
            "Hello! Thank you for installing WallpaperAnim.\n\n"
            "To set your first animated wallpaper:\n"
            "1. Go to the 'Add New' tab.\n"
            "2. Select a video or paste a YouTube link.\n",
            "Got it, let's go!",

            "Library",
            "Add New Wallpaper",
            "Settings",

            "Your Wallpapers:",
            "No wallpapers in your history yet.",
            "Remove",

            "Local File",
            "Browse PC:",
            "Browse...",
            "YouTube Video",
            "URL:",
            "Fetch",
            "Fetching resolutions... Please wait.",
            "Title:",
            "Quality",
            "Download & Play",
            "Paste YouTube video link (e.g. https://www.youtube.com/watch?...)",

            "--- PERFORMANCE ---",
            "Max FPS:",
            "--- POWER SAVING ---",
            "Pause on Fullscreen",
            "Pauses the wallpaper when another app goes fullscreen.",
            "Pause on Battery Power",
            "Pauses the wallpaper to save CPU/GPU when on battery.",
            "Run at Windows Startup",
            "Automatically starts the app when the computer boots.",
            "Language",

            "--- ABOUT ---",
            "Application Update",
            "Checking for updates...",
            "Update Available!",
            "A new version (%s) is available!",
            "Click the button below to download.",
            "Download",
            "App is Up to Date",
            "Great! You are using the latest version (%s).",

            "Check for Updates",
            "Downloading update...",
            "Applying update, app will restart...",
            "Update failed.",

            "App Minimized",
            "The app will continue running in the background and can be accessed from the system tray.",
            "Do not show again",

            "Error",
            "OK",
            "Close",

            "Starting download...",
            "Error: Could not get video info.",
            "Downloading: ",
            "Download complete!",
            "Error: Could not download video.",

            "Playback failed",
            "This video could not be played. Its codec (e.g. VP9/AV1) may be unsupported on this Windows version. Please try a different video.",

            "Fit Mode",

            "Auto-Rotate Wallpapers",
            "Cycles through your library at a set interval.",
            "Shuffle",
            "Rotation Interval",

            "Playlists",
            "Active Playlist (rotation uses this)",
            "New playlist name",
            "Create",
            "Delete",
            "Pick a playlist, then use the '+' button on Library cards to add wallpapers.",
            "Whole Library",

            "Play",
            "Pause",

            "Could not check for updates. Check your internet connection and try again.",

            "Choose the videos to download:",
            "Select all",
            "Selected: ",
            "Cancel",
            "Stop",
            "Stopping after this video...",
            " videos downloaded.",

            "The update will be downloaded and verified, then the app will restart.",
            "Download and Install",
            "Skip This Version",
            "Later",
            "Release notes",
            "Details",
            "Click for details.",
            "Check for New Versions Automatically",
            "Looks at GitHub once a day and tells you when there is a new version. Nothing is downloaded until you confirm.",
        };

        return wcscmp(CurrentLanguage(), L"tr") == 0 ? tr : en;
    }

} // namespace Localization
