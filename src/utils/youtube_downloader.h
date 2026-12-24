#pragma once
#include <string>
#include <vector>
#include <functional>
#include <atomic>

namespace Utils {
    
    struct YouTubeResolution {
        std::string format_id;
        int height;
        std::string ext;
    };

    // One video of a playlist, as listed (nothing about it has been resolved yet).
    struct PlaylistEntry {
        std::string url;
        std::string title;
        int durationSec = 0; // 0 = unknown
    };

    // What a link points to: a single video or a playlist. Text is UTF-8.
    struct LinkInfo {
        bool success = false;
        bool isPlaylist = false;
        std::string title;                          // of the video, or of the playlist
        std::vector<YouTubeResolution> resolutions; // single video only
        std::vector<PlaylistEntry> entries;         // playlist only
        std::string errorMessage;
    };

    class YouTubeDownloader {
    public:
        // Playlists are listed up to this many videos.
        static constexpr int kMaxPlaylistEntries = 200;

        // Looks a link up on a background thread, which also runs the callback. A video
        // opened from a playlist ("watch?v=...&list=...") counts as that single video.
        static void FetchInfoAsync(const std::string& url, std::function<void(const LinkInfo&)> callback);

        // Interprets yt-dlp's -J output. Throws on malformed JSON.
        static LinkInfo ParseInfo(const std::string& jsonText);

        // Starts an async download.
        // Picks an H.264 (avc1) stream no taller than maxHeight so the result plays on
        // every Windows version (Media Foundation can't decode VP9/AV1 without extra
        // codecs, which Windows 10 usually lacks). Pass 0 for maxHeight to auto-detect
        // from the primary monitor's height.
        // Uses atomic float to report progress (0.0 to 1.0).
        // Callback returns true on success, with the final file path.
        static void DownloadAsync(const std::string& url, int maxHeight, std::atomic<float>* progress, std::function<void(bool, const std::wstring&, const std::string& error_msg)> callback);

    private:
        static std::wstring GetCacheDirectory();
    };
}
