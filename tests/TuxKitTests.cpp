#include "tuxkit/TuxKit.hpp"

#include <cassert>
#include <cstdlib>
#include <iostream>

namespace {

void testFileUriEncoding() {
    std::string uri = tuxkit::fileUriForPath("/tmp/Tux Kit/wall.png");
    assert(uri.find("file://") == 0);
    assert(uri.find("Tux%20Kit") != std::string::npos);
}

void testParsers() {
    assert(tuxkit::parseWallpaperFit("cover") == tuxkit::WallpaperFit::Fill);
    assert(tuxkit::parseWallpaperFit("contain") == tuxkit::WallpaperFit::Fit);
    assert(tuxkit::parseWallpaperKind("lua") == tuxkit::WallpaperKind::Interactive);
    assert(!tuxkit::parseWallpaperKind("bad-kind").has_value());
}

void testBackendSelection() {
    tuxkit::Environment environment;
    environment.desktop = tuxkit::DesktopEnvironment::GNOME;
    environment.session = tuxkit::SessionType::Wayland;
    auto backend = tuxkit::TuxKit::createBackend(environment);
    assert(std::string(backend->name()) == "gnome");

    tuxkit::Environment unknown;
    auto unknownBackend = tuxkit::TuxKit::createBackend(unknown);
    assert(std::string(unknownBackend->name()) == "unknown");
}

} // namespace

int main() {
    testFileUriEncoding();
    testParsers();
    testBackendSelection();
    std::cout << "TuxKit tests passed\n";
    return 0;
}
