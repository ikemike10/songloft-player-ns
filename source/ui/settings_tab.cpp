#include "settings_tab.hpp"
#include "../api.hpp"
#include "../store.hpp"
#include "login_activity.hpp"

namespace sl {

void applyTheme(bool dark) {
    brls::Application::getPlatform()->setThemeVariant(dark ? brls::ThemeVariant::DARK : brls::ThemeVariant::LIGHT);
}

SettingsTab::SettingsTab() {
    auto* box = new brls::Box(brls::Axis::COLUMN);
    auto& st = Store::get();

    auto* h1 = new brls::HeaderCell(); h1->setTitle("帳號"); box->addView(h1);
    auto* srv = new brls::DetailCell(); srv->setText("伺服器"); srv->setDetailText(st.server); box->addView(srv);
    auto* usr = new brls::DetailCell(); usr->setText("使用者"); usr->setDetailText(st.username); box->addView(usr);

    auto* h2 = new brls::HeaderCell(); h2->setTitle("播放設定"); box->addView(h2);
    auto* q = new brls::SelectorCell();
    int qi = st.quality == 128 ? 0 : st.quality == 320 ? 2 : 1;
    q->init("音質（伺服器轉 MP3）", {"128 kbps", "192 kbps", "320 kbps"}, qi, [](int i) {
        Store::get().quality = i == 0 ? 128 : i == 2 ? 320 : 192;
        Store::save();
    });
    box->addView(q);

    auto* h3 = new brls::HeaderCell(); h3->setTitle("外觀與連線"); box->addView(h3);
    auto* dark = new brls::BooleanCell();
    dark->init("深色主題", st.dark, [](bool on) { Store::get().dark = on; Store::save(); applyTheme(on); });
    box->addView(dark);
    auto* tls = new brls::BooleanCell();
    tls->init("驗證 HTTPS 憑證（自簽憑證請關閉）", st.verifyTls, [](bool on) { Store::get().verifyTls = on; Store::save(); });
    box->addView(tls);

    auto* out = new brls::DetailCell();
    out->setText("登出");
    out->registerClickAction([](brls::View*) {
        brls::async([] {
            Player::get().shutdown();
            Api::get().logout();
            brls::sync([] {
                brls::Application::clearActivities();
                brls::Application::pushActivity(new LoginActivity());
            });
        });
        return true;
    });
    box->addView(out);
    setContentView(box);
}
}  // namespace sl
