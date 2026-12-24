#include "pch.h"
#include "App.xaml.h"
#include <windows.h>
#include <winrt/Microsoft.UI.Xaml.h>
#include <winrt/Microsoft.UI.Dispatching.h>
#include <Microsoft.UI.Xaml.Window.h>

using namespace winrt;
using namespace winrt;
using namespace winrt::Microsoft::UI::Xaml;
using namespace winrt::Microsoft::UI::Dispatching;

#include <fstream>
#include <MddBootstrap.h>
#include <WindowsAppSDK-VersionInfo.h>
#include "src/tray.h"

void Log(const char* msg) {
#ifdef _DEBUG
    std::ofstream ofs("debug.log", std::ios::app);
    ofs << msg << std::endl;
#else
    (void)msg;
#endif
}

// Asks the copy that is already running to open its settings window. Its wallpaper window
// is a child of the desktop (WorkerW/Progman), so FindWindow alone would not see it.
static void ShowRunningInstance()
{
    HWND target = nullptr;
    // The other copy may still be starting up.
    for (int i = 0; i < 20 && !target; ++i) {
        if (i > 0) Sleep(100);
        EnumWindows([](HWND top, LPARAM out) -> BOOL {
            HWND child = FindWindowExW(top, nullptr, L"WallpaperAnimClassWinUI", nullptr);
            if (child) *reinterpret_cast<HWND*>(out) = child;
            return child == nullptr;
        }, reinterpret_cast<LPARAM>(&target));
    }
    if (target) {
        AllowSetForegroundWindow(ASFW_ANY);
        PostMessageW(target, WM_COMMAND, SystemTray::ID_TRAY_SETTINGS, 0);
    }
}

int __stdcall wWinMain(HINSTANCE, HINSTANCE, PWSTR, int)
{
    Log("Entering wWinMain");

    // One instance per session: a second one would decode the wallpaper twice, add another
    // tray icon and overwrite the first one's config. The handle lives as long as we do.
    HANDLE instanceMutex = CreateMutexW(nullptr, FALSE, L"Local\\WallpaperAnimWinUI.SingleInstance");
    if (instanceMutex && GetLastError() == ERROR_ALREADY_EXISTS) {
        ShowRunningInstance();
        return 0;
    }

    init_apartment(apartment_type::single_threaded);
    Log("Apartment initialized");

    try {
        Log("Calling Application::Start");
        ::winrt::Microsoft::UI::Xaml::Application::Start(
            [](auto&&)
            {
                Log("Inside Application::Start lambda");
                ::winrt::make<::winrt::WallpaperAnimWinUI::implementation::App>();
                Log("App created");
            });
        Log("Application::Start returned");
    } catch (winrt::hresult_error const&) {
        Log("Exception caught");
    } catch (...) {
        Log("Unknown exception");
    }

    Log("Exiting wWinMain");
    return 0;
}
