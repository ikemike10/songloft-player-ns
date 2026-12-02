#include <borealis.hpp>
#include <curl/curl.h>
#ifdef __SWITCH__
#include <switch.h>
#endif
#include "api.hpp"
#include "player.hpp"
#include "store.hpp"
#include "ui/login_activity.hpp"

int main(int, char**) {
#ifdef __SWITCH__
    socketInitializeDefault();
#endif
    curl_global_init(CURL_GLOBAL_DEFAULT);
    sl::Store::load();

    brls::Logger::setLogLevel(brls::LogLevel::LOG_INFO);
    if (!brls::Application::init()) return EXIT_FAILURE;
    brls::Application::createWindow("Songloft");
    brls::Application::setGlobalQuit(false);
    sl::applyTheme(sl::Store::get().dark);

    sl::Player::get().init();
    sl::Player::get().onChange = [] {};  // views poll the player; hook kept for future use

    if (sl::Api::get().hasSession() && !sl::Store::get().server.empty()) sl::showMain();
    else brls::Application::pushActivity(new sl::LoginActivity());

    while (brls::Application::mainLoop()) {}

    sl::Player::get().shutdown();
    curl_global_cleanup();
#ifdef __SWITCH__
    socketExit();
#endif
    return EXIT_SUCCESS;
}
