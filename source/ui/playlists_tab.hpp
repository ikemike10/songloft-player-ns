#pragma once
#include "common.hpp"
#include "../api.hpp"

namespace sl {
// radio=false: normal playlists (home). radio=true: radio playlists.
class PlaylistsTab : public brls::Box {
public:
    explicit PlaylistsTab(bool radio);
private:
    void load();
    bool radio_;
    Alive alive_;
    brls::Label* info_;
    brls::Box* list_;
};
}  // namespace sl
