#pragma once

#include <cstdlib>
#include <string>

#include "config.h"

// UI strings for the Linux build. Mirrors the Windows src/localization.h idea but
// uses C++20 designated initializers, so adding a key cannot silently shift the
// other strings out of position the way the positional Windows lists can.
namespace Localization {

    struct Strings {
        // Window / tray
        const char* appName;
        const char* tabLibrary;
        const char* tabAddNew;
        const char* tabPlaylists;
        const char* tabSettings;
        const char* tabAbout;
        const char* librarySubtitle;
        const char* emptyTitle;

        // Library
        const char* noHistory;
        const char* inUse;
        const char* fileMissing;
        const char* typeShader;
        const char* applyBtn;
        const char* remove;
        const char* removeConfirmTitle;
        const char* removeConfirmBody;
        const char* removeConfirmMany;
        const char* removeConfirmFiles;
        const char* addSubtitle;

        // Add new
        const char* localFile;
        const char* localFileDesc;
        const char* browseBtn;
        const char* fileDialogTitle;
        const char* fileDialogFilter;
        const char* youtubeVideo;
        const char* youtubeDesc;
        const char* urlLabel;
        const char* youtubePlaceholder;
        const char* downloadPlayBtn;
        const char* downloadStarting;
        const char* downloading;
        const char* downloadComplete;
        const char* videoDownloadFailed;
        const char* ytDlpMissing;

        // Settings - playback
        const char* performance;
        const char* maxFps;
        const char* maxFpsDesc;
        const char* fpsAuto;
        const char* fitModeLabel;
        const char* fitModeDesc;
        const char* fitFill;
        const char* fitFitLetterbox;
        const char* fitStretch;
        const char* fitCenter;
        const char* hwdecLabel;
        const char* hwdecDesc;

        // Settings - power
        const char* powerSaving;
        const char* pauseFullscreen;
        const char* pauseFullscreenDesc;
        const char* pauseBattery;
        const char* pauseBatteryDesc;
        const char* pauseHidden;
        const char* pauseHiddenDesc;

        // Settings - system
        const char* systemGroup;
        const char* runAtStartup;
        const char* runAtStartupDesc;
        const char* languageLabel;
        const char* langAuto;
        const char* langTurkish;
        const char* langEnglish;
        const char* restartHint;

        // Settings - Linux display backend
        const char* displayGroup;
        const char* backendLabel;
        const char* backendAuto;
        const char* backendPlasma;
        const char* backendLayerShell;
        const char* backendPlasmaDesc;
        const char* backendLayerDesc;
        const char* layerLabel;
        const char* layerBackground;
        const char* layerBottom;
        const char* layerHint;
        const char* plasmaRowTitle;
        const char* plasmaActivateBtn;
        const char* plasmaRestoreBtn;
        const char* plasmaActive;
        const char* plasmaInactive;
        const char* plasmaInstallFailed;
        const char* plasmaNotRunning;

        // Playlists
        const char* playlistTitle;
        const char* playlistDesc;
        const char* playlistShuffle;
        const char* playlistIntervalLabel;
        const char* minutesSuffix;
        const char* playlistsHeader;
        const char* activePlaylistLabel;
        const char* newPlaylistPlaceholder;
        const char* newPlaylistBtn;
        const char* createBtn;
        const char* deleteBtn;
        const char* deletePlaylistBtn;
        const char* deletePlaylistConfirm;
        const char* noPlaylists;
        const char* playlistEmpty;
        const char* addWallpapersBtn;
        const char* pickWallpapers;
        const char* nothingToAdd;
        const char* addBtn;
        const char* playlistHint;
        const char* allLibraryItem;
        const char* addSelectedBtn;
        const char* removeSelectedBtn;

        // Tray
        const char* trayPause;
        const char* trayResume;
        const char* trayNext;
        const char* traySettings;
        const char* trayQuit;
        const char* trayTooltip;

        // About
        const char* aboutBody;
        const char* projectPage;
        const char* configFile;
        const char* openFolderBtn;

        // Updates
        const char* updateGroup;
        const char* updateRowTitle;
        const char* updateIdle;
        const char* updateProgressTitle;
        const char* updateCheckBtn;
        const char* updateChecking;
        const char* updateNone;
        const char* updateCheckFailed;
        const char* updateAvailable;
        const char* updatePrompt;
        const char* updatePromptInstall;
        const char* updatePromptManual;
        const char* updateReleaseNotes;
        const char* updateInstallBtn;
        const char* updateOpenPageBtn;
        const char* updateSkipBtn;
        const char* updateLaterBtn;
        const char* updateDownloading;
        const char* updateInstalling;
        const char* updateFailed;
        const char* updateCancelled;
        const char* updateNotAuthorized;
        const char* updateChecksumMismatch;
        const char* updateSystemOutdated;
        const char* updateAuto;
        const char* updateAutoDesc;
        const char* updateTrayBody;

        // Common / errors
        const char* errorTitle;
        const char* okBtn;
        const char* cancelBtn;
        const char* closeBtn;
        const char* mediaLoadFailedTitle;
        const char* mediaLoadFailed;
        const char* hlslUnsupported;
        const char* minimizeWarningTitle;
        const char* minimizeWarningDesc;
        const char* doNotShowAgain;
        const char* alreadyRunning;
    };

    inline bool IsSystemTurkish() {
        for (const char* var : {"LC_ALL", "LC_MESSAGES", "LANG"}) {
            const char* v = std::getenv(var);
            if (v && *v) {
                const std::string value(v);
                return value.rfind("tr", 0) == 0;
            }
        }
        return false;
    }

    inline const Strings& Get() {
        static const Strings tr = {
            .appName = "WallpaperAnim",
            .tabLibrary = "Kitaplık",
            .tabAddNew = "Duvar kağıdı ekle",
            .tabPlaylists = "Oynatma listeleri",
            .tabSettings = "Ayarlar",
            .tabAbout = "Hakkında",
            .librarySubtitle = "Uygulamak için bir duvar kağıdına tıklayın.",
            .emptyTitle = "Kitaplığınız boş",

            .noHistory = "Bilgisayarınızdan bir dosya seçin veya bir YouTube videosu indirin.",
            .inUse = "Kullanımda",
            .fileMissing = "Dosya bulunamadı",
            .typeShader = "Gölgelendirici",
            .applyBtn = "Uygula",
            .remove = "Kitaplıktan kaldır",
            .removeConfirmTitle = "Kaldırılsın mı?",
            .removeConfirmBody = "Bu duvar kağıdı kitaplıktan kaldırılsın mı?",
            .removeConfirmMany = "%1 duvar kağıdı kitaplıktan kaldırılsın mı?",
            .removeConfirmFiles = "Kendi dosyalarınız silinmez. Uygulamanın indirdiği videolar diskten de silinir.",
            .addSubtitle = "Eklediğiniz duvar kağıdı hemen uygulanır ve kitaplığınıza kaydedilir.",

            .localFile = "Bilgisayardan seç",
            .localFileDesc = "Video, GIF veya GLSL gölgelendirici dosyası.",
            .browseBtn = "Dosya seç",
            .fileDialogTitle = "Duvar kağıdı seç",
            .fileDialogFilter = "Desteklenen dosyalar (*.mp4 *.mkv *.webm *.mov *.avi *.gif *.glsl *.frag);;Tüm dosyalar (*)",
            .youtubeVideo = "YouTube'dan indir",
            .youtubeDesc = "Video bağlantısını yapıştırın.",
            .urlLabel = "Bağlantı",
            .youtubePlaceholder = "https://www.youtube.com/watch?v=...",
            .downloadPlayBtn = "İndir ve uygula",
            .downloadStarting = "İndirme başlatılıyor...",
            .downloading = "İndiriliyor",
            .downloadComplete = "İndirme tamamlandı",
            .videoDownloadFailed = "Video indirilemedi",
            .ytDlpMissing = "yt-dlp bulunamadı. Kurmak için: sudo pacman -S yt-dlp",

            .performance = "Oynatma",
            .maxFps = "Azami FPS",
            .maxFpsDesc = "Düşük değer daha az kaynak kullanır.",
            .fpsAuto = "Otomatik (kaynak hızı)",
            .fitModeLabel = "Ekrana sığdırma",
            .fitModeDesc = "Görüntü oranı ekranınızdan farklı olduğunda uygulanır.",
            .fitFill = "Doldur (kırp)",
            .fitFitLetterbox = "Sığdır (siyah bant)",
            .fitStretch = "Uzat (oranı boz)",
            .fitCenter = "Ortala (gerçek boyut)",
            .hwdecLabel = "Donanım hızlandırmalı çözme",
            .hwdecDesc = "GPU ile video çözme (NVDEC/VAAPI). Sorun yaşarsanız kapatın.",

            .powerSaving = "Güç tasarrufu",
            .pauseFullscreen = "Ekran açık tutulurken duraklat",
            .pauseFullscreenDesc = "Video oynatıcı, tarayıcı veya uzak masaüstü gibi uygulamalar ekranı açık tutarken duraklatır.",
            .pauseBattery = "Pilde duraklat",
            .pauseBatteryDesc = "Dizüstü bilgisayar prizden çıkınca oynatmayı durdurur.",
            .pauseHidden = "Görünmezken duraklat",
            .pauseHiddenDesc = "Duvar kağıdı tamamen pencerelerle kaplıyken çözme işini durdurur.",

            .systemGroup = "Genel",
            .runAtStartup = "Açılışta başlat",
            .runAtStartupDesc = "Oturum açıldığında WallpaperAnim'i otomatik çalıştırır.",
            .languageLabel = "Dil",
            .langAuto = "Otomatik",
            .langTurkish = "Türkçe",
            .langEnglish = "English",
            .restartHint = "Değişiklik uygulamayı yeniden başlattığınızda etkinleşir.",

            .displayGroup = "Gelişmiş",
            .backendLabel = "Görüntüleme yöntemi",
            .backendAuto = "Otomatik",
            .backendPlasma = "Plasma eklentisi",
            .backendLayerShell = "Wayland katmanı",
            .backendPlasmaDesc = "Masaüstü simgelerinin arkasına çizer. KDE Plasma içindir.",
            .backendLayerDesc = "Hyprland, Sway ve benzeri masaüstleri içindir.",
            .layerLabel = "Katman",
            .layerBackground = "Arka plan",
            .layerBottom = "Masaüstünün üstü",
            .layerHint = "Plasma'da arka plan görünmez, diğer seçenek ise simgeleri kapatır. Plasma eklentisi önerilir.",
            .plasmaRowTitle = "Plasma duvar kağıdı",
            .plasmaActivateBtn = "Etkinleştir",
            .plasmaRestoreBtn = "Eski haline döndür",
            .plasmaActive = "WallpaperAnim, masaüstü duvar kağıdınız olarak çalışıyor.",
            .plasmaInactive = "Plasma şu anda kendi duvar kağıdını gösteriyor.",
            .plasmaInstallFailed = "Plasma eklentisi kurulamadı.",
            .plasmaNotRunning = "Yalnızca KDE Plasma oturumunda kullanılabilir.",

            .playlistTitle = "Otomatik değiştir",
            .playlistDesc = "Duvar kağıtlarınızı belirli aralıklarla değiştirin.",
            .playlistShuffle = "Karışık sırayla",
            .playlistIntervalLabel = "Değiştirme aralığı",
            .minutesSuffix = " dk",
            .playlistsHeader = "Listelerim",
            .activePlaylistLabel = "Kaynak",
            .newPlaylistPlaceholder = "Liste adı",
            .newPlaylistBtn = "Yeni liste",
            .createBtn = "Oluştur",
            .deleteBtn = "Sil",
            .deletePlaylistBtn = "Listeyi sil",
            .deletePlaylistConfirm = "\"%1\" listesi silinsin mi? İçindeki duvar kağıtları kitaplığınızda kalır.",
            .noPlaylists = "Henüz liste yok. Duvar kağıtlarını gruplamak için bir liste oluşturun.",
            .playlistEmpty = "Bu liste boş.",
            .addWallpapersBtn = "Duvar kağıdı ekle",
            .pickWallpapers = "Listeye eklemek istediklerinizi seçin.",
            .nothingToAdd = "Kitaplığınızda eklenecek başka duvar kağıdı yok.",
            .addBtn = "Ekle",
            .playlistHint = "Sıradaki duvar kağıdının seçileceği yer.",
            .allLibraryItem = "Tüm kitaplık",
            .addSelectedBtn = "Listeye ekle",
            .removeSelectedBtn = "Listeden çıkar",

            .trayPause = "Duraklat",
            .trayResume = "Devam ettir",
            .trayNext = "Sonraki duvar kağıdı",
            .traySettings = "Ayarlar",
            .trayQuit = "Çıkış",
            .trayTooltip = "WallpaperAnim - hareketli duvar kağıdı",

            .aboutBody = "Windows 10/11 ve Linux için hafif hareketli duvar kağıdı motoru.",
            .projectPage = "Proje sayfası",
            .configFile = "Ayar dosyası",
            .openFolderBtn = "Klasörü aç",

            .updateGroup = "Güncellemeler",
            .updateRowTitle = "Yeni sürüm",
            .updateIdle = "Yeni bir sürüm olup olmadığına bakın.",
            .updateProgressTitle = "İlerleme",
            .updateCheckBtn = "Güncellemeleri kontrol et",
            .updateChecking = "Güncellemeler kontrol ediliyor...",
            .updateNone = "En güncel sürümü kullanıyorsunuz.",
            .updateCheckFailed = "Güncellemeler kontrol edilemedi: %1",
            .updateAvailable = "Yeni sürüm mevcut: %1",
            .updatePrompt = "WallpaperAnim %1 yayınlandı. Kurulu sürüm: %2.",
            .updatePromptInstall = "Paket indirilip doğrulanacak, kurulum için parolanız istenecek ve uygulama yeniden başlatılacak.",
            .updatePromptManual = "Bu kopya uygulama içinden güncellenemiyor (pacman paketi olarak kurulmamış). Yeni sürümü yayın sayfasından alabilirsiniz.",
            .updateReleaseNotes = "Sürüm notları",
            .updateInstallBtn = "İndir ve kur",
            .updateOpenPageBtn = "Yayın sayfasını aç",
            .updateSkipBtn = "Bu sürümü atla",
            .updateLaterBtn = "Daha sonra",
            .updateDownloading = "Güncelleme indiriliyor...",
            .updateInstalling = "Kuruluyor... Parola istenirse onaylayın.",
            .updateFailed = "Güncelleme kurulamadı",
            .updateCancelled = "Kurulum iptal edildi.",
            .updateNotAuthorized = "Yönetici yetkisi alınamadı. Oturumunuzda bir polkit kimlik doğrulama aracısı çalıştığından emin olun.",
            .updateChecksumMismatch = "İndirilen paket doğrulanamadı (SHA-256 uyuşmuyor); kurulmadı.",
            .updateSystemOutdated = "Sistemdeki bazı kütüphaneler bu paketin gerektirdiğinden eski, uygulama açılmayabilirdi. Önce sistemi güncelleyin (sudo pacman -Syu), sonra tekrar deneyin.\n\n%1",
            .updateAuto = "Yeni sürümleri otomatik kontrol et",
            .updateAutoDesc = "Günde bir kez GitHub'a bakar ve yeni sürüm varsa haber verir. Siz onaylamadan hiçbir şey indirilmez.",
            .updateTrayBody = "Ayrıntılar için tıklayın.",

            .errorTitle = "Hata",
            .okBtn = "Tamam",
            .cancelBtn = "İptal",
            .closeBtn = "Kapat",
            .mediaLoadFailedTitle = "Duvar kağıdı yüklenemedi",
            .mediaLoadFailed = "Dosya açılamadı veya biçimi desteklenmiyor.",
            .hlslUnsupported = "HLSL gölgelendiricileri yalnızca Windows sürümünde çalışır. Linux'ta .glsl/.frag dosyası kullanın.",
            .minimizeWarningTitle = "Arka planda çalışıyor",
            .minimizeWarningDesc = "WallpaperAnim sistem tepsisinde çalışmaya devam ediyor.",
            .doNotShowAgain = "Bir daha gösterme",
            .alreadyRunning = "WallpaperAnim zaten çalışıyor.",
        };

        static const Strings en = {
            .appName = "WallpaperAnim",
            .tabLibrary = "Library",
            .tabAddNew = "Add wallpaper",
            .tabPlaylists = "Playlists",
            .tabSettings = "Settings",
            .tabAbout = "About",
            .librarySubtitle = "Click a wallpaper to apply it.",
            .emptyTitle = "Your library is empty",

            .noHistory = "Pick a file from your computer or download a YouTube video.",
            .inUse = "In use",
            .fileMissing = "File not found",
            .typeShader = "Shader",
            .applyBtn = "Apply",
            .remove = "Remove from library",
            .removeConfirmTitle = "Remove?",
            .removeConfirmBody = "Remove this wallpaper from the library?",
            .removeConfirmMany = "Remove %1 wallpapers from the library?",
            .removeConfirmFiles = "Your own files are kept. Videos the app downloaded are deleted from disk as well.",
            .addSubtitle = "What you add is applied right away and saved to your library.",

            .localFile = "From your computer",
            .localFileDesc = "A video, GIF or GLSL shader file.",
            .browseBtn = "Choose file",
            .fileDialogTitle = "Choose a wallpaper",
            .fileDialogFilter = "Supported files (*.mp4 *.mkv *.webm *.mov *.avi *.gif *.glsl *.frag);;All files (*)",
            .youtubeVideo = "From YouTube",
            .youtubeDesc = "Paste a video link.",
            .urlLabel = "Link",
            .youtubePlaceholder = "https://www.youtube.com/watch?v=...",
            .downloadPlayBtn = "Download and apply",
            .downloadStarting = "Starting download...",
            .downloading = "Downloading",
            .downloadComplete = "Download complete",
            .videoDownloadFailed = "Video download failed",
            .ytDlpMissing = "yt-dlp was not found. Install it with: sudo pacman -S yt-dlp",

            .performance = "Playback",
            .maxFps = "Max FPS",
            .maxFpsDesc = "A lower value uses fewer resources.",
            .fpsAuto = "Automatic (source rate)",
            .fitModeLabel = "Fit to screen",
            .fitModeDesc = "Used when the media has a different shape than your screen.",
            .fitFill = "Fill (crop)",
            .fitFitLetterbox = "Fit (letterbox)",
            .fitStretch = "Stretch (distort)",
            .fitCenter = "Center (native size)",
            .hwdecLabel = "Hardware decoding",
            .hwdecDesc = "Decode video on the GPU (NVDEC/VAAPI). Turn off if you hit problems.",

            .powerSaving = "Power saving",
            .pauseFullscreen = "Pause while the screen is kept awake",
            .pauseFullscreenDesc = "Pauses while an app such as a video player, browser or remote desktop keeps the screen awake.",
            .pauseBattery = "Pause on battery",
            .pauseBatteryDesc = "Stops playback when a laptop is unplugged.",
            .pauseHidden = "Pause while hidden",
            .pauseHiddenDesc = "Stops decoding while the wallpaper is fully covered by windows.",

            .systemGroup = "General",
            .runAtStartup = "Run at startup",
            .runAtStartupDesc = "Starts WallpaperAnim automatically when you log in.",
            .languageLabel = "Language",
            .langAuto = "Automatic",
            .langTurkish = "Türkçe",
            .langEnglish = "English",
            .restartHint = "Takes effect after you restart the app.",

            .displayGroup = "Advanced",
            .backendLabel = "Display method",
            .backendAuto = "Automatic",
            .backendPlasma = "Plasma plugin",
            .backendLayerShell = "Wayland layer",
            .backendPlasmaDesc = "Draws behind the desktop icons. For KDE Plasma.",
            .backendLayerDesc = "For Hyprland, Sway and similar desktops.",
            .layerLabel = "Layer",
            .layerBackground = "Background",
            .layerBottom = "Above the desktop",
            .layerHint = "On Plasma the background is invisible and the other choice covers the icons. The Plasma plugin is recommended.",
            .plasmaRowTitle = "Plasma wallpaper",
            .plasmaActivateBtn = "Activate",
            .plasmaRestoreBtn = "Restore original",
            .plasmaActive = "WallpaperAnim is running as your desktop wallpaper.",
            .plasmaInactive = "Plasma is showing its own wallpaper right now.",
            .plasmaInstallFailed = "Could not install the Plasma plugin.",
            .plasmaNotRunning = "Only available in a KDE Plasma session.",

            .playlistTitle = "Rotate automatically",
            .playlistDesc = "Switch between your wallpapers on a timer.",
            .playlistShuffle = "Shuffle order",
            .playlistIntervalLabel = "Switch every",
            .minutesSuffix = " min",
            .playlistsHeader = "My playlists",
            .activePlaylistLabel = "Source",
            .newPlaylistPlaceholder = "Playlist name",
            .newPlaylistBtn = "New playlist",
            .createBtn = "Create",
            .deleteBtn = "Delete",
            .deletePlaylistBtn = "Delete playlist",
            .deletePlaylistConfirm = "Delete the playlist \"%1\"? Its wallpapers stay in your library.",
            .noPlaylists = "No playlists yet. Create one to group your wallpapers.",
            .playlistEmpty = "This playlist is empty.",
            .addWallpapersBtn = "Add wallpapers",
            .pickWallpapers = "Choose the ones to add to the playlist.",
            .nothingToAdd = "There are no more wallpapers in your library to add.",
            .addBtn = "Add",
            .playlistHint = "Where the next wallpaper is taken from.",
            .allLibraryItem = "Whole library",
            .addSelectedBtn = "Add to playlist",
            .removeSelectedBtn = "Remove from playlist",

            .trayPause = "Pause",
            .trayResume = "Resume",
            .trayNext = "Next wallpaper",
            .traySettings = "Settings",
            .trayQuit = "Quit",
            .trayTooltip = "WallpaperAnim - animated wallpaper",

            .aboutBody = "Lightweight animated wallpaper engine for Windows 10/11 and Linux.",
            .projectPage = "Project page",
            .configFile = "Settings file",
            .openFolderBtn = "Open folder",

            .updateGroup = "Updates",
            .updateRowTitle = "New version",
            .updateIdle = "See whether a newer version is out.",
            .updateProgressTitle = "Progress",
            .updateCheckBtn = "Check for updates",
            .updateChecking = "Checking for updates...",
            .updateNone = "You are using the latest version.",
            .updateCheckFailed = "Could not check for updates: %1",
            .updateAvailable = "New version available: %1",
            .updatePrompt = "WallpaperAnim %1 is out. Installed version: %2.",
            .updatePromptInstall = "The package will be downloaded and verified, you will be asked for your password to install it, and the app will restart.",
            .updatePromptManual = "This copy cannot be updated from inside the app (it was not installed as a pacman package). You can get the new version from the release page.",
            .updateReleaseNotes = "Release notes",
            .updateInstallBtn = "Download and install",
            .updateOpenPageBtn = "Open release page",
            .updateSkipBtn = "Skip this version",
            .updateLaterBtn = "Later",
            .updateDownloading = "Downloading update...",
            .updateInstalling = "Installing... Confirm the password prompt if one appears.",
            .updateFailed = "The update was not installed",
            .updateCancelled = "Installation was cancelled.",
            .updateNotAuthorized = "Could not get administrator rights. Make sure a polkit authentication agent is running in your session.",
            .updateChecksumMismatch = "The downloaded package failed verification (SHA-256 mismatch); it was not installed.",
            .updateSystemOutdated = "Some libraries on this system are older than this package needs, so the app might not have started. Update the system first (sudo pacman -Syu), then try again.\n\n%1",
            .updateAuto = "Check for new versions automatically",
            .updateAutoDesc = "Looks at GitHub once a day and tells you when there is a new version. Nothing is downloaded until you confirm.",
            .updateTrayBody = "Click for details.",

            .errorTitle = "Error",
            .okBtn = "OK",
            .cancelBtn = "Cancel",
            .closeBtn = "Close",
            .mediaLoadFailedTitle = "Could not load wallpaper",
            .mediaLoadFailed = "The file could not be opened or its format is unsupported.",
            .hlslUnsupported = "HLSL shaders only run on the Windows build. Use a .glsl/.frag file on Linux.",
            .minimizeWarningTitle = "Still running",
            .minimizeWarningDesc = "WallpaperAnim keeps running in the system tray.",
            .doNotShowAgain = "Don't show again",
            .alreadyRunning = "WallpaperAnim is already running.",
        };

        const std::string& lang = Config::ConfigManager::GetInstance().GetConfig().language;
        if (lang == "tr") return tr;
        if (lang == "en") return en;
        return IsSystemTurkish() ? tr : en;
    }
}
