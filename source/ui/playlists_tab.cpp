#include "playlists_tab.hpp"
#include "song_list.hpp"

namespace sl {

PlaylistsTab::PlaylistsTab(bool radio) : radio_(radio) {
    setAxis(brls::Axis::COLUMN);
    setGrow(1.0f);
    info_ = new brls::Label();
    info_->setFontSize(16);
    info_->setMarginBottom(6);
    addView(info_);
    auto* scroll = new brls::ScrollingFrame();
    scroll->setGrow(1.0f);
    list_ = new brls::Box(brls::Axis::COLUMN);
    scroll->setContentView(list_);
    addView(scroll);
    addPlayerActions(this);
    registerAction("重新整理", brls::BUTTON_X, [this](brls::View*) { load(); return true; });
    load();
}

void PlaylistsTab::load() {
    info_->setText("載入中…");
    list_->clearViews();
    auto flag = alive_.flag;
    bool radio = radio_;
    brls::async([this, flag, radio] {
        Page<Playlist> page;
        std::string err;
        bool ok = Api::get().playlists(radio ? "radio" : "normal", 0, 200, page, err);
        brls::sync([this, flag, ok, page, err] {
            if (!*flag) return;
            if (!ok) { info_->setText("載入失敗：" + err); return; }
            info_->setText(page.items.empty() ? "沒有項目" : "A：開啟    X：重新整理");
            for (auto& p : page.items) {
                auto* cell = new brls::DetailCell();
                cell->setText((p.pinned ? "★ " : "") + p.name);
                cell->setDetailText(std::to_string(p.songCount) + " 首");
                long long id = p.id; std::string name = p.name;
                cell->registerClickAction([id, name](brls::View*) {
                    SongListView::Source s; s.playlistId = id;
                    auto* frame = new brls::AppletFrame(new SongListView(s));
                    frame->setTitle(name);
                    pushPage(frame);
                    return true;
                });
                list_->addView(cell);
            }
        });
    });
}
}  // namespace sl
