#pragma once
#include "common.hpp"
namespace sl {
void applyTheme(bool dark);
void showMain();  // defined in root_activity.cpp

class LoginActivity : public brls::Activity {
public:
    LoginActivity();
    brls::View* createContentView() override;
private:
    void doLogin();
    std::string server_, user_, pass_;
    brls::DetailCell *serverCell_ = nullptr, *userCell_ = nullptr, *passCell_ = nullptr;
    brls::Label* msg_ = nullptr;
    bool busy_ = false;
    Alive alive_;
};
}  // namespace sl
