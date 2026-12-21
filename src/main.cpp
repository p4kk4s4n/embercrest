#include <cstdlib>
#include <cstring>
#include <iostream>

#if defined(PLATFORM_WEB)
    #include <emscripten/emscripten.h>
#endif

#include "core/GameApp.hpp"

namespace {
#if defined(PLATFORM_WEB)
void WebMainLoop(void* userData) {
    auto* app = static_cast<ec::GameApp*>(userData);
    app->UpdateDrawFrame();
}
#endif
} // namespace

int main(int argc, char** argv) {
    ec::LaunchOptions opts{};

    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--mobile") == 0) {
            opts.tier = ec::GraphicsTier::MobileWebBalanced;
        } else if (std::strcmp(argv[i], "--desktop") == 0) {
            opts.tier = ec::GraphicsTier::DesktopHigh;
        } else if (std::strcmp(argv[i], "--class") == 0 && i + 1 < argc) {
            opts.initialClass = std::atoi(argv[++i]);
        } else if (std::strcmp(argv[i], "--skip-prologue") == 0) {
            opts.skipPrologue = true;
        } else if (std::strcmp(argv[i], "--host") == 0) {
            opts.startHost = true;
            if (i + 1 < argc && argv[i + 1][0] != '-') {
                opts.port = static_cast<uint16_t>(std::atoi(argv[++i]));
            }
        } else if (std::strcmp(argv[i], "--join") == 0) {
            opts.startClient = true;
            if (i + 1 < argc && argv[i + 1][0] != '-') opts.hostIp = argv[++i];
            if (i + 1 < argc && argv[i + 1][0] != '-') opts.port = static_cast<uint16_t>(std::atoi(argv[++i]));
        } else if (std::strcmp(argv[i], "--smoke-frames") == 0 && i + 1 < argc) {
            opts.smokeFrames = std::atoi(argv[++i]);
        } else if (std::strcmp(argv[i], "--help") == 0) {
            std::cout << ec::APP_TITLE << " v" << ec::APP_VERSION << "\n"
                      << "Usage: embercrest [--desktop|--mobile] [--class 0..5] [--skip-prologue] [--host [port]] [--join <ip> [port]] [--smoke-frames N]\n";
            return 0;
        }
    }

    ec::GameApp app;
    if (!app.Init(opts)) {
        return 1;
    }

#if defined(PLATFORM_WEB)
    emscripten_set_main_loop_arg(WebMainLoop, &app, 0, 1);
#else
    while (!WindowShouldClose() && !app.ShouldQuit()) {
        app.UpdateDrawFrame();
    }
#endif

    app.Shutdown();
    return 0;
}
