#pragma once
#include <borealis.hpp>
#include <cstdio>
#include <memory>
#include <string>
#include "../player.hpp"

namespace sl {

inline std::string fmtTime(double s) {
    if (s < 0) s = 0;
    int t = (int)s;
    char b[16];
    std::snprintf(b, sizeof b, "%02d:%02d", t / 60, t % 60);
    return b;
}

// Activity that simply hosts a prebuilt view
class PageActivity : public brls::Activity {
public:
    explicit PageActivity(brls::View* v) : view_(v) {}
    brls::View* createContentView() override { return view_; }
private:
    brls::View* view_;
};

inline void pushPage(brls::View* v) { brls::Application::pushActivity(new PageActivity(v)); }

// Global transport shortcuts shown in the footer: Y = play/pause, L/R = prev/next
inline void addPlayerActions(brls::View* v) {
    v->registerAction("播放/暫停", brls::BUTTON_Y, [](brls::View*) { Player::get().toggle(); return true; });
    v->registerAction("上一首", brls::BUTTON_LB, [](brls::View*) { Player::get().prev(); return true; }, true);
    v->registerAction("下一首", brls::BUTTON_RB, [](brls::View*) { Player::get().next(); return true; }, true);
}

// Guards async callbacks against touching a destroyed view
struct Alive {
    std::shared_ptr<bool> flag = std::make_shared<bool>(true);
    ~Alive() { *flag = false; }
};
}  // namespace sl
