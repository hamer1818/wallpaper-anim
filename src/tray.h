#pragma once

#include <windows.h>
#include <shellapi.h>

namespace SystemTray {

    constexpr UINT WM_TRAYICON = WM_USER + 1;
    constexpr UINT ID_TRAY_EXIT = 1001;
    constexpr UINT ID_TRAY_PAUSE = 1002;
    constexpr UINT ID_TRAY_PLAY = 1003;
    constexpr UINT ID_TRAY_SETTINGS = 1004;

    class TrayIcon {
    public:
        TrayIcon();
        ~TrayIcon();

        bool Initialize(HWND hwnd);
        void Cleanup();

        void HandleTrayMessage(LPARAM lParam);
        void ShowContextMenu();
        // Tells the menu whether to offer "Play" or "Pause".
        void SetPaused(bool paused) { m_isPaused = paused; }
        // Balloon/toast next to the tray icon; clicking it opens the settings window.
        void ShowNotification(const char* titleUtf8, const char* textUtf8);

    private:
        HWND m_hwnd;
        NOTIFYICONDATA m_nid;
        bool m_isPaused;
    };
}
