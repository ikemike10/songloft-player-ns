#pragma once
#include <functional>
#include "common.hpp"
#include "../api.hpp"

namespace sl {

// Paged song list. Source is either a playlist or the whole library.
class SongListView : public brls::Box {
public:
    struct Source {
        long long playlistId = 0;  // >0 => playlist
        std::string type;          // library type filter: "", local, remote, radio
        std::string keyword;
        bool toolbar = false;      // search + type buttons (library tab)
    };
    explicit SongListView(Source src);
    void reload();

private:
    void loadMore();
    void addRow(const Song& s, int idx);

    Source src_;
    Alive alive_;
    brls::ScrollingFrame* scroll_ = nullptr;
    brls::Box* list_ = nullptr;
    brls::Label* info_ = nullptr;
    std::vector<Song> songs_;
    int total_ = 0;
    bool loading_ = false;
    brls::DetailCell* moreCell_ = nullptr;
};
}  // namespace sl
