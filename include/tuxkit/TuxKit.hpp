#pragma once

#include <filesystem>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace tuxkit {

enum class DesktopEnvironment {
    Unknown,
    GNOME,
};

enum class SessionType {
    Unknown,
    X11,
    Wayland,
};

enum class WallpaperKind {
    StaticImage,
    Gif,
    Video,
    Web,
    Interactive,
};

enum class WallpaperFit {
    Fill,
    Fit,
    Stretch,
    Center,
};

struct Result {
    bool ok = false;
    std::string message;

    static Result success(std::string message = {});
    static Result failure(std::string message);
    explicit operator bool() const { return ok; }
};

struct Environment {
    DesktopEnvironment desktop = DesktopEnvironment::Unknown;
    SessionType session = SessionType::Unknown;
    std::string currentDesktop;
    std::string desktopSession;
    std::string shellVersion;

    [[nodiscard]] bool isGNOME() const { return desktop == DesktopEnvironment::GNOME; }
    [[nodiscard]] bool isWayland() const { return session == SessionType::Wayland; }
    [[nodiscard]] bool isX11() const { return session == SessionType::X11; }
};

struct Capabilities {
    bool staticWallpapers = false;
    bool liveWallpapers = false;
    bool interactiveWallpapers = false;
    bool desktopFocusedPlayback = false;
    bool multiMonitor = false;
    bool needsShellExtensionForLive = false;
    std::vector<std::string> requiredComponents;
    std::vector<std::string> notes;
};

struct WallpaperRequest {
    WallpaperKind kind = WallpaperKind::StaticImage;
    WallpaperFit fit = WallpaperFit::Fill;
    std::filesystem::path source;
    bool applyDarkVariant = true;
    bool applyLockScreen = true;
    std::map<std::string, std::string> metadata;
};

struct WallpaperStatus {
    DesktopEnvironment desktop = DesktopEnvironment::Unknown;
    std::string activeUri;
    std::string activeDarkUri;
    std::string fit;
    bool shellExtensionInstalled = false;
};

class Backend {
public:
    virtual ~Backend() = default;

    [[nodiscard]] virtual const char* name() const = 0;
    [[nodiscard]] virtual Environment environment() const = 0;
    [[nodiscard]] virtual Capabilities capabilities() const = 0;
    [[nodiscard]] virtual WallpaperStatus status() const = 0;

    virtual Result applyWallpaper(const WallpaperRequest& request) = 0;
};

class TuxKit {
public:
    [[nodiscard]] static Environment detectEnvironment();
    [[nodiscard]] static std::unique_ptr<Backend> createBackend();
    [[nodiscard]] static std::unique_ptr<Backend> createBackend(Environment environment);
};

[[nodiscard]] std::string toString(DesktopEnvironment value);
[[nodiscard]] std::string toString(SessionType value);
[[nodiscard]] std::string toString(WallpaperKind value);
[[nodiscard]] std::string toString(WallpaperFit value);
[[nodiscard]] std::optional<WallpaperFit> parseWallpaperFit(std::string value);
[[nodiscard]] std::optional<WallpaperKind> parseWallpaperKind(std::string value);
[[nodiscard]] std::string fileUriForPath(const std::filesystem::path& path);

} // namespace tuxkit
