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

        // Fit mode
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

        // Library cards
        const char* libraryHint;
        const char* libraryEmptyTitle;
        const char* inUse;
        const char* fileMissing;
        const char* typeShader;
        const char* moreOptions;
        const char* applyBtn;
        const char* removeConfirmTitle;
        const char* removeConfirmFile;
        const char* removeConfirmDownload;

        // Add page
        const char* addSubtitle;
        const char* youtubeDesc;

        // Playlists page
        const char* myPlaylists;
        const char* newPlaylistBtn;
        const char* noPlaylists;
        const char* playlistEmpty;
        const char* addToPlaylist;
        const char* removeFromPlaylist;
        const char* addBtn;
        const char* pickWallpapers;
        const char* nothingToAdd;
        const char* deletePlaylistTitle;
        const char* deletePlaylistConfirm;
        const char* interval5;
        const char* interval15;
        const char* interval30;
        const char* interval60;

        // Settings page
        const char* generalSection;
        const char* fitModeDesc;
        const char* fitFill;
        const char* fitFit;
        const char* fitStretch;
        const char* fitCenter;
        const char* fpsDesc;
        const char* fpsMax;

        // About page
        const char* aboutBody;
        const char* projectPage;
        const char* updateRowTitle;
        const char* updateIdle;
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

            "Kitaplık",
            "Duvar kağıdı ekle",
            "Ayarlar",

            "Duvar Kağıtlarınız:",
            "Bilgisayarınızdan bir dosya seçin veya bir YouTube videosu indirin.",
            "Kitaplıktan kaldır",

            "Bilgisayardan seç",
            "Video, GIF veya HLSL gölgelendirici dosyası.",
            "Dosya seç",
            "YouTube'dan indir",
            "URL:",
            "Getir",
            "Çözünürlükler getiriliyor... Lütfen bekleyin.",
            "Başlık:",
            "Kalite",
            "İndir ve uygula",
            "https://www.youtube.com/watch?v=...",

            "Oynatma",
            "Azami FPS",
            "Güç tasarrufu",
            "Tam ekranda duraklat",
            "Tam ekran bir uygulama veya oyun açıkken oynatmayı durdurur.",
            "Pilde duraklat",
            "Dizüstü bilgisayar prizden çıkınca oynatmayı durdurur.",
            "Açılışta başlat",
            "Windows açıldığında WallpaperAnim'i otomatik çalıştırır.",
            "Dil",

            "Hakkında",
            "Güncellemeler",
            "Güncellemeler kontrol ediliyor...",
            "Güncelleme Mevcut!",
            "Yeni bir sürüm (%s) mevcut!",
            "İndirmek için aşağıdaki butona tıklayabilirsiniz.",
            "İndir",
            "Uygulama Güncel",
            "En güncel sürümü (%s) kullanıyorsunuz.",

            "Güncellemeleri kontrol et",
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

            "Ekrana sığdırma",

            "Otomatik değiştir",
            "Duvar kağıtlarınızı belirli aralıklarla değiştirin.",
            "Karışık sırayla",
            "Değiştirme aralığı",

            "Oynatma listeleri",
            "Kaynak",
            "Liste adı",
            "Oluştur",
            "Sil",
            "Sıradaki duvar kağıdının seçileceği yer.",
            "Tüm kitaplık",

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
            "İndir ve kur",
            "Bu sürümü atla",
            "Daha sonra",
            "Sürüm notları",
            "Ayrıntılar",
            "Ayrıntılar için tıklayın.",
            "Yeni sürümleri otomatik kontrol et",
            "Günde bir kez GitHub'a bakar ve yeni sürüm varsa haber verir. Siz onaylamadan hiçbir şey indirilmez.",

            "Uygulamak için bir duvar kağıdına tıklayın.",
            "Kitaplığınız boş",
            "Kullanımda",
            "Dosya bulunamadı",
            "Gölgelendirici",
            "Diğer seçenekler",
            "Uygula",
            "Kitaplıktan kaldırılsın mı?",
            "\"%s\" kitaplıktan kaldırılacak. Dosyanız silinmez.",
            "\"%s\" kitaplıktan kaldırılacak ve indirilen video diskten silinecek.",

            "Eklediğiniz duvar kağıdı hemen uygulanır ve kitaplığınıza kaydedilir.",
            "Video veya oynatma listesi bağlantısını yapıştırın.",

            "Listelerim",
            "Yeni liste",
            "Henüz liste yok. Duvar kağıtlarını gruplamak için bir liste oluşturun.",
            "Bu liste boş.",
            "Listeye ekle",
            "Listeden çıkar",
            "Ekle",
            "Listeye eklemek istediklerinizi seçin.",
            "Kitaplığınızda eklenecek başka duvar kağıdı yok.",
            "Listeyi sil",
            "\"%s\" listesi silinsin mi? İçindeki duvar kağıtları kitaplığınızda kalır.",
            "5 dakika",
            "15 dakika",
            "30 dakika",
            "60 dakika",

            "Genel",
            "Görüntü oranı ekranınızdan farklı olduğunda uygulanır.",
            "Doldur (kırp)",
            "Sığdır (siyah bant)",
            "Uzat (oranı boz)",
            "Ortala (gerçek boyut)",
            "Düşük değer daha az kaynak kullanır.",
            "Otomatik (ekran hızı)",

            "Windows 10/11 ve Linux için hafif hareketli duvar kağıdı motoru.",
            "Proje sayfası",
            "Yeni sürüm",
            "Yeni bir sürüm olup olmadığına bakın.",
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
            "Add wallpaper",
            "Settings",

            "Your Wallpapers:",
            "Pick a file from your computer or download a YouTube video.",
            "Remove from library",

            "From your computer",
            "A video, GIF or HLSL shader file.",
            "Choose file",
            "From YouTube",
            "URL:",
            "Fetch",
            "Fetching resolutions... Please wait.",
            "Title:",
            "Quality",
            "Download and apply",
            "https://www.youtube.com/watch?v=...",

            "Playback",
            "Max FPS",
            "Power saving",
            "Pause on fullscreen",
            "Stops playback while an app or game is fullscreen.",
            "Pause on battery",
            "Stops playback when a laptop is unplugged.",
            "Run at startup",
            "Starts WallpaperAnim automatically with Windows.",
            "Language",

            "About",
            "Updates",
            "Checking for updates...",
            "Update Available!",
            "A new version (%s) is available!",
            "Click the button below to download.",
            "Download",
            "App is Up to Date",
            "You are using the latest version (%s).",

            "Check for updates",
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

            "Fit to screen",

            "Rotate automatically",
            "Switch between your wallpapers on a timer.",
            "Shuffle order",
            "Switch every",

            "Playlists",
            "Source",
            "Playlist name",
            "Create",
            "Delete",
            "Where the next wallpaper is taken from.",
            "Whole library",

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
            "Download and install",
            "Skip this version",
            "Later",
            "Release notes",
            "Details",
            "Click for details.",
            "Check for new versions automatically",
            "Looks at GitHub once a day and tells you when there is a new version. Nothing is downloaded until you confirm.",

            "Click a wallpaper to apply it.",
            "Your library is empty",
            "In use",
            "File not found",
            "Shader",
            "More options",
            "Apply",
            "Remove from library?",
            "\"%s\" will be removed from the library. Your file is kept.",
            "\"%s\" will be removed from the library and the downloaded video deleted from disk.",

            "What you add is applied right away and saved to your library.",
            "Paste a link to a video or a playlist.",

            "My playlists",
            "New playlist",
            "No playlists yet. Create one to group your wallpapers.",
            "This playlist is empty.",
            "Add to playlist",
            "Remove from playlist",
            "Add",
            "Choose the ones to add to the playlist.",
            "There are no more wallpapers in your library to add.",
            "Delete playlist",
            "Delete the playlist \"%s\"? Its wallpapers stay in your library.",
            "5 minutes",
            "15 minutes",
            "30 minutes",
            "60 minutes",

            "General",
            "Used when the media has a different shape than your screen.",
            "Fill (crop)",
            "Fit (letterbox)",
            "Stretch (distort)",
            "Center (native size)",
            "A lower value uses fewer resources.",
            "Automatic (screen rate)",

            "Lightweight animated wallpaper engine for Windows 10/11 and Linux.",
            "Project page",
            "New version",
            "See whether a newer version is out.",
        };

        return wcscmp(CurrentLanguage(), L"tr") == 0 ? tr : en;
    }

} // namespace Localization
