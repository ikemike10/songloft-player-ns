#pragma once
#include <mutex>
#include <string>
#include <vector>
#include "models.hpp"

namespace sl {

struct SongQuery {
    std::string type;     // "", local, remote, radio
    std::string keyword;
    int offset = 0, limit = 30;
    std::string sort = "added_at", order = "desc";
};

class Api {
public:
    static Api& get();

    // Auth (POST /auth/login, /auth/refresh)
    bool login(const std::string& server, const std::string& user, const std::string& pass, std::string& err);
    bool hasSession();
    bool ensureFresh();  // refresh access token if about to expire
    void logout();

    // Library
    bool playlists(const std::string& type, int offset, int limit, Page<Playlist>& out, std::string& err);
    bool playlistSongs(long long id, int offset, int limit, const std::string& keyword, Page<Song>& out, std::string& err);
    bool songs(const SongQuery& q, Page<Song>& out, std::string& err);
    bool lyric(long long songId, std::string& lrc);
    bool cover(long long songId, int width, std::vector<unsigned char>& out);
    void played(long long songId, const std::string& type, const std::string& ctxType, const std::string& ctxKey);

    // Streaming helpers (used by Player)
    std::string playUrl(const Song& s, int quality, double seekSec) const;
    std::string authHeader();

    struct Http { long code = 0; std::string body; std::string err; };
    Http request(const std::string& method, const std::string& path, const std::string& body = "",
                 bool auth = true, bool retry = true);

private:
    bool refreshToken();
    std::mutex mtx_;
};

std::string urlEncode(const std::string& s);
}  // namespace sl
