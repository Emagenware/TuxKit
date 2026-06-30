#include "tuxkit/TuxKit.hpp"

#include <iostream>
#include <string>
#include <vector>

namespace {

void printUsage() {
    std::cout
        << "tuxkitctl - Linux desktop integration for Wallzer and standalone apps\n\n"
        << "Usage:\n"
        << "  tuxkitctl detect\n"
        << "  tuxkitctl capabilities\n"
        << "  tuxkitctl status\n"
        << "  tuxkitctl set --image <path> [--fit fill|fit|stretch|center]\n"
        << "  tuxkitctl set --image <path> [--kind static|gif|video|web|interactive]\n";
}

std::string argValue(const std::vector<std::string>& args, const std::string& key) {
    for (std::size_t index = 0; index + 1 < args.size(); ++index) {
        if (args[index] == key) {
            return args[index + 1];
        }
    }
    return {};
}

void printEnvironment(const tuxkit::Environment& environment) {
    std::cout << "desktop=" << tuxkit::toString(environment.desktop) << "\n";
    std::cout << "session=" << tuxkit::toString(environment.session) << "\n";
    std::cout << "xdg_current_desktop=" << environment.currentDesktop << "\n";
    std::cout << "desktop_session=" << environment.desktopSession << "\n";
}

void printCapabilities(const tuxkit::Capabilities& capabilities) {
    std::cout << "static_wallpapers=" << (capabilities.staticWallpapers ? "true" : "false") << "\n";
    std::cout << "live_wallpapers=" << (capabilities.liveWallpapers ? "true" : "false") << "\n";
    std::cout << "interactive_wallpapers=" << (capabilities.interactiveWallpapers ? "true" : "false") << "\n";
    std::cout << "desktop_focused_playback=" << (capabilities.desktopFocusedPlayback ? "true" : "false") << "\n";
    std::cout << "multi_monitor=" << (capabilities.multiMonitor ? "true" : "false") << "\n";
    std::cout << "needs_shell_extension_for_live="
              << (capabilities.needsShellExtensionForLive ? "true" : "false") << "\n";
    if (!capabilities.requiredComponents.empty()) {
        std::cout << "required_components:\n";
        for (const std::string& component : capabilities.requiredComponents) {
            std::cout << "  - " << component << "\n";
        }
    }
    if (!capabilities.notes.empty()) {
        std::cout << "notes:\n";
        for (const std::string& note : capabilities.notes) {
            std::cout << "  - " << note << "\n";
        }
    }
}

void printStatus(const tuxkit::WallpaperStatus& status) {
    std::cout << "desktop=" << tuxkit::toString(status.desktop) << "\n";
    std::cout << "active_uri=" << status.activeUri << "\n";
    std::cout << "active_dark_uri=" << status.activeDarkUri << "\n";
    std::cout << "fit=" << status.fit << "\n";
    std::cout << "shell_extension_installed=" << (status.shellExtensionInstalled ? "true" : "false") << "\n";
}

} // namespace

int main(int argc, char** argv) {
    std::vector<std::string> args(argv + 1, argv + argc);
    if (args.empty() || args[0] == "--help" || args[0] == "-h") {
        printUsage();
        return args.empty() ? 1 : 0;
    }

    std::unique_ptr<tuxkit::Backend> backend = tuxkit::TuxKit::createBackend();

    if (args[0] == "detect") {
        printEnvironment(backend->environment());
        return 0;
    }

    if (args[0] == "capabilities") {
        std::cout << "backend=" << backend->name() << "\n";
        printCapabilities(backend->capabilities());
        return 0;
    }

    if (args[0] == "status") {
        std::cout << "backend=" << backend->name() << "\n";
        printStatus(backend->status());
        return 0;
    }

    if (args[0] == "set") {
        std::string image = argValue(args, "--image");
        if (image.empty()) {
            std::cerr << "Missing --image <path>.\n";
            return 2;
        }

        tuxkit::WallpaperRequest request;
        request.source = image;
        if (std::string fit = argValue(args, "--fit"); !fit.empty()) {
            std::optional<tuxkit::WallpaperFit> parsed = tuxkit::parseWallpaperFit(fit);
            if (!parsed) {
                std::cerr << "Unknown fit mode: " << fit << "\n";
                return 2;
            }
            request.fit = *parsed;
        }
        if (std::string kind = argValue(args, "--kind"); !kind.empty()) {
            std::optional<tuxkit::WallpaperKind> parsed = tuxkit::parseWallpaperKind(kind);
            if (!parsed) {
                std::cerr << "Unknown wallpaper kind: " << kind << "\n";
                return 2;
            }
            request.kind = *parsed;
        }

        tuxkit::Result result = backend->applyWallpaper(request);
        if (!result) {
            std::cerr << result.message << "\n";
            return 1;
        }
        if (!result.message.empty()) {
            std::cout << result.message << "\n";
        }
        return 0;
    }

    std::cerr << "Unknown command: " << args[0] << "\n";
    printUsage();
    return 2;
}
