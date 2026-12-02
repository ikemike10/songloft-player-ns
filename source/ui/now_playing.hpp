#pragma once
#include <vector>
#include <utility>
#include "common.hpp"

namespace sl {
class NowPlayingView : public brls::Box {
public:
    NowPlayingView();
    void draw(NVGcontext* vg, float x, float y, float width, float height,
              brls::Style style, brls::FrameContext* ctx) override;
private:
    void refresh();
    void loadExtras(long long id);
    Alive alive_;
    brls::Image* cover_;
    brls::Label *title_, *artist_, *lyric_, *time_, *status_;
    brls::Button *playBtn_, *modeBtn_;
    long long shownId_ = -1;
    std::vector<std::pair<double, std::string>> lrc_;
    long long lastTick_ = 0;
};
}  // namespace sl
