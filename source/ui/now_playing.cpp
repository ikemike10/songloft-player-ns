#include "now_playing.hpp"
#include <algorithm>
#include <chrono>
#include <cstdlib>
#include "../api.hpp"

namespace sl {

// Parse [mm:ss.xx]text (multiple stamps per line allowed)
static std::vector<std::pair<double, std::string>> parseLrc(const std::string& s) {
    std::vector<std::pair<double, std::string>> out;
    size_t pos = 0;
    while (pos < s.size()) {
        size_t e = s.find('\n', pos);
        std::string line = s.substr(pos, e == std::string::npos ? std::string::npos : e - pos);
        pos = e == std::string::npos ? s.size() : e + 1;
        while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
        std::vector<double> stamps;
        size_t i = 0;
        while (i < line.size() && line[i] == '[') {
            size_t r = line.find(']', i);
            if (r == std::string::npos) break;
            std::string tag = line.substr(i + 1, r - i - 1);
            size_t c = tag.find(':');
            if (c != std::string::npos && std::isdigit((unsigned char)tag[0]))
                stamps.push_back(std::atoi(tag.substr(0, c).c_str()) * 60.0 + std::atof(tag.substr(c + 1).c_str()));
            i = r + 1;
        }
        std::string text = line.substr(i);
        for (double t : stamps) out.push_back({t, text});
    }
    std::sort(out.begin(), out.end(), [](auto& a, auto& b) { return a.first < b.first; });
    return out;
}

NowPlayingView::NowPlayingView() {
    setAxis(brls::Axis::COLUMN);
    setAlignItems(brls::AlignItems::CENTER);
    setGrow(1.0f);

    cover_ = new brls::Image();
    cover_->setWidth(240);
    cover_->setHeight(240);
    cover_->setScalingType(brls::ImageScalingType::FIT);
    cover_->setMarginBottom(14);
    addView(cover_);

    title_ = new brls::Label(); title_->setFontSize(26); title_->setHorizontalAlign(brls::HorizontalAlign::CENTER);
    artist_ = new brls::Label(); artist_->setFontSize(18); artist_->setHorizontalAlign(brls::HorizontalAlign::CENTER);
    lyric_ = new brls::Label(); lyric_->setFontSize(20); lyric_->setMarginTop(14); lyric_->setHorizontalAlign(brls::HorizontalAlign::CENTER);
    time_ = new brls::Label(); time_->setFontSize(18); time_->setMarginTop(14);
    status_ = new brls::Label(); status_->setFontSize(14);
    addView(title_); addView(artist_); addView(lyric_); addView(time_); addView(status_);

    auto* row = new brls::Box(brls::Axis::ROW);
    row->setMarginTop(16);
    auto mk = [&](const char* t, std::function<void()> fn) {
        auto* b = new brls::Button();
        b->setText(t);
        b->setMarginLeft(8); b->setMarginRight(8);
        b->registerClickAction([fn](brls::View*) { fn(); return true; });
        row->addView(b);
        return b;
    };
    mk("上一首", [] { Player::get().prev(); });
    playBtn_ = mk("播放", [] { Player::get().toggle(); });
    mk("下一首", [] { Player::get().next(); });
    modeBtn_ = mk("列表循環", [] { Player::get().cycleMode(); });
    addView(row);

    // Left/right on the d-pad = seek -/+ 10 s
    registerAction("快退 10 秒", brls::BUTTON_LT, [](brls::View*) {
        Player::get().seekTo(Player::get().position() - 10); return true; }, true);
    registerAction("快進 10 秒", brls::BUTTON_RT, [](brls::View*) {
        Player::get().seekTo(Player::get().position() + 10); return true; }, true);
    addPlayerActions(this);
    refresh();
}

void NowPlayingView::loadExtras(long long id) {
    lrc_.clear();
    lyric_->setText("");
    auto flag = alive_.flag;
    brls::async([this, flag, id] {
        std::vector<unsigned char> img;
        bool hasImg = Api::get().cover(id, 480, img);
        std::string lrc;
        bool hasLrc = Api::get().lyric(id, lrc);
        brls::sync([this, flag, id, hasImg, img, hasLrc, lrc] {
            if (!*flag || shownId_ != id) return;
            if (hasImg) cover_->setImageFromMem((unsigned char*)img.data(), img.size());
            if (hasLrc) lrc_ = parseLrc(lrc);
        });
    });
}

void NowPlayingView::refresh() {
    auto& p = Player::get();
    const Song* s = p.current();
    if (!s) {
        title_->setText("尚未播放");
        artist_->setText("到首頁、歌曲庫或電台選一首歌");
        time_->setText("");
        return;
    }
    title_->setText(s->title);
    artist_->setText(s->artist + (s->album.empty() ? "" : "  ·  " + s->album));
    if (shownId_ != s->id) { shownId_ = s->id; loadExtras(s->id); }
    playBtn_->setText(p.loading() ? "載入中" : p.playing() ? "暫停" : "播放");
    modeBtn_->setText(p.mode() == PlayMode::ListLoop ? "列表循環" : p.mode() == PlayMode::RepeatOne ? "單曲循環" : "隨機");
    status_->setText(p.status());
    if (s->isRadio()) time_->setText("直播  " + fmtTime(p.position()));
    else time_->setText(fmtTime(p.position()) + " / " + fmtTime(p.duration()));
    if (!lrc_.empty()) {
        double pos = p.position();
        std::string line;
        for (auto& l : lrc_) { if (l.first <= pos) line = l.second; else break; }
        lyric_->setText(line);
    }
}

void NowPlayingView::draw(NVGcontext* vg, float x, float y, float w, float h,
                          brls::Style style, brls::FrameContext* ctx) {
    long long now = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count();
    if (now - lastTick_ > 250) { lastTick_ = now; refresh(); }
    Box::draw(vg, x, y, w, h, style, ctx);
}
}  // namespace sl
