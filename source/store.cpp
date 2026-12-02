#include "store.hpp"
#include <fstream>
#include <nlohmann/json.hpp>
#ifdef __SWITCH__
#include <sys/stat.h>
static const char* kDir = "/config/songloft";
static const char* kFile = "/config/songloft/config.json";
#else
static const char* kFile = "songloft_config.json";
#endif

namespace sl {
static Settings g_settings;
Settings& Store::get() { return g_settings; }

void Store::load() {
    std::ifstream f(kFile);
    if (!f) return;
    auto j = nlohmann::json::parse(f, nullptr, false);
    if (!j.is_object()) return;
    auto& s = g_settings;
    s.server = j.value("server", "");
    s.username = j.value("username", "");
    s.access = j.value("access", "");
    s.refresh = j.value("refresh", "");
    s.expiresAt = j.value("expiresAt", 0LL);
    s.quality = j.value("quality", 192);
    s.dark = j.value("dark", true);
    s.verifyTls = j.value("verifyTls", false);
}

void Store::save() {
#ifdef __SWITCH__
    mkdir("/config", 0777);
    mkdir(kDir, 0777);
#endif
    auto& s = g_settings;
    nlohmann::json j = {{"server", s.server}, {"username", s.username}, {"access", s.access},
                        {"refresh", s.refresh}, {"expiresAt", s.expiresAt}, {"quality", s.quality},
                        {"dark", s.dark}, {"verifyTls", s.verifyTls}};
    std::ofstream f(kFile);
    f << j.dump(2);
}
}  // namespace sl
