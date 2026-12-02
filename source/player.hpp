#pragma once
#include <atomic>
#include <condition_variable>
#include <functional>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>
#include "models.hpp"

namespace sl {

enum class PlayMode { ListLoop, RepeatOne, Shuffle };

class Player {
public:
    static Player& get();
    bool init();
    void shutdown();

    // ctxType/ctxKey are reported to /songs/{id}/played (e.g. "playlist", "12")
    void setQueue(std::vector<Song> songs, int index, const std::string& ctxType = "", const std::string& ctxKey = "");
    void playIndex(int i);
    void toggle();
    void next();
    void prev();
    void seekTo(double sec);
    void cycleMode();

    bool hasSong() const { return index_ >= 0 && index_ < (int)queue_.size(); }
    const Song* current() const { return hasSong() ? &queue_[index_] : nullptr; }
    bool playing() const { return playing_ && !paused_; }
    bool loading() const { return loading_; }
    double position() const;
    double duration() const;
    PlayMode mode() const { return mode_; }
    std::string status() const;  // short error / state text

    std::function<void()> onChange;  // invoked on UI thread

    // internal
    void fill(short* out, int samples);
    void onFinished(uint64_t sid);

private:
    struct ByteQueue {
        std::mutex m; std::condition_variable cv;
        std::vector<unsigned char> d; size_t head = 0;
        bool closed = false, cancel = false;
        void push(const char* p, size_t n);
        size_t pop(unsigned char* out, size_t n);  // blocks; 0 = EOF/cancel
        void close();
        void abort();
    };
    struct Session {
        uint64_t id = 0; double seekBase = 0;
        ByteQueue q;
        std::atomic<bool> cancel{false};
        std::thread net, dec;
    };

    void startSession(double seek);
    void stopSession();
    void netThread(std::shared_ptr<Session> s, Song song);
    void decodeThread(std::shared_ptr<Session> s);
    void openDevice(int freq);
    void ringWrite(const short* p, int n, Session* s);
    void notify();

    std::vector<Song> queue_;
    int index_ = -1;
    std::string ctxType_, ctxKey_;
    PlayMode mode_ = PlayMode::ListLoop;

    std::shared_ptr<Session> sess_;
    std::atomic<uint64_t> nextId_{1};
    std::atomic<bool> playing_{false}, paused_{false}, loading_{false};
    std::string status_;
    mutable std::mutex statusMtx_;

    // PCM ring (interleaved stereo s16)
    std::mutex ringM_; std::condition_variable ringCv_;
    std::vector<short> ring_; size_t rpos_ = 0, rcount_ = 0;
    std::atomic<long long> framesPlayed_{0};
    std::atomic<double> seekBase_{0};
    unsigned devId_ = 0; int devFreq_ = 0;
    std::mutex devM_;
};
}  // namespace sl
