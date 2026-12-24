#include "youtube_downloader.h"
#include <windows.h>
#include <shlobj.h>
#include <algorithm>
#include <thread>
#include <iostream>
#include <nlohmann/json.hpp>
#include <regex>

using json = nlohmann::json;

namespace {
    struct CmdResult {
        int exitCode;
        std::string output;
    };

    // Resolve the directory the running executable lives in (NOT the current
    // working directory, which may be System32 when launched from a shortcut
    // or from the Windows autostart registry key).
    std::wstring GetExeDirW() {
        wchar_t path[MAX_PATH];
        GetModuleFileNameW(NULL, path, MAX_PATH);
        wchar_t* lastSlash = wcsrchr(path, L'\\');
        if (lastSlash) *(lastSlash + 1) = L'\0';
        return path;
    }

    std::wstring GetYtDlpPathW() {
        return GetExeDirW() + L"yt-dlp.exe";
    }

    std::wstring GetFfmpegPathW() {
        return GetExeDirW() + L"ffmpeg.exe";
    }

    std::wstring Utf8ToWide(const std::string& s) {
        int len = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), NULL, 0);
        std::wstring w(len > 0 ? len : 0, L'\0');
        if (len > 0) MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), &w[0], len);
        return w;
    }

    // The URL as the last command line argument. It is user input: quotes and trailing
    // backslashes would break out of the quoting, and "--" stops a leading '-' from being
    // read as an option.
    std::wstring UrlArg(const std::string& url) {
        std::wstring w = Utf8ToWide(url);
        w.erase(std::remove(w.begin(), w.end(), L'"'), w.end());
        w.erase(w.find_last_not_of(L"\\ \t\r\n") + 1);
        return L" -- \"" + w + L"\"";
    }

    // yt-dlp for fetching exactly one video, whatever the link: --no-playlist picks the video
    // out of a "watch?v=...&list=..." link, --playlist-items guards against a playlist itself.
    std::wstring YtDlpSingleVideo() {
        return L"\"" + GetYtDlpPathW() + L"\" --no-playlist --playlist-items 1";
    }

    CmdResult RunCommandHidden(const std::wstring& cmd, std::function<void(const std::string&)> onLine = nullptr) {
        CmdResult res = { -1, "" };
        SECURITY_ATTRIBUTES sa;
        sa.nLength = sizeof(sa);
        sa.bInheritHandle = TRUE;
        sa.lpSecurityDescriptor = NULL;
        
        HANDLE hRead, hWrite;
        if (!CreatePipe(&hRead, &hWrite, &sa, 0)) return res;
        SetHandleInformation(hRead, HANDLE_FLAG_INHERIT, 0);

        STARTUPINFOW si;
        ZeroMemory(&si, sizeof(si));
        si.cb = sizeof(si);
        si.dwFlags = STARTF_USESHOWWINDOW | STARTF_USESTDHANDLES;
        si.wShowWindow = SW_HIDE;
        si.hStdOutput = hWrite;
        si.hStdError = hWrite;

        PROCESS_INFORMATION pi;
        ZeroMemory(&pi, sizeof(pi));
        
        std::wstring mutableCmd = cmd;
        if (!CreateProcessW(NULL, &mutableCmd[0], NULL, NULL, TRUE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi)) {
            CloseHandle(hRead);
            CloseHandle(hWrite);
            return res;
        }
        CloseHandle(hWrite);

        char buffer[1024];
        DWORD bytesRead;
        std::string currentLine = "";
        while (ReadFile(hRead, buffer, sizeof(buffer) - 1, &bytesRead, NULL) && bytesRead > 0) {
            buffer[bytesRead] = '\0';
            res.output += buffer;
            if (onLine) {
                for (DWORD i = 0; i < bytesRead; ++i) {
                    if (buffer[i] == '\n') {
                        onLine(currentLine);
                        currentLine.clear();
                    } else if (buffer[i] != '\r') {
                        currentLine += buffer[i];
                    }
                }
            }
        }
        if (onLine && !currentLine.empty()) {
            onLine(currentLine);
        }
        
        CloseHandle(hRead);
        WaitForSingleObject(pi.hProcess, INFINITE);
        DWORD exitCode = 0;
        GetExitCodeProcess(pi.hProcess, &exitCode);
        res.exitCode = exitCode;
        CloseHandle(pi.hProcess);
        CloseHandle(pi.hThread);
        
        return res;
    }
}

namespace Utils {

    std::wstring YouTubeDownloader::GetCacheDirectory() {
        PWSTR path = NULL;
        std::wstring dir;
        if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, NULL, &path))) {
            dir = path;
            dir += L"\\WallpaperAnim\\YouTube";
            CreateDirectoryW((path + std::wstring(L"\\WallpaperAnim")).c_str(), NULL);
            CreateDirectoryW(dir.c_str(), NULL);
            CoTaskMemFree(path);
        }
        return dir;
    }

    // value() throws when the key exists but is null, which yt-dlp uses for "unknown".
    static std::string StringField(const json& j, const char* key) {
        auto it = j.find(key);
        return it != j.end() && it->is_string() ? it->get<std::string>() : std::string();
    }

    static int IntField(const json& j, const char* key) {
        auto it = j.find(key);
        return it != j.end() && it->is_number() ? (int)it->get<double>() : 0;
    }

    LinkInfo YouTubeDownloader::ParseInfo(const std::string& jsonText) {
        const json j = json::parse(jsonText);
        LinkInfo info;
        info.success = true;
        info.title = StringField(j, "title");

        if (j.contains("entries") && j["entries"].is_array()) {
            info.isPlaylist = true;
            for (const auto& e : j["entries"]) {
                if (!e.is_object()) continue; // unavailable videos can be null
                // A channel's front page lists its tabs, which are playlists themselves.
                if (e.contains("entries") || StringField(e, "ie_key") == "YoutubeTab") continue;
                PlaylistEntry entry;
                entry.url = StringField(e, "url");
                if (entry.url.empty()) entry.url = StringField(e, "webpage_url");
                entry.title = StringField(e, "title");
                entry.durationSec = IntField(e, "duration");
                if (entry.url.empty()) continue;
                if (entry.title == "[Private video]" || entry.title == "[Deleted video]") continue;
                if (entry.title.empty()) entry.title = entry.url;
                info.entries.push_back(std::move(entry));
            }
            return info;
        }

        if (j.contains("formats") && j["formats"].is_array()) {
            for (const auto& f : j["formats"]) {
                const std::string vcodec = StringField(f, "vcodec");
                const int height = IntField(f, "height");
                if (vcodec.empty() || vcodec == "none" || height <= 0) continue;
                // One entry per height is enough.
                if (std::any_of(info.resolutions.begin(), info.resolutions.end(),
                                [&](const YouTubeResolution& r) { return r.height == height; })) continue;
                info.resolutions.push_back({ StringField(f, "format_id"), height, StringField(f, "ext") });
            }
        }
        std::sort(info.resolutions.begin(), info.resolutions.end(),
                  [](const YouTubeResolution& a, const YouTubeResolution& b) { return a.height > b.height; });
        return info;
    }

    void YouTubeDownloader::FetchInfoAsync(const std::string& url, std::function<void(const LinkInfo&)> callback) {
        std::thread([url, callback]() {
            auto fail = [&callback](const std::string& message) {
                LinkInfo info;
                info.errorMessage = message;
                callback(info);
            };

            // Check if yt-dlp.exe exists next to the executable
            if (GetFileAttributesW(GetYtDlpPathW().c_str()) == INVALID_FILE_ATTRIBUTES) {
                fail("HATA: yt-dlp.exe bulunamadi! Lutfen uygulamanin bulundugu klasorde yt-dlp.exe oldugundan emin olun.");
                return;
            }

            // --flat-playlist lists a playlist without resolving each video, so even long
            // lists come back in seconds. It has no effect on a single video.
            const std::wstring cmd = L"\"" + GetYtDlpPathW() + L"\" -J --flat-playlist --no-playlist --playlist-end " +
                                     std::to_wstring(kMaxPlaylistEntries) + L" --no-warnings" + UrlArg(url);
            CmdResult execRes = RunCommandHidden(cmd);
            if (execRes.exitCode == -1 && execRes.output.empty()) {
                fail("HATA: yt-dlp.exe baslatilamadi (CreateProcess failed).");
                return;
            }
            if (execRes.exitCode != 0) {
                fail("yt-dlp returned error code: " + std::to_string(execRes.exitCode) + "\n" + execRes.output);
                return;
            }

            // stderr shares the pipe, so messages may surround the JSON object.
            std::string result = execRes.output;
            size_t jsonStart = result.find('{');
            size_t jsonEnd = result.rfind('}');
            if (jsonStart != std::string::npos && jsonEnd != std::string::npos && jsonEnd > jsonStart) {
                result = result.substr(jsonStart, jsonEnd - jsonStart + 1);
            }

            LinkInfo info;
            try {
                info = ParseInfo(result);
            } catch (const std::exception& e) {
                info = LinkInfo();
                info.errorMessage = "HATA: JSON parcalama basarisiz.\nDetay:\n" + std::string(e.what());
            }
            callback(info);
        }).detach();
    }

    void YouTubeDownloader::DownloadAsync(const std::string& url, int maxHeight, std::atomic<float>* progress, std::function<void(bool, const std::wstring&, const std::string&)> callback) {
        // Auto-detect the screen height if not supplied.
        if (maxHeight <= 0) {
            maxHeight = GetSystemMetrics(SM_CYSCREEN);
            if (maxHeight <= 0) maxHeight = 1080;
        }
        // YouTube only offers H.264 (avc1) up to 1080p; going higher forces VP9/AV1,
        // which Media Foundation can't decode on stock Windows 10. Cap accordingly.
        if (maxHeight > 1080) maxHeight = 1080;

        std::thread([url, maxHeight, progress, callback]() {
            std::wstring cacheDir = GetCacheDirectory();
            // '%' starts a field in yt-dlp's output template, and the user name may hold one.
            std::wstring outTemplate;
            for (wchar_t c : cacheDir) outTemplate += (c == L'%') ? L"%%" : std::wstring(1, c);
            outTemplate += L"\\%(id)s.%(ext)s";

            if (GetFileAttributesW(GetYtDlpPathW().c_str()) == INVALID_FILE_ATTRIBUTES) {
                callback(false, L"", "HATA: yt-dlp.exe bulunamadi!");
                return;
            }

            const std::wstring ytDlp = YtDlpSingleVideo();

            // Merging separate video+audio streams requires ffmpeg. When it ships next to
            // us we can grab the best H.264 up to the height cap and merge; without it we
            // must stick to single-file (progressive) H.264 so we never end up with a
            // VP9/AV1 file that Media Foundation can't decode on stock Windows 10.
            std::wstring ffmpegW = GetFfmpegPathW();
            bool hasFfmpeg = (GetFileAttributesW(ffmpegW.c_str()) != INVALID_FILE_ATTRIBUTES);

            std::string h = std::to_string(maxHeight);
            std::string fmt;
            if (hasFfmpeg) {
                // Prefer 60fps H.264 (fps>=50) at the highest resolution that offers it,
                // since YouTube often only has 30fps H.264 at 1080p while 60fps lives at
                // 720p (or higher for some videos). Fall back to 30fps H.264, then mp4.
                fmt =
                    "bestvideo[vcodec^=avc1][height<=" + h + "][fps>=50]+bestaudio[ext=m4a]/"
                    "bestvideo[vcodec^=avc1][height<=" + h + "]+bestaudio[ext=m4a]/"
                    "best[vcodec^=avc1][height<=" + h + "]/"
                    "bestvideo[ext=mp4][height<=" + h + "][fps>=50]+bestaudio/"
                    "bestvideo[ext=mp4][height<=" + h + "]+bestaudio/"
                    "best[ext=mp4][height<=" + h + "]/"
                    "22/18";
            } else {
                // Single-file H.264 only (formats 22 ~720p, 18 ~360p are always 30fps
                // progressive). 60fps needs merging, which requires ffmpeg.
                fmt =
                    "best[vcodec^=avc1][acodec!=none][height<=" + h + "]/"
                    "22/18";
            }

            std::wstring ffmpegArg = hasFfmpeg ? (L" --ffmpeg-location \"" + ffmpegW + L"\"") : std::wstring();

            std::wstring cmd = ytDlp + L" -f \"" + Utf8ToWide(fmt) + L"\" --merge-output-format mp4" + ffmpegArg +
                               L" -o \"" + outTemplate + L"\" --newline" + UrlArg(url);
            
            std::regex progRegex(R"(\[download\]\s+([0-9.]+)%)");
            CmdResult execRes = RunCommandHidden(cmd, [&](const std::string& line) {
                std::smatch match;
                if (std::regex_search(line, match, progRegex)) {
                    if (match.size() > 1 && progress) {
                        float pct = std::stof(match[1].str());
                        *progress = pct / 100.0f;
                    }
                }
            });

            if (execRes.exitCode == -1 && execRes.output.empty()) {
                callback(false, L"", "HATA: yt-dlp.exe baslatilamadi.");
                return;
            }

            int retCode = execRes.exitCode;
            std::string result = execRes.output;

            if (retCode == 0) {
                // Ask only for the bare file name (the id is plain ASCII) and put the directory
                // in front ourselves: yt-dlp prints to a pipe in the ANSI code page, which
                // mangles a cache path containing a non-ASCII user name.
                CmdResult nameRes = RunCommandHidden(ytDlp + L" --get-filename --no-warnings -o \"%(id)s.mp4\"" + UrlArg(url));
                std::string name = nameRes.output;
                name.erase(name.find_last_not_of(" \n\r\t") + 1);
                name.erase(0, name.find_last_of('\n') + 1);

                std::wstring finalPath = cacheDir + L"\\" + Utf8ToWide(name);
                if (nameRes.exitCode != 0 || name.empty() ||
                    GetFileAttributesW(finalPath.c_str()) == INVALID_FILE_ATTRIBUTES) {
                    callback(false, L"", "HATA: Indirilen dosya bulunamadi.\nCikti:\n" + nameRes.output);
                    return;
                }
                callback(true, finalPath, "");
            } else {
                callback(false, L"", "HATA: Video indirilirken hata olustu. Hata Kodu: " + std::to_string(retCode) + "\nCikti:\n" + result);
            }
        }).detach();
    }
}
