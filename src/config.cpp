#include "config.h"
#include <nlohmann/json.hpp>
#include <fstream>
#include <windows.h>
#include <shlobj.h>

using json = nlohmann::json;

namespace Config {

    // Helper functions to convert between std::wstring and std::string
    std::string ws2s(const std::wstring& wstr) {
        if (wstr.empty()) return std::string();
        int size_needed = WideCharToMultiByte(CP_UTF8, 0, &wstr[0], (int)wstr.size(), NULL, 0, NULL, NULL);
        std::string strTo(size_needed, 0);
        WideCharToMultiByte(CP_UTF8, 0, &wstr[0], (int)wstr.size(), &strTo[0], size_needed, NULL, NULL);
        return strTo;
    }

    std::wstring s2ws(const std::string& str) {
        if (str.empty()) return std::wstring();
        int size_needed = MultiByteToWideChar(CP_UTF8, 0, &str[0], (int)str.size(), NULL, 0);
        std::wstring wstrTo(size_needed, 0);
        MultiByteToWideChar(CP_UTF8, 0, &str[0], (int)str.size(), &wstrTo[0], size_needed);
        return wstrTo;
    }

    ConfigManager::ConfigManager() {
        PWSTR path = NULL;
        if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, NULL, &path))) {
            m_configPath = path;
            m_configPath += L"\\WallpaperAnim";
            CreateDirectoryW(m_configPath.c_str(), NULL);
            m_configPath += L"\\config.json";
            CoTaskMemFree(path);
        } else {
            m_configPath = L"config.json"; // Fallback to current dir
        }
    }

    ConfigManager& ConfigManager::GetInstance() {
        static ConfigManager instance;
        return instance;
    }

    void ConfigManager::Load() {
        std::ifstream file(m_configPath);
        if (file.is_open()) {
            json j;
            try {
                file >> j;
                // Schema version: absent means a pre-versioning (v0) config. Future breaking
                // layout changes should branch on this value before reading fields.
                m_config.configVersion = j.value("configVersion", 0);
                if (j.contains("lastVideoPath")) m_config.lastVideoPath = s2ws(j["lastVideoPath"].get<std::string>());
                if (j.contains("maxFPS")) m_config.maxFPS = j["maxFPS"].get<int>();
                m_config.fitMode = j.value("fitMode", 0);
                m_config.pauseOnFullscreen = j.value("pauseOnFullscreen", true);
                m_config.pauseOnBattery = j.value("pauseOnBattery", false);
                m_config.playlistEnabled = j.value("playlistEnabled", false);
                m_config.playlistIntervalMin = j.value("playlistIntervalMin", 30);
                m_config.playlistShuffle = j.value("playlistShuffle", false);
                m_config.activePlaylist = s2ws(j.value("activePlaylist", ""));
                if (j.contains("playlists") && j["playlists"].is_array()) {
                    for (auto& pl : j["playlists"]) {
                        Playlist p;
                        p.name = s2ws(pl.value("name", ""));
                        if (pl.contains("paths") && pl["paths"].is_array()) {
                            for (auto& pp2 : pl["paths"]) {
                                p.paths.push_back(s2ws(pp2.get<std::string>()));
                            }
                        }
                        if (!p.name.empty()) m_config.playlists.push_back(p);
                    }
                }
                m_config.isFirstRun = j.value("isFirstRun", true);
                m_config.hideMinimizeWarning = j.value("hideMinimizeWarning", false);
                m_config.lastUpdateCheck = j.value("lastUpdateCheck", (int64_t)0);
                m_config.autoUpdateCheck = j.value("autoUpdateCheck", true);
                m_config.skippedUpdateVersion = j.value("skippedUpdateVersion", "");
                if (j.contains("language")) m_config.language = s2ws(j["language"].get<std::string>());

                if (j.contains("history") && j["history"].is_array()) {
                    for (auto& item : j["history"]) {
                        WallpaperHistoryItem h;
                        h.path = s2ws(item.value("path", ""));
                        h.name = s2ws(item.value("name", ""));
                        h.thumbPath = s2ws(item.value("thumbPath", ""));
                        h.type = item.value("type", 0);
                        m_config.history.push_back(h);
                    }
                }

                // Clamp anything an older/edited config may have overgrown.
                if (m_config.history.size() > kMaxHistoryItems) {
                    m_config.history.resize(kMaxHistoryItems);
                }
                // Migrate to the current schema version for next save.
                m_config.configVersion = kCurrentConfigVersion;
            } catch (...) {
                // Keep default values on parse error, but keep the file too: the next Save
                // would otherwise replace the user's library with an empty one.
                file.close();
                CopyFileW(m_configPath.c_str(), (m_configPath + L".corrupt").c_str(), FALSE);
            }
        }
    }
 
    void ConfigManager::Save() {
        // Enforce the history cap centrally so every code path that adds items is covered.
        if (m_config.history.size() > kMaxHistoryItems) {
            m_config.history.resize(kMaxHistoryItems);
        }

        json j;
        j["configVersion"] = kCurrentConfigVersion;
        j["lastVideoPath"] = ws2s(m_config.lastVideoPath);
        j["maxFPS"] = m_config.maxFPS;
        j["fitMode"] = m_config.fitMode;
        j["pauseOnFullscreen"] = m_config.pauseOnFullscreen;
        j["pauseOnBattery"] = m_config.pauseOnBattery;
        j["playlistEnabled"] = m_config.playlistEnabled;
        j["playlistIntervalMin"] = m_config.playlistIntervalMin;
        j["playlistShuffle"] = m_config.playlistShuffle;
        j["activePlaylist"] = ws2s(m_config.activePlaylist);
        {
            json plArray = json::array();
            for (const auto& p : m_config.playlists) {
                json pj;
                pj["name"] = ws2s(p.name);
                json paths = json::array();
                for (const auto& pp2 : p.paths) paths.push_back(ws2s(pp2));
                pj["paths"] = paths;
                plArray.push_back(pj);
            }
            j["playlists"] = plArray;
        }
        j["isFirstRun"] = m_config.isFirstRun;
        j["hideMinimizeWarning"] = m_config.hideMinimizeWarning;
        j["lastUpdateCheck"] = m_config.lastUpdateCheck;
        j["autoUpdateCheck"] = m_config.autoUpdateCheck;
        j["skippedUpdateVersion"] = m_config.skippedUpdateVersion;
        j["language"] = ws2s(m_config.language);

        json historyArray = json::array();
        for (const auto& h : m_config.history) {
            historyArray.push_back({
                {"path", ws2s(h.path)},
                {"name", ws2s(h.name)},
                {"thumbPath", ws2s(h.thumbPath)},
                {"type", h.type}
            });
        }
        j["history"] = historyArray;

        // Write a sibling file and swap it in, so a crash or a full disk mid-write cannot
        // leave a truncated config behind.
        const std::wstring tmpPath = m_configPath + L".tmp";
        {
            std::ofstream file(tmpPath);
            if (!file.is_open()) return;
            file << j.dump(4);
            file.close();
            if (file.fail()) {
                DeleteFileW(tmpPath.c_str());
                return;
            }
        }
        if (!MoveFileExW(tmpPath.c_str(), m_configPath.c_str(), MOVEFILE_REPLACE_EXISTING)) {
            DeleteFileW(tmpPath.c_str());
        }
    }
}
