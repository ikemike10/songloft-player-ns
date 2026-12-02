#pragma once
#include <string>

namespace sl {
struct Settings {
    std::string server;    // e.g. http://192.168.1.10:58091
    std::string username;
    std::string access, refresh;
    long long expiresAt = 0;  // unix seconds
    int quality = 192;        // 128/192/320 (mp3 transcode)
    bool dark = true;
    bool verifyTls = false;   // self-signed servers are common
};

class Store {
public:
    static Settings& get();
    static void load();
    static void save();
};
}  // namespace sl
