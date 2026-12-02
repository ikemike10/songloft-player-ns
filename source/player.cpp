#include "player.hpp"
#include <SDL2/SDL.h>
#include <borealis.hpp>
#include <curl/curl.h>
#include <algorithm>
#include <chrono>
#include <random>
#define MINIMP3_IMPLEMENTATION
#include "minimp3.h"
#include "api.hpp"
#include "store.hpp"

namespace sl {

static const size_t kNetCap = 1 << 21;            // 2 MB of compressed data buffered
static const size_t kRingCap = 44100 * 2 * 4;     // ~4 s of stereo PCM

Player& Player::get() { static Player p; return p; }

// ---------- ByteQueue ----------
void Player::ByteQueue::push(const char* p, size_t n) {
    std::unique_lock<std::mutex> lk(m);
    cv.wait(lk, [&] { return cancel || d.size() - head < kNetCap; });
    if (cancel) return;
    d.insert(d.end(), (const unsigned char*)p, (const unsigned char*)p + n);
    cv.notify_all();
}
size_t Player::ByteQueue::pop(unsigned char* out, size_t n) {
    std::unique_lock<std::mutex> lk(m);
    cv.wait(lk, [&] { return cancel || closed || d.size() > head; });
    if (cancel) return 0;
    size_t avail = d.size() - head, k = std::min(n, avail);
    std::copy(d.begin() + head, d.begin() + head + k, out);
    head += k;
    if (head > (1 << 20)) { d.erase(d.begin(), d.begin() + head); head = 0; }
    cv.notify_all();
    return k;
}
void Player::ByteQueue::close() { std::lock_guard<std::mutex> lk(m); closed = true; cv.notify_all(); }
void Player::ByteQueue::abort() { std::lock_guard<std::mutex> lk(m); cancel = true; cv.notify_all(); }

// ---------- audio device ----------
static void audioCb(void*, Uint8* stream, int len) {
    Player::get().fill((short*)stream, len / 2);
}

bool Player::init() {
    if (SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) return false;
    ring_.assign(kRingCap, 0);
    openDevice(44100);
    return devId_ != 0;
}

void Player::shutdown() {
    stopSession();
    if (devId_) SDL_CloseAudioDevice(devId_);
    devId_ = 0;
}

void Player::openDevice(int freq) {
    std::lock_guard<std::mutex> lk(devM_);
    if (devId_ && freq == devFreq_) return;
    if (devId_) SDL_CloseAudioDevice(devId_);
    {
        std::lock_guard<std::mutex> rl(ringM_);
        rpos_ = rcount_ = 0;
    }
    SDL_AudioSpec want{}, have{};
    want.freq = freq; want.format = AUDIO_S16SYS; want.channels = 2; want.samples = 2048;
    want.callback = audioCb;
    devId_ = SDL_OpenAudioDevice(nullptr, 0, &want, &have, 0);
    devFreq_ = devId_ ? have.freq : 0;
    if (devId_) SDL_PauseAudioDevice(devId_, paused_ ? 1 : 0);
}

void Player::fill(short* out, int samples) {
    std::lock_guard<std::mutex> lk(ringM_);
    int n = (int)std::min<size_t>(rcount_, (size_t)samples);
    for (int i = 0; i < n; ++i) { out[i] = ring_[rpos_]; rpos_ = (rpos_ + 1) % ring_.size(); }
    rcount_ -= n;
    for (int i = n; i < samples; ++i) out[i] = 0;
    framesPlayed_ += n / 2;
    ringCv_.notify_all();
}

void Player::ringWrite(const short* p, int n, Session* s) {
    int done = 0;
    while (done < n && !s->cancel) {
        std::unique_lock<std::mutex> lk(ringM_);
        ringCv_.wait_for(lk, std::chrono::milliseconds(100), [&] { return s->cancel || rcount_ < ring_.size(); });
        size_t room = ring_.size() - rcount_;
        size_t k = std::min<size_t>(room, (size_t)(n - done));
        for (size_t i = 0; i < k; ++i) {
            ring_[(rpos_ + rcount_) % ring_.size()] = p[done + i];
            ++rcount_;
        }
        done += (int)k;
    }
}

// ---------- session ----------

void Player::netThread(std::shared_ptr<Session> s, Song song) {
    auto fail = [&](const std::string& m) {
        { std::lock_guard<std::mutex> lk(statusMtx_); status_ = m; }
        s->q.close();
    };
    Api::get().ensureFresh();
    std::string url = Api::get().playUrl(song, Store::get().quality, s->seekBase);
    CURL* c = curl_easy_init();
    if (!c) return fail("curl error");
    curl_slist* h = curl_slist_append(nullptr, Api::get().authHeader().c_str());
    curl_easy_setopt(c, CURLOPT_URL, url.c_str());
    curl_easy_setopt(c, CURLOPT_HTTPHEADER, h);
    curl_easy_setopt(c, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(c, CURLOPT_CONNECTTIMEOUT, 10L);
    curl_easy_setopt(c, CURLOPT_FAILONERROR, 1L);
    if (!Store::get().verifyTls) {
        curl_easy_setopt(c, CURLOPT_SSL_VERIFYPEER, 0L);
        curl_easy_setopt(c, CURLOPT_SSL_VERIFYHOST, 0L);
    } else {
        curl_easy_setopt(c, CURLOPT_CAINFO, "romfs:/cacert.pem");
    }
    curl_easy_setopt(c, CURLOPT_WRITEFUNCTION, +[](char* p, size_t sz, size_t n, void* ud) -> size_t {
        auto* ss = static_cast<Session*>(ud);
        if (ss->cancel) return 0;
        ss->q.push(p, sz * n);
        return ss->cancel ? 0 : sz * n;
    });
    curl_easy_setopt(c, CURLOPT_WRITEDATA, s.get());
    curl_easy_setopt(c, CURLOPT_NOPROGRESS, 0L);
    curl_easy_setopt(c, CURLOPT_XFERINFODATA, s.get());
    curl_easy_setopt(c, CURLOPT_XFERINFOFUNCTION, +[](void* ud, curl_off_t, curl_off_t, curl_off_t, curl_off_t) -> int {
        return static_cast<Session*>(ud)->cancel ? 1 : 0;
    });
    CURLcode rc = curl_easy_perform(c);
    if (rc != CURLE_OK && rc != CURLE_ABORTED_BY_CALLBACK && rc != CURLE_WRITE_ERROR && !s->cancel)
        fail(std::string("串流失敗: ") + curl_easy_strerror(rc));
    curl_slist_free_all(h);
    curl_easy_cleanup(c);
    s->q.close();
}

void Player::decodeThread(std::shared_ptr<Session> s) {
    auto* dec = new mp3dec_t;
    mp3dec_init(dec);
    std::vector<unsigned char> in;
    in.reserve(1 << 17);
    size_t start = 0;
    bool eof = false, needMore = true, first = true;
    static thread_local mp3d_sample_t pcm[MINIMP3_MAX_SAMPLES_PER_FRAME];
    std::vector<short> stereo;

    while (!s->cancel) {
        if (!eof && (needMore || in.size() - start < 16 * 1024)) {
            unsigned char tmp[16384];
            size_t n = s->q.pop(tmp, sizeof tmp);
            if (n == 0) eof = true; else in.insert(in.end(), tmp, tmp + n);
            needMore = false;
        }
        if (start >= in.size()) { if (eof) break; needMore = true; continue; }
        mp3dec_frame_info_t info;
        int samples = mp3dec_decode_frame(dec, in.data() + start, (int)(in.size() - start), pcm, &info);
        if (info.frame_bytes == 0) { if (eof) break; needMore = true; continue; }
        start += info.frame_bytes;
        if (start > (1 << 16)) { in.erase(in.begin(), in.begin() + start); start = 0; }
        if (samples <= 0) continue;

        if (first) {
            first = false;
            loading_ = false;
            openDevice(info.hz);
            brls::sync([this] { notify(); });
        }
        stereo.resize((size_t)samples * 2);
        if (info.channels == 1) for (int i = 0; i < samples; ++i) stereo[2 * i] = stereo[2 * i + 1] = pcm[i];
        else for (int i = 0; i < samples * 2; ++i) stereo[i] = pcm[i];
        ringWrite(stereo.data(), samples * 2, s.get());
    }
    delete dec;

    // wait for buffered audio to drain, then advance
    while (!s->cancel) {
        { std::lock_guard<std::mutex> lk(ringM_); if (rcount_ == 0) break; }
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
    if (!s->cancel) {
        uint64_t sid = s->id;
        brls::sync([this, sid] { onFinished(sid); });
    }
}

void Player::stopSession() {
    auto s = sess_;
    if (!s) return;
    s->cancel = true;
    s->q.abort();
    { std::lock_guard<std::mutex> lk(ringM_); ringCv_.notify_all(); }
    if (s->net.joinable()) s->net.join();
    if (s->dec.joinable()) s->dec.join();
    sess_.reset();
    std::lock_guard<std::mutex> lk(ringM_);
    rpos_ = rcount_ = 0;
}

void Player::startSession(double seek) {
    stopSession();
    if (!hasSong()) return;
    auto s = std::make_shared<Session>();
    s->id = nextId_++;
    s->seekBase = seek;
    sess_ = s;
    seekBase_ = seek;
    framesPlayed_ = 0;
    loading_ = true; playing_ = true; paused_ = false;
    { std::lock_guard<std::mutex> lk(statusMtx_); status_.clear(); }
    if (devId_) SDL_PauseAudioDevice(devId_, 0);
    Song song = queue_[index_];
    s->net = std::thread(&Player::netThread, this, s, song);
    s->dec = std::thread(&Player::decodeThread, this, s);
    notify();
}

void Player::onFinished(uint64_t sid) {
    if (!sess_ || sess_->id != sid) return;
    if (!status().empty() && loading_) { playing_ = false; loading_ = false; notify(); return; }
    const Song* cur = current();
    if (cur && cur->isRadio()) { playing_ = false; notify(); return; }  // radio dropped
    if (mode_ == PlayMode::RepeatOne) playIndex(index_);
    else next();
}

// ---------- controls ----------
void Player::setQueue(std::vector<Song> songs, int index, const std::string& ct, const std::string& ck) {
    queue_ = std::move(songs);
    ctxType_ = ct; ctxKey_ = ck;
    playIndex(index);
}

void Player::playIndex(int i) {
    if (queue_.empty()) return;
    index_ = ((i % (int)queue_.size()) + (int)queue_.size()) % (int)queue_.size();
    const Song cur = queue_[index_];
    std::string ct = ctxType_, ck = ctxKey_;
    std::thread([cur, ct, ck] { Api::get().played(cur.id, "play", ct, ck); }).detach();
    startSession(0);
}

void Player::next() {
    if (queue_.empty()) return;
    if (mode_ == PlayMode::Shuffle && queue_.size() > 1) {
        static std::mt19937 rng{std::random_device{}()};
        int n; do { n = (int)(rng() % queue_.size()); } while (n == index_);
        playIndex(n);
    } else playIndex(index_ + 1);
}
void Player::prev() {
    if (position() > 5.0 && current() && !current()->isRadio()) { seekTo(0); return; }
    playIndex(index_ - 1);
}
void Player::toggle() {
    if (!hasSong()) return;
    if (!sess_ || !playing_) { startSession(position()); return; }
    paused_ = !paused_;
    if (devId_) SDL_PauseAudioDevice(devId_, paused_ ? 1 : 0);
    notify();
}
void Player::seekTo(double sec) {
    const Song* cur = current();
    if (!cur || cur->isRadio()) return;
    sec = std::max(0.0, std::min(sec, cur->duration > 1 ? cur->duration - 1 : sec));
    startSession(sec);
}
void Player::cycleMode() {
    mode_ = mode_ == PlayMode::ListLoop ? PlayMode::RepeatOne
          : mode_ == PlayMode::RepeatOne ? PlayMode::Shuffle : PlayMode::ListLoop;
    notify();
}

double Player::position() const {
    int f = devFreq_ > 0 ? devFreq_ : 44100;
    return seekBase_ + (double)framesPlayed_ / f;
}
double Player::duration() const { const Song* s = current(); return s ? s->duration : 0; }
std::string Player::status() const { std::lock_guard<std::mutex> lk(statusMtx_); return status_; }
void Player::notify() { if (onChange) onChange(); }

}  // namespace sl
