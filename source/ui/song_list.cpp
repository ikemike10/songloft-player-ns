#include "song_list.hpp"

namespace sl {

SongListView::SongListView(Source src) : src_(std::move(src)) {
    setAxis(brls::Axis::COLUMN);
    setGrow(1.0f);

    if (src_.toolbar) {
        auto* bar = new brls::Box(brls::Axis::ROW);
        bar->setMargins(0, 0, 8, 0);
        auto* search = new brls::Button();
        search->setText("搜尋");
        search->setMarginRight(12);
        search->registerClickAction([this](brls::View*) {
            brls::Swkbd::openForText([this](std::string t) { src_.keyword = t; reload(); },
                                     "搜尋歌曲", "標題 / 歌手 / 專輯", 64, src_.keyword);
            return true;
        });
        auto* typeBtn = new brls::Button();
        typeBtn->setText("類型：全部");
        typeBtn->registerClickAction([this, typeBtn](brls::View*) {
            static const char* types[] = {"", "local", "remote"};
            static const char* names[] = {"類型：全部", "類型：本地", "類型：網路"};
            int cur = 0;
            for (int i = 0; i < 3; ++i) if (src_.type == types[i]) cur = i;
            cur = (cur + 1) % 3;
            src_.type = types[cur];
            typeBtn->setText(names[cur]);
            reload();
            return true;
        });
        bar->addView(search);
        bar->addView(typeBtn);
        addView(bar);
    }

    info_ = new brls::Label();
    info_->setFontSize(16);
    info_->setMarginBottom(6);
    addView(info_);

    scroll_ = new brls::ScrollingFrame();
    scroll_->setGrow(1.0f);
    list_ = new brls::Box(brls::Axis::COLUMN);
    scroll_->setContentView(list_);
    addView(scroll_);

    // X = play everything from the top
    registerAction("全部播放", brls::BUTTON_X, [this](brls::View*) {
        if (!songs_.empty()) {
            std::vector<Song> q;
            for (auto& s : songs_) if (!s.isRadio() || src_.type == "radio" || src_.playlistId) q.push_back(s);
            Player::get().setQueue(q, 0, src_.playlistId ? "playlist" : "",
                                   src_.playlistId ? std::to_string(src_.playlistId) : "");
        }
        return true;
    });
    addPlayerActions(this);
    reload();
}

void SongListView::reload() {
    songs_.clear();
    total_ = 0;
    list_->clearViews();
    moreCell_ = nullptr;
    loadMore();
}

void SongListView::addRow(const Song& s, int idx) {
    auto* cell = new brls::DetailCell();
    cell->setText(s.title.empty() ? "(未命名)" : s.title);
    std::string d = s.artist;
    if (!s.isRadio() && s.duration > 0) d += (d.empty() ? "" : "  ·  ") + fmtTime(s.duration);
    if (s.isRadio()) d += (d.empty() ? "" : "  ·  ") + std::string("電台");
    cell->setDetailText(d);
    cell->registerClickAction([this, idx](brls::View*) {
        Player::get().setQueue(songs_, idx, src_.playlistId ? "playlist" : "",
                               src_.playlistId ? std::to_string(src_.playlistId) : "");
        return true;
    });
    list_->addView(cell);
}

void SongListView::loadMore() {
    if (loading_) return;
    loading_ = true;
    int offset = (int)songs_.size();
    Source src = src_;
    auto flag = alive_.flag;
    info_->setText(offset == 0 ? "載入中…" : info_->getFullText());

    brls::async([this, flag, src, offset] {
        Page<Song> page;
        std::string err;
        bool ok = src.playlistId
            ? Api::get().playlistSongs(src.playlistId, offset, 30, src.keyword, page, err)
            : [&] { SongQuery q; q.type = src.type; q.keyword = src.keyword; q.offset = offset; q.limit = 30;
                    return Api::get().songs(q, page, err); }();
        brls::sync([this, flag, ok, page, err, offset] {
            if (!*flag) return;
            loading_ = false;
            if (!ok) { info_->setText("載入失敗：" + err); return; }
            if (moreCell_) { list_->removeView(moreCell_); moreCell_ = nullptr; }
            total_ = page.total;
            for (auto& s : page.items) { songs_.push_back(s); addRow(s, (int)songs_.size() - 1); }
            info_->setText("共 " + std::to_string(total_) + " 首    X：全部播放    Y：播放/暫停    L/R：切歌");
            if ((int)songs_.size() < total_ && !page.items.empty()) {
                moreCell_ = new brls::DetailCell();
                moreCell_->setText("載入更多…");
                moreCell_->setDetailText(std::to_string(songs_.size()) + " / " + std::to_string(total_));
                moreCell_->registerClickAction([this](brls::View*) { loadMore(); return true; });
                list_->addView(moreCell_);
            }
            if (songs_.empty()) info_->setText("沒有歌曲");
        });
    });
}
}  // namespace sl
