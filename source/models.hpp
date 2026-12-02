#pragma once
#include <string>
#include <vector>
#include <nlohmann/json.hpp>

namespace sl {
using json = nlohmann::json;

inline std::string jstr(const json& j, const char* k) {
    auto it = j.find(k);
    return (it != j.end() && it->is_string()) ? it->get<std::string>() : "";
}
inline long long jint(const json& j, const char* k, long long d = 0) {
    auto it = j.find(k);
    return (it != j.end() && it->is_number()) ? it->get<long long>() : d;
}
inline double jnum(const json& j, const char* k, double d = 0) {
    auto it = j.find(k);
    return (it != j.end() && it->is_number()) ? it->get<double>() : d;
}
inline bool jbool(const json& j, const char* k, bool d = false) {
    auto it = j.find(k);
    return (it != j.end() && it->is_boolean()) ? it->get<bool>() : d;
}

// swagger: models.Song
struct Song {
    long long id = 0;
    std::string title, artist, album;
    std::string type;  // local / remote / radio
    double duration = 0;
    bool isVideo = false, isLive = false;

    bool isRadio() const { return type == "radio" || isLive; }
    static Song from(const json& j) {
        Song s;
        s.id = jint(j, "id");
        s.title = jstr(j, "title");
        s.artist = jstr(j, "artist");
        s.album = jstr(j, "album");
        s.type = jstr(j, "type");
        s.duration = jnum(j, "duration");
        s.isVideo = jbool(j, "is_video");
        s.isLive = jbool(j, "is_live");
        return s;
    }
};

// swagger: models.Playlist
struct Playlist {
    long long id = 0;
    std::string name, description, type;
    int songCount = 0;
    bool pinned = false;
    static Playlist from(const json& j) {
        Playlist p;
        p.id = jint(j, "id");
        p.name = jstr(j, "name");
        p.description = jstr(j, "description");
        p.type = jstr(j, "type");
        p.songCount = (int)jint(j, "song_count");
        p.pinned = j.contains("pinned_at") && !j["pinned_at"].is_null();
        return p;
    }
};

template <typename T>
struct Page {
    std::vector<T> items;
    int total = 0;
};
}  // namespace sl
