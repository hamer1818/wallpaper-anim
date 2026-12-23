#include "update_checker.h"
#include "../version.h"
#include <windows.h>
#include <winhttp.h>
#include <bcrypt.h>
#include <thread>
#include <nlohmann/json.hpp>
#include <shlobj.h>
#include <shlwapi.h>
#include <fstream>
#include <vector>
#include <algorithm>
#include <cctype>

#pragma comment(lib, "winhttp.lib")
#pragma comment(lib, "shlwapi.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "bcrypt.lib")

using json = nlohmann::json;

namespace Utils {

    // --------------------------------------------------------------------------
    // SHA-256 verification (CNG / BCrypt)
    // --------------------------------------------------------------------------

    static bool ComputeFileSha256(const std::wstring& path, std::string& outHex) {
        outHex.clear();

        std::ifstream file(path, std::ios::binary);
        if (!file.is_open()) return false;

        BCRYPT_ALG_HANDLE hAlg = nullptr;
        if (BCryptOpenAlgorithmProvider(&hAlg, BCRYPT_SHA256_ALGORITHM, nullptr, 0) != 0)
            return false;

        DWORD hashLen = 0, cbData = 0;
        BCryptGetProperty(hAlg, BCRYPT_HASH_LENGTH, (PUCHAR)&hashLen, sizeof(hashLen), &cbData, 0);

        BCRYPT_HASH_HANDLE hHash = nullptr;
        bool ok = (BCryptCreateHash(hAlg, &hHash, nullptr, 0, nullptr, 0, 0) == 0);

        if (ok) {
            char buffer[65536];
            while (file) {
                file.read(buffer, sizeof(buffer));
                std::streamsize read = file.gcount();
                if (read > 0) {
                    if (BCryptHashData(hHash, (PUCHAR)buffer, (ULONG)read, 0) != 0) { ok = false; break; }
                }
            }
        }

        if (ok) {
            std::vector<UCHAR> hash(hashLen);
            ok = (BCryptFinishHash(hHash, hash.data(), hashLen, 0) == 0);
            if (ok) {
                static const char* hex = "0123456789abcdef";
                outHex.reserve(hashLen * 2);
                for (UCHAR b : hash) {
                    outHex.push_back(hex[b >> 4]);
                    outHex.push_back(hex[b & 0xF]);
                }
            }
        }

        if (hHash) BCryptDestroyHash(hHash);
        BCryptCloseAlgorithmProvider(hAlg, 0);
        return ok;
    }

    // Normalizes a digest string ("sha256:ABCD..." or "ABCD...") to lowercase hex.
    static std::string NormalizeDigest(const std::string& digest) {
        std::string d = digest;
        auto colon = d.find(':');
        if (colon != std::string::npos) d = d.substr(colon + 1);
        for (auto& c : d) c = (char)std::tolower((unsigned char)c);
        return d;
    }

    // --------------------------------------------------------------------------
    // HTTP helpers
    // --------------------------------------------------------------------------

    struct ParsedUrl {
        std::wstring host;
        std::wstring path;
        INTERNET_PORT port;
        bool isHttps;
    };

    static bool ParseUrl(const std::string& url, ParsedUrl& out) {
        std::wstring wurl(url.begin(), url.end());
        URL_COMPONENTS uc = {};
        uc.dwStructSize = sizeof(uc);
        wchar_t hostBuf[256] = {};
        wchar_t pathBuf[2048] = {};
        uc.lpszHostName = hostBuf;
        uc.dwHostNameLength = _countof(hostBuf);
        uc.lpszUrlPath = pathBuf;
        uc.dwUrlPathLength = _countof(pathBuf);

        if (!WinHttpCrackUrl(wurl.c_str(), (DWORD)wurl.size(), 0, &uc))
            return false;

        out.host = hostBuf;
        out.path = pathBuf;
        out.port = uc.nPort;
        out.isHttps = (uc.nScheme == INTERNET_SCHEME_HTTPS);
        return true;
    }

    static std::string PerformHttpRequest(const std::wstring& url) {
        std::string responseData;
        HINTERNET hSession = WinHttpOpen(L"WallpaperAnim Update Checker/1.0",
                                         WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
                                         WINHTTP_NO_PROXY_NAME,
                                         WINHTTP_NO_PROXY_BYPASS, 0);
        if (!hSession) return "";

        HINTERNET hConnect = WinHttpConnect(hSession, L"api.github.com", INTERNET_DEFAULT_HTTPS_PORT, 0);
        if (hConnect) {
            HINTERNET hRequest = WinHttpOpenRequest(hConnect, L"GET", L"/repos/hamer1818/wallpaper-anim/releases/latest",
                                                    NULL, WINHTTP_NO_REFERER,
                                                    WINHTTP_DEFAULT_ACCEPT_TYPES,
                                                    WINHTTP_FLAG_SECURE);
            if (hRequest) {
                // GitHub API requires a User-Agent
                WinHttpAddRequestHeaders(hRequest, L"User-Agent: WallpaperAnim\r\n", -1, WINHTTP_ADDREQ_FLAG_ADD);

                if (WinHttpSendRequest(hRequest, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0)) {
                    if (WinHttpReceiveResponse(hRequest, NULL)) {
                        DWORD dwSize = 0;
                        DWORD dwDownloaded = 0;
                        do {
                            dwSize = 0;
                            if (!WinHttpQueryDataAvailable(hRequest, &dwSize)) {
                                break;
                            }
                            if (dwSize == 0) break;
                            
                            char* pszOutBuffer = new char[dwSize + 1];
                            if (WinHttpReadData(hRequest, (LPVOID)pszOutBuffer, dwSize, &dwDownloaded)) {
                                pszOutBuffer[dwDownloaded] = '\0';
                                responseData += pszOutBuffer;
                            }
                            delete[] pszOutBuffer;
                        } while (dwSize > 0);
                    }
                }
                WinHttpCloseHandle(hRequest);
            }
            WinHttpCloseHandle(hConnect);
        }
        WinHttpCloseHandle(hSession);
        return responseData;
    }

    // Helper to parse version string "v1.2.3" or "1.2.3" into major, minor, patch
    static bool ParseVersion(const std::string& verStr, int& major, int& minor, int& patch) {
        const char* p = verStr.c_str();
        if (*p == 'v' || *p == 'V') p++;
        if (sscanf_s(p, "%d.%d.%d", &major, &minor, &patch) == 3) {
            return true;
        }
        return false;
    }

    // --------------------------------------------------------------------------
    // Download file via WinHTTP (follows redirects, reports progress)
    // --------------------------------------------------------------------------

    static bool DownloadFileToPath(const std::string& url, const std::wstring& destPath,
                                   std::atomic<float>* progress, std::string& outError) {
        if (progress) progress->store(0.0f);

        // GitHub download URLs redirect; we need to follow them.
        // WinHTTP follows redirects by default.
        ParsedUrl parsed;
        if (!ParseUrl(url, parsed)) {
            outError = "URL ayriştirilamadi.";
            return false;
        }

        // Only download updates over HTTPS so the payload cannot be tampered with in transit.
        if (!parsed.isHttps) {
            outError = "Guvenli olmayan (HTTPS disi) guncelleme adresi reddedildi.";
            return false;
        }

        HINTERNET hSession = WinHttpOpen(L"WallpaperAnim Updater/1.0",
                                         WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
                                         WINHTTP_NO_PROXY_NAME,
                                         WINHTTP_NO_PROXY_BYPASS, 0);
        if (!hSession) {
            outError = "HTTP oturumu olusturulamadi.";
            return false;
        }

        HINTERNET hConnect = WinHttpConnect(hSession, parsed.host.c_str(), parsed.port, 0);
        if (!hConnect) {
            WinHttpCloseHandle(hSession);
            outError = "Sunucuya baglanılamadi.";
            return false;
        }

        DWORD flags = parsed.isHttps ? WINHTTP_FLAG_SECURE : 0;
        HINTERNET hRequest = WinHttpOpenRequest(hConnect, L"GET", parsed.path.c_str(),
                                                NULL, WINHTTP_NO_REFERER,
                                                WINHTTP_DEFAULT_ACCEPT_TYPES, flags);
        if (!hRequest) {
            WinHttpCloseHandle(hConnect);
            WinHttpCloseHandle(hSession);
            outError = "HTTP istegi olusturulamadi.";
            return false;
        }

        WinHttpAddRequestHeaders(hRequest, L"User-Agent: WallpaperAnim\r\n", -1, WINHTTP_ADDREQ_FLAG_ADD);

        // Enable automatic redirect following
        DWORD optionFlags = WINHTTP_OPTION_REDIRECT_POLICY_ALWAYS;
        WinHttpSetOption(hRequest, WINHTTP_OPTION_REDIRECT_POLICY, &optionFlags, sizeof(optionFlags));

        bool success = false;
        if (WinHttpSendRequest(hRequest, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) &&
            WinHttpReceiveResponse(hRequest, NULL)) {

            // An error page is not an update.
            DWORD status = 0, statusLen = sizeof(status);
            WinHttpQueryHeaders(hRequest, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                                WINHTTP_HEADER_NAME_BY_INDEX, &status, &statusLen, WINHTTP_NO_HEADER_INDEX);

            // Get content length for progress
            DWORD contentLength = 0;
            wchar_t clBuf[32] = {};
            DWORD clBufLen = sizeof(clBuf);
            if (WinHttpQueryHeaders(hRequest, WINHTTP_QUERY_CONTENT_LENGTH, WINHTTP_HEADER_NAME_BY_INDEX, clBuf, &clBufLen, WINHTTP_NO_HEADER_INDEX)) {
                contentLength = (DWORD)_wtoi(clBuf);
            }

            std::ofstream outFile(destPath, std::ios::binary);
            if (status != 200) {
                outError = "Sunucu hatasi: HTTP " + std::to_string(status);
            } else if (!outFile.is_open()) {
                outError = "Dosya olusturulamadi: indirme hedefi.";
            } else {
                DWORD totalRead = 0;
                DWORD dwSize = 0;
                DWORD dwDownloaded = 0;
                char buffer[65536];

                do {
                    dwSize = 0;
                    if (!WinHttpQueryDataAvailable(hRequest, &dwSize)) break;
                    if (dwSize == 0) break;

                    DWORD toRead = std::min(dwSize, (DWORD)sizeof(buffer));
                    if (WinHttpReadData(hRequest, buffer, toRead, &dwDownloaded)) {
                        outFile.write(buffer, dwDownloaded);
                        totalRead += dwDownloaded;
                        if (progress && contentLength > 0) {
                            progress->store((float)totalRead / (float)contentLength);
                        }
                    } else {
                        break;
                    }
                } while (dwSize > 0);

                outFile.close();
                if (outFile.fail()) {
                    outError = "Dosya diske yazilamadi.";
                } else if (contentLength > 0 && totalRead != contentLength) {
                    outError = "Indirme yarida kesildi.";
                } else if (totalRead > 0) {
                    success = true;
                    if (progress) progress->store(1.0f);
                } else {
                    outError = "Dosya indirilemedi (0 byte).";
                }
            }
        } else {
            outError = "HTTP istegi gonderilemedi veya yanit alinamadi.";
        }

        WinHttpCloseHandle(hRequest);
        WinHttpCloseHandle(hConnect);
        WinHttpCloseHandle(hSession);
        return success;
    }

    // --------------------------------------------------------------------------
    // Extract ZIP with the tar.exe that ships with Windows 10 1803+ (our minimum is 1809)
    // --------------------------------------------------------------------------

    // Extracts tempDir\zipName into tempDir\destName and waits for it to finish. (The Shell's
    // CopyHere returns before the copy is done, so a slow disk got a half-extracted update.)
    // The names are ASCII and relative because tar.exe mishandles non-ASCII arguments.
    static bool ExtractZip(const std::wstring& tempDir, const std::wstring& zipName,
                           const std::wstring& destName, std::string& outError) {
        CreateDirectoryW((tempDir + destName).c_str(), NULL);

        wchar_t systemDir[MAX_PATH];
        GetSystemDirectoryW(systemDir, MAX_PATH);
        std::wstring cmdLine = L"\"" + std::wstring(systemDir) + L"\\tar.exe\" -xf " + zipName + L" -C " + destName;

        STARTUPINFOW si = {};
        si.cb = sizeof(si);
        PROCESS_INFORMATION pi = {};
        if (!CreateProcessW(NULL, &cmdLine[0], NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL,
                            tempDir.c_str(), &si, &pi)) {
            outError = "tar.exe baslatilamadi.";
            return false;
        }
        WaitForSingleObject(pi.hProcess, INFINITE);
        DWORD exitCode = 1;
        GetExitCodeProcess(pi.hProcess, &exitCode);
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
        if (exitCode != 0) {
            outError = "ZIP dosyasi acilamadi.";
            return false;
        }
        return true;
    }

    // --------------------------------------------------------------------------
    // Create batch updater script
    // --------------------------------------------------------------------------

    static std::wstring GetExeDir() {
        wchar_t path[MAX_PATH];
        GetModuleFileNameW(NULL, path, MAX_PATH);
        PathRemoveFileSpecW(path);
        return path;
    }

    static std::wstring GetExePath() {
        wchar_t path[MAX_PATH];
        GetModuleFileNameW(NULL, path, MAX_PATH);
        return path;
    }

    static bool CreateAndLaunchUpdater(const std::wstring& extractedFolder, std::string& outError) {
        std::wstring exeDir = GetExeDir();
        std::wstring exePath = GetExePath();
        DWORD pid = GetCurrentProcessId();

        // Find the actual content folder inside extracted folder.
        // The ZIP may contain files directly or inside a subfolder.
        // We look for WallpaperAnimWinUI.exe to determine the source directory.
        std::wstring sourceDir = extractedFolder;

        // Check if exe is directly in extractedFolder
        bool foundExe = false;
        std::wstring testExe = extractedFolder + L"\\WallpaperAnimWinUI.exe";
        if (GetFileAttributesW(testExe.c_str()) != INVALID_FILE_ATTRIBUTES) {
            foundExe = true;
        } else {
            // Search one level of subdirectories
            WIN32_FIND_DATAW fd;
            std::wstring searchPattern = extractedFolder + L"\\*";
            HANDLE hFind = FindFirstFileW(searchPattern.c_str(), &fd);
            if (hFind != INVALID_HANDLE_VALUE) {
                do {
                    if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) &&
                        wcscmp(fd.cFileName, L".") != 0 &&
                        wcscmp(fd.cFileName, L"..") != 0) {
                        std::wstring subTest = extractedFolder + L"\\" + fd.cFileName + L"\\WallpaperAnimWinUI.exe";
                        if (GetFileAttributesW(subTest.c_str()) != INVALID_FILE_ATTRIBUTES) {
                            sourceDir = extractedFolder + L"\\" + fd.cFileName;
                            foundExe = true;
                            break;
                        }
                    }
                } while (FindNextFileW(hFind, &fd));
                FindClose(hFind);
            }
        }

        // Never kill/overwrite the running install with an update that has no executable.
        if (!foundExe) {
            outError = "Guncelleme paketi gecersiz: WallpaperAnimWinUI.exe bulunamadi.";
            return false;
        }

        // Build batch script path
        wchar_t tempPath[MAX_PATH];
        GetTempPathW(MAX_PATH, tempPath);
        std::wstring batPath = std::wstring(tempPath) + L"wallpaper_updater.bat";

        char pidStr[16];
        sprintf_s(pidStr, "%lu", pid);

        // Write batch file (plain ASCII, see the environment variables below)
        std::ofstream bat(batPath);
        if (!bat.is_open()) {
            outError = "Guncelleme script'i olusturulamadi.";
            return false;
        }

        // The script gets its paths through environment variables it inherits instead of
        // having them written into it: a batch file is read in the console's code page, so
        // non-ASCII user names came out wrong, and a '%' in a path would be expanded.
        const std::wstring zipPath = std::wstring(tempPath) + L"WallpaperAnim_update.zip";
        if (!SetEnvironmentVariableW(L"WPA_SOURCE", sourceDir.c_str()) ||
            !SetEnvironmentVariableW(L"WPA_TARGET", exeDir.c_str()) ||
            !SetEnvironmentVariableW(L"WPA_EXE", exePath.c_str()) ||
            !SetEnvironmentVariableW(L"WPA_EXTRACTED", extractedFolder.c_str()) ||
            !SetEnvironmentVariableW(L"WPA_ZIP", zipPath.c_str())) {
            outError = "Guncelleme script'i hazirlanamadi.";
            return false;
        }

        bat << "@echo off" << std::endl;
        bat << "REM Only the app can run this; without its variables the paths would be empty" << std::endl;
        for (const char* name : { "SOURCE", "TARGET", "EXE", "EXTRACTED", "ZIP" }) {
            bat << "if not defined WPA_" << name << " exit /b 1" << std::endl;
        }
        bat << "echo WallpaperAnim guncelleniyor..." << std::endl;
        bat << "echo Uygulamanin kapanmasi bekleniyor..." << std::endl;
        bat << std::endl;
        bat << "REM Wait for the application to close" << std::endl;
        bat << "taskkill /PID " << pidStr << " /F >nul 2>&1" << std::endl;
        bat << "timeout /t 3 /nobreak >nul" << std::endl;
        bat << std::endl;
        bat << "REM Copy new files over old ones" << std::endl;
        bat << "echo Yeni dosyalar kopyalaniyor..." << std::endl;
        bat << "xcopy /E /I /Y /Q \"%WPA_SOURCE%\\*\" \"%WPA_TARGET%\" >nul 2>&1" << std::endl;
        bat << std::endl;
        bat << "REM Restart the application" << std::endl;
        bat << "echo Uygulama yeniden baslatiliyor..." << std::endl;
        bat << "start \"\" \"%WPA_EXE%\"" << std::endl;
        bat << std::endl;
        bat << "REM Cleanup temp files" << std::endl;
        bat << "echo Gecici dosyalar temizleniyor..." << std::endl;
        bat << "timeout /t 2 /nobreak >nul" << std::endl;
        bat << "rmdir /S /Q \"%WPA_EXTRACTED%\" >nul 2>&1" << std::endl;
        bat << "del /F /Q \"%WPA_ZIP%\" >nul 2>&1" << std::endl;
        bat << std::endl;
        bat << "REM Delete self" << std::endl;
        bat << "del /F /Q \"%~f0\" >nul 2>&1" << std::endl;
        bat.close();

        // Launch the batch script hidden
        STARTUPINFOW si = {};
        si.cb = sizeof(si);
        si.dwFlags = STARTF_USESHOWWINDOW;
        si.wShowWindow = SW_HIDE;

        PROCESS_INFORMATION pi = {};
        std::wstring cmdLine = L"cmd.exe /S /C \"\"" + batPath + L"\"\""; // /S strips only the outer quotes
        
        if (!CreateProcessW(NULL, &cmdLine[0], NULL, NULL, FALSE,
                            CREATE_NO_WINDOW, NULL, NULL, &si, &pi)) {
            outError = "Guncelleme script'i baslatilamadi.";
            return false;
        }

        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
        return true;
    }

    // --------------------------------------------------------------------------
    // Public API
    // --------------------------------------------------------------------------

    void UpdateChecker::CheckForUpdateAsync(std::function<void(const UpdateInfo&)> callback) {
        std::thread([callback]() {
            UpdateInfo info = {false, "", "", "", ""};
            
            std::string response = PerformHttpRequest(L"https://api.github.com/repos/hamer1818/wallpaper-anim/releases/latest");
            if (response.empty()) {
                info.errorMessage = "Internet baglantisi kurulamadi veya sunucuya erisilemedi.";
                callback(info);
                return;
            }

            try {
                json j = json::parse(response);
                if (j.contains("message") && j["message"] == "Not Found") {
                    info.errorMessage = "Release bulunamadi (henuz yayinlanmamis olabilir).";
                    callback(info);
                    return;
                }

                std::string tag_name = j.value("tag_name", "");
                std::string html_url = j.value("html_url", "");

                if (tag_name.empty()) {
                    info.errorMessage = "Surum bilgisi alinamadi.";
                    callback(info);
                    return;
                }

                // Find the ZIP asset download URL (and its digest, if GitHub provides one)
                std::string zipDownloadUrl;
                std::string zipDigest;
                if (j.contains("assets") && j["assets"].is_array()) {
                    for (auto& asset : j["assets"]) {
                        std::string name = asset.value("name", "");
                        // Look for .zip files
                        if (name.size() > 4 && name.substr(name.size() - 4) == ".zip") {
                            zipDownloadUrl = asset.value("browser_download_url", "");
                            zipDigest = asset.value("digest", ""); // e.g. "sha256:abc..."
                            break;
                        }
                    }
                }

                int remoteMajor = 0, remoteMinor = 0, remotePatch = 0;
                if (ParseVersion(tag_name, remoteMajor, remoteMinor, remotePatch)) {
                    if (remoteMajor > APP_VERSION_MAJOR ||
                       (remoteMajor == APP_VERSION_MAJOR && remoteMinor > APP_VERSION_MINOR) ||
                       (remoteMajor == APP_VERSION_MAJOR && remoteMinor == APP_VERSION_MINOR && remotePatch > APP_VERSION_PATCH)) {
                        
                        // Without a package there is nothing to install.
                        info.hasUpdate = !zipDownloadUrl.empty();
                        if (!info.hasUpdate) info.errorMessage = "Surum paketi (ZIP) bulunamadi: " + tag_name;
                        info.version = tag_name;
                        info.releaseUrl = html_url;
                        info.downloadUrl = zipDownloadUrl;
                        info.sha256 = zipDigest;
                    } else {
                        info.hasUpdate = false;
                    }
                } else {
                    info.errorMessage = "Surum formati anlasilamadi: " + tag_name;
                }
                
                callback(info);
            } catch (const std::exception& e) {
                info.errorMessage = std::string("Hata olustu: ") + e.what();
                callback(info);
            }
        }).detach();
    }

    void UpdateChecker::DownloadAndApplyUpdateAsync(
        const std::string& downloadUrl,
        std::atomic<float>* progress,
        std::function<void(bool success, const std::string& errorMessage)> completionCallback,
        const std::string& expectedSha256) {

        std::thread([downloadUrl, progress, completionCallback, expectedSha256]() {
            std::string error;

            // 1. Build temp paths
            wchar_t tempPath[MAX_PATH];
            GetTempPathW(MAX_PATH, tempPath);
            std::wstring zipPath = std::wstring(tempPath) + L"WallpaperAnim_update.zip";
            std::wstring extractDir = std::wstring(tempPath) + L"WallpaperAnim_update";

            // Clean up any previous update attempt
            DeleteFileW(zipPath.c_str());
            // Remove old extract dir recursively
            {
                SHFILEOPSTRUCTW fileOp = {};
                std::wstring doubleNull = extractDir + L'\0';
                fileOp.wFunc = FO_DELETE;
                fileOp.pFrom = doubleNull.c_str();
                fileOp.fFlags = FOF_NOCONFIRMATION | FOF_NOERRORUI | FOF_SILENT;
                SHFileOperationW(&fileOp);
            }

            // 2. Download the ZIP
            if (!DownloadFileToPath(downloadUrl, zipPath, progress, error)) {
                completionCallback(false, error.empty() ? "Dosya indirilemedi." : error);
                return;
            }

            // 2b. Verify integrity against the expected SHA-256, when the release provides one.
            if (!expectedSha256.empty()) {
                std::string expected = NormalizeDigest(expectedSha256);
                std::string actual;
                if (!ComputeFileSha256(zipPath, actual) || actual != expected) {
                    DeleteFileW(zipPath.c_str());
                    completionCallback(false, "Guncelleme dogrulanamadi (SHA-256 uyusmadi). Islem iptal edildi.");
                    return;
                }
            }

            // 3. Extract the ZIP
            if (!ExtractZip(tempPath, L"WallpaperAnim_update.zip", L"WallpaperAnim_update", error)) {
                completionCallback(false, error.empty() ? "ZIP acilamadi." : error);
                return;
            }

            // 4. Create and launch the updater batch script
            if (!CreateAndLaunchUpdater(extractDir, error)) {
                completionCallback(false, error.empty() ? "Guncelleme script'i olusturulamadi." : error);
                return;
            }

            // 5. Exit the application — the batch script will handle the rest
            ExitProcess(0);

        }).detach();
    }
}
