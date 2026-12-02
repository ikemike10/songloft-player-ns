#include "api.hpp"
#include <curl/curl.h>
#include <ctime>
#include "store.hpp"

namespace sl {

static size_t writeCb(char* p, size_t s, size_t n, void* ud) {
    static_cast<std::string*>(ud)->append(p, s * n);
    return s * n;
}

std::string urlEncode(const std::string& s) {
    CURL* c = curl_easy_init();
    char* e = curl_easy_escape(c, s.c_str(), (int)s.size());
    std::string r = e ? e : "";
    curl_free(e);
    curl_easy_cleanup(c);
    return r;
}

Api& Api::get() { static Api a; return a; }

static std::string base() {
    std::string s = Store::get().server;
    while (!s.empty() && s.back() == '/') s.pop_back();
    if (s.find("://") == std::string::npos) s = "http://" + s;
    return s + "/api/v1";
}

// Server may return the object directly or wrapped in {"data": ...}
static json unwrap(json j) {
    if (j.is_object() && j.contains("data") && (j["data"].is_object() || j["data"].is_array())) return j["data"];
    return j;
}

Api::Http Api::request(const std::string& method, const std::string& path, const std::string& body,
                       bool auth, bool retry) {
    if (auth) ensureFresh();
    Http r;
    CURL* c = curl_easy_init();
    if (!c) { r.err = "curl init failed"; return r; }
    std::string url = base() + path;
    curl_easy_setopt(c, CURLOPT_URL, url.c_str());
    curl_easy_setopt(c, CURLOPT_CUSTOMREQUEST, method.c_str());
    curl_easy_setopt(c, CURLOPT_WRITEFUNCTION, writeCb);
    curl_easy_setopt(c, CURLOPT_WRITEDATA, &r.body);
    curl_easy_setopt(c, CURLOPT_CONNECTTIMEOUT, 10L);
    curl_easy_setopt(c, CURLOPT_TIMEOUT, 30L);
    curl_easy_setopt(c, CURLOPT_FOLLOWLOCATION, 1L);
    if (!Store::get().verifyTls) {
        curl_easy_setopt(c, CURLOPT_SSL_VERIFYPEER, 0L);
        curl_easy_setopt(c, CURLOPT_SSL_VERIFYHOST, 0L);
    } else {
        curl_easy_setopt(c, CURLOPT_CAINFO, "romfs:/cacert.pem");
    }
    curl_slist* h = nullptr;
    h = curl_slist_append(h, "Content-Type: application/json");
    if (auth) h = curl_slist_append(h, authHeader().c_str());
    curl_easy_setopt(c, CURLOPT_HTTPHEADER, h);
    if (!body.empty() || method == "POST" || method == "PUT") {
        curl_easy_setopt(c, CURLOPT_POSTFIELDS, body.c_str());
        curl_easy_setopt(c, CURLOPT_POSTFIELDSIZE, (long)body.size());
    }
    CURLcode rc = curl_easy_perform(c);
    if (rc != CURLE_OK) r.err = curl_easy_strerror(rc);
    curl_easy_getinfo(c, CURLINFO_RESPONSE_CODE, &r.code);
    curl_slist_free_all(h);
    curl_easy_cleanup(c);

    if (auth && retry && r.code == 401 && refreshToken()) return request(method, path, body, auth, false);
    return r;
}

static void applyTokens(const json& j) {
    auto& s = Store::get();
    s.access = jstr(j, "access_token");
    std::string rt = jstr(j, "refresh_token");
    if (!rt.empty()) s.refresh = rt;
    s.expiresAt = (long long)time(nullptr) + jint(j, "expires_in", 900) - 30;
    Store::save();
}

bool Api::login(const std::string& server, const std::string& user, const std::string& pass, std::string& err) {
    auto& s = Store::get();
    s.server = server;
    json b = {{"username", user}, {"password", pass}};
    auto r = request("POST", "/auth/login", b.dump(), false);
    if (r.code != 200) {
        err = !r.err.empty() ? r.err : ("HTTP " + std::to_string(r.code));
        return false;
    }
    json j = unwrap(json::parse(r.body, nullptr, false));
    if (jstr(j, "access_token").empty()) { err = "回應中沒有 access_token"; return false; }
    s.username = user;
    applyTokens(j);
    return true;
}

bool Api::refreshToken() {
    std::lock_guard<std::mutex> lk(mtx_);
    auto& s = Store::get();
    if (s.refresh.empty()) return false;
    json b = {{"refresh_token", s.refresh}};
    auto r = request("POST", "/auth/refresh", b.dump(), false);
    if (r.code != 200) return false;
    json j = unwrap(json::parse(r.body, nullptr, false));
    if (jstr(j, "access_token").empty()) return false;
    applyTokens(j);
    return true;
}

bool Api::hasSession() { return !Store::get().refresh.empty() || !Store::get().access.empty(); }

bool Api::ensureFresh() {
    auto& s = Store::get();
    if (s.access.empty() || (long long)time(nullptr) >= s.expiresAt) return refreshToken();
    return true;
}

void Api::logout() {
    request("POST", "/auth/logout");
    auto& s = Store::get();
    s.access.clear(); s.refresh.clear(); s.expiresAt = 0;
    Store::save();
}

std::string Api::authHeader() { return "Authorization: Bearer " + Store::get().access; }

template <typename T, typename F>
static bool parsePage(const Api::Http& r, const char* const* keys, F conv, Page<T>& out, std::string& err) {
    if (r.code != 200) { err = !r.err.empty() ? r.err : ("HTTP " + std::to_string(r.code)); return false; }
    json j = json::parse(r.body, nullptr, false);
    if (j.is_discarded()) { err = "回應不是有效 JSON"; return false; }
    json root = j;
    if (root.is_object() && root.contains("data") && root["data"].is_object()) root = root["data"];
    const json* arr = nullptr;
    if (root.is_array()) arr = &root;
    else for (const char* const* k = keys; *k; ++k)
        if (root.contains(*k) && root[*k].is_array()) { arr = &root[*k]; break; }
    out.items.clear();
    if (arr) for (auto& e : *arr) out.items.push_back(conv(e));
    out.total = (int)jint(root.is_object() ? root : json::object(), "total", (long long)out.items.size());
    return true;
}

bool Api::playlists(const std::string& type, int offset, int limit, Page<Playlist>& out, std::string& err) {
    std::string p = "/playlists?limit=" + std::to_string(limit) + "&offset=" + std::to_string(offset);
    if (!type.empty()) p += "&type=" + type;
    static const char* const keys[] = {"playlists", "items", "list", nullptr};
    return parsePage<Playlist>(request("GET", p), keys, Playlist::from, out, err);
}

bool Api::playlistSongs(long long id, int offset, int limit, const std::string& kw, Page<Song>& out, std::string& err) {
    std::string p = "/playlists/" + std::to_string(id) + "/songs?limit=" + std::to_string(limit) +
                    "&offset=" + std::to_string(offset);
    if (!kw.empty()) p += "&keyword=" + urlEncode(kw);
    static const char* const keys[] = {"songs", "items", "list", nullptr};
    return parsePage<Song>(request("GET", p), keys, Song::from, out, err);
}

bool Api::songs(const SongQuery& q, Page<Song>& out, std::string& err) {
    std::string p = "/songs?limit=" + std::to_string(q.limit) + "&offset=" + std::to_string(q.offset) +
                    "&sort=" + q.sort + "&order=" + q.order;
    if (!q.type.empty()) p += "&type=" + q.type;
    if (!q.keyword.empty()) p += "&keyword=" + urlEncode(q.keyword);
    static const char* const keys[] = {"songs", "items", "list", nullptr};
    return parsePage<Song>(request("GET", p), keys, Song::from, out, err);
}

bool Api::lyric(long long id, std::string& lrc) {
    auto r = request("GET", "/songs/" + std::to_string(id) + "/lyric");
    if (r.code != 200) return false;
    json j = unwrap(json::parse(r.body, nullptr, false));
    if (!j.is_object()) return false;
    lrc = jstr(j, "lyric");
    return !lrc.empty();
}

bool Api::cover(long long id, int w, std::vector<unsigned char>& out) {
    auto r = request("GET", "/songs/" + std::to_string(id) + "/cover?w=" + std::to_string(w));
    if (r.code != 200 || r.body.empty()) return false;
    out.assign(r.body.begin(), r.body.end());
    return true;
}

void Api::played(long long id, const std::string& type, const std::string& ct, const std::string& ck) {
    std::string p = "/songs/" + std::to_string(id) + "/played?source=songloft-switch&type=" + type;
    if (type == "play" && !ct.empty() && !ck.empty()) p += "&context_type=" + ct + "&context_key=" + urlEncode(ck);
    request("POST", p);
}

// Ask the server to transcode to MP3 so the Switch only needs one decoder.
std::string Api::playUrl(const Song& s, int quality, double seekSec) const {
    std::string u = base() + "/songs/" + std::to_string(s.id) + "/play?";
    if (s.isRadio()) u += "radio_transcode=mp3";
    else u += "format=mp3&quality=" + std::to_string(quality);
    if (seekSec > 0.5 && !s.isRadio()) u += "&seek=" + std::to_string(seekSec);
    return u;
}
}  // namespace sl
