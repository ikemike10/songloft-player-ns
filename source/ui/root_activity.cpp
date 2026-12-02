#include <borealis.hpp>
#include "common.hpp"
#include "login_activity.hpp"
#include "now_playing.hpp"
#include "playlists_tab.hpp"
#include "settings_tab.hpp"
#include "song_list.hpp"

namespace sl {

class RootActivity : public brls::Activity {
public:
    brls::View* createContentView() override {
        auto* tabs = new brls::TabFrame();
        tabs->setTitle("Songloft");
        tabs->addTab("首頁", [] { return new PlaylistsTab(false); });
        tabs->addTab("歌曲庫", [] {
            SongListView::Source s; s.toolbar = true;
            return new SongListView(s);
        });
        tabs->addTab("電台", [] { return new PlaylistsTab(true); });
        tabs->addSeparator();
        tabs->addTab("正在播放", [] { return new NowPlayingView(); });
        tabs->addTab("設定", [] { return new SettingsTab(); });
        addPlayerActions(tabs);
        return tabs;
    }
};

void showMain() {
    brls::Application::clearActivities();
    brls::Application::pushActivity(new RootActivity());
}
}  // namespace sl
