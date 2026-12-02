#include "login_activity.hpp"
#include "../api.hpp"
#include "../store.hpp"

namespace sl {

LoginActivity::LoginActivity() {
    server_ = Store::get().server.empty() ? "http://192.168.1.2:58091" : Store::get().server;
    user_ = Store::get().username.empty() ? "admin" : Store::get().username;
}

brls::View* LoginActivity::createContentView() {
    auto* box = new brls::Box(brls::Axis::COLUMN);
    box->setPadding(20, 40, 20, 40);

    auto field = [&](brls::DetailCell*& cell, const char* label, std::string* val, bool secret) {
        cell = new brls::DetailCell();
        cell->setText(label);
        cell->setDetailText(secret ? std::string(val->size(), '*') : *val);
        brls::DetailCell* c = cell;
        cell->registerClickAction([c, label, val, secret](brls::View*) {
            brls::Swkbd::openForText([c, val, secret](std::string t) {
                *val = t;
                c->setDetailText(secret ? std::string(t.size(), '*') : t);
            }, label, "", 128, *val);
            return true;
        });
        box->addView(cell);
    };
    field(serverCell_, "伺服器位址", &server_, false);
    field(userCell_, "帳號", &user_, false);
    field(passCell_, "密碼", &pass_, true);

    auto* btn = new brls::Button();
    btn->setText("登入");
    btn->setMarginTop(20);
    btn->setWidth(240);
    btn->registerClickAction([this](brls::View*) { doLogin(); return true; });
    box->addView(btn);

    msg_ = new brls::Label();
    msg_->setMarginTop(14);
    msg_->setFontSize(18);
    msg_->setText("填入 Songloft 伺服器位址（含埠號，預設 58091）");
    box->addView(msg_);

    auto* frame = new brls::AppletFrame(box);
    frame->setTitle("Songloft — 登入");
    return frame;
}

void LoginActivity::doLogin() {
    if (busy_) return;
    busy_ = true;
    msg_->setText("登入中…");
    auto flag = alive_.flag;
    std::string s = server_, u = user_, p = pass_;
    brls::async([this, flag, s, u, p] {
        std::string err;
        bool ok = Api::get().login(s, u, p, err);
        brls::sync([this, flag, ok, err] {
            if (!*flag) return;
            busy_ = false;
            if (!ok) { msg_->setText("登入失敗：" + err); return; }
            showMain();
        });
    });
}
}  // namespace sl
