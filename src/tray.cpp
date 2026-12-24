#include "tray.h"
#include "resource.h"
#include "localization.h"

namespace SystemTray {

    TrayIcon::TrayIcon() : m_hwnd(nullptr), m_isPaused(false) {
        ZeroMemory(&m_nid, sizeof(m_nid));
    }

    TrayIcon::~TrayIcon() {
        Cleanup();
    }

    bool TrayIcon::Initialize(HWND hwnd) {
        m_hwnd = hwnd;

        m_nid.cbSize = sizeof(NOTIFYICONDATA);
        m_nid.hWnd = hwnd;
        m_nid.uID = 1;
        m_nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
        m_nid.uCallbackMessage = WM_TRAYICON;
        // Use a custom icon from resources
        m_nid.hIcon = LoadIcon(GetModuleHandle(NULL), MAKEINTRESOURCE(IDI_APP_ICON));
        lstrcpy(m_nid.szTip, L"WallpaperAnim");

        return Shell_NotifyIcon(NIM_ADD, &m_nid) == TRUE;
    }

    void TrayIcon::Cleanup() {
        if (m_hwnd) {
            Shell_NotifyIcon(NIM_DELETE, &m_nid);
            m_hwnd = nullptr;
        }
    }

    void TrayIcon::HandleTrayMessage(LPARAM lParam) {
        switch (LOWORD(lParam)) {
        case WM_RBUTTONUP:
            ShowContextMenu();
            break;
        case WM_LBUTTONDBLCLK:
        case NIN_BALLOONUSERCLICK:
            SendMessage(m_hwnd, WM_COMMAND, ID_TRAY_SETTINGS, 0);
            break;
        }
    }

    std::wstring Utf8ToWide(const char* utf8Str) {
        if (!utf8Str || !*utf8Str) return L"";
        int size_needed = MultiByteToWideChar(CP_UTF8, 0, utf8Str, -1, NULL, 0);
        std::wstring wstrTo(size_needed, 0);
        MultiByteToWideChar(CP_UTF8, 0, utf8Str, -1, &wstrTo[0], size_needed);
        wstrTo.pop_back(); // remove null terminator
        return wstrTo;
    }

    void TrayIcon::ShowNotification(const char* titleUtf8, const char* textUtf8) {
        if (!m_hwnd) return;
        NOTIFYICONDATA nid = m_nid; // same icon, but only the balloon fields are applied
        nid.uFlags = NIF_INFO;
        nid.dwInfoFlags = NIIF_INFO;
        wcsncpy_s(nid.szInfoTitle, Utf8ToWide(titleUtf8).c_str(), _TRUNCATE);
        wcsncpy_s(nid.szInfo, Utf8ToWide(textUtf8).c_str(), _TRUNCATE);
        Shell_NotifyIcon(NIM_MODIFY, &nid);
    }

    void TrayIcon::ShowContextMenu() {
        POINT pt;
        GetCursorPos(&pt);

        auto& strings = Localization::Get();

        HMENU hMenu = CreatePopupMenu();
        
        // Play/Pause
        if (m_isPaused) {
            AppendMenuW(hMenu, MF_STRING, ID_TRAY_PLAY, Utf8ToWide(strings.trayPlay).c_str());
        } else {
            AppendMenuW(hMenu, MF_STRING, ID_TRAY_PAUSE, Utf8ToWide(strings.trayPause).c_str());
        }
        AppendMenuW(hMenu, MF_SEPARATOR, 0, nullptr);
        
        // Show UI
        std::wstring showUiText = Utf8ToWide(strings.settingsTitle);
        AppendMenuW(hMenu, MF_STRING, ID_TRAY_SETTINGS, showUiText.c_str());
        
        AppendMenuW(hMenu, MF_SEPARATOR, 0, nullptr);
        
        // Exit
        std::wstring exitText = Utf8ToWide(strings.close);
        AppendMenuW(hMenu, MF_STRING, ID_TRAY_EXIT, exitText.c_str());

        // Required to prevent the menu from staying open if clicking elsewhere
        SetForegroundWindow(m_hwnd);

        UINT clicked = TrackPopupMenu(hMenu, TPM_RETURNCMD | TPM_NONOTIFY, pt.x, pt.y, 0, m_hwnd, nullptr);
        
        SendMessage(m_hwnd, WM_COMMAND, clicked, 0);

        DestroyMenu(hMenu);
    }
}
