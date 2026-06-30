#include "tuxkit/TuxKit.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <string_view>

#if defined(TUXKIT_UNIX)
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace tuxkit {
namespace {

std::string getenvString(const char* key) {
    const char* value = std::getenv(key);
    return value ? std::string(value) : std::string();
}

std::string lowercase(std::string value) {
    std::transform(value.begin(), value.end(), value.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return value;
}

bool containsToken(std::string haystack, std::string needle) {
    return lowercase(std::move(haystack)).find(lowercase(std::move(needle))) != std::string::npos;
}

std::filesystem::path homeDirectory() {
    std::string home = getenvString("HOME");
    return home.empty() ? std::filesystem::path() : std::filesystem::path(home);
}

bool commandExists(const std::string& command) {
    std::string path = getenvString("PATH");
    if (path.empty()) {
        path = "/usr/local/bin:/usr/bin:/bin";
    }

    std::stringstream stream(path);
    std::string directory;
    while (std::getline(stream, directory, ':')) {
        std::filesystem::path candidate = std::filesystem::path(directory) / command;
        if (std::filesystem::exists(candidate)) {
            return true;
        }
    }
    return false;
}

struct CommandResult {
    int exitCode = -1;
    std::string output;
};

CommandResult runCommand(const std::vector<std::string>& args) {
    if (args.empty()) {
        return { -1, "No command supplied." };
    }
    if (getenvString("TUXKIT_DRY_RUN") == "1") {
        std::string joined;
        for (const std::string& arg : args) {
            if (!joined.empty()) {
                joined += ' ';
            }
            joined += arg;
        }
        return { 0, joined };
    }

#if defined(TUXKIT_UNIX)
    int pipefd[2];
    if (pipe(pipefd) != 0) {
        return { -1, std::strerror(errno) };
    }

    pid_t pid = fork();
    if (pid < 0) {
        close(pipefd[0]);
        close(pipefd[1]);
        return { -1, std::strerror(errno) };
    }

    if (pid == 0) {
        dup2(pipefd[1], STDOUT_FILENO);
        dup2(pipefd[1], STDERR_FILENO);
        close(pipefd[0]);
        close(pipefd[1]);

        std::vector<char*> argv;
        argv.reserve(args.size() + 1);
        for (const std::string& arg : args) {
            argv.push_back(const_cast<char*>(arg.c_str()));
        }
        argv.push_back(nullptr);
        execvp(argv[0], argv.data());
        _exit(127);
    }

    close(pipefd[1]);
    std::array<char, 4096> buffer {};
    std::string output;
    ssize_t count = 0;
    while ((count = read(pipefd[0], buffer.data(), buffer.size())) > 0) {
        output.append(buffer.data(), static_cast<std::size_t>(count));
    }
    close(pipefd[0]);

    int status = 0;
    waitpid(pid, &status, 0);
    int exitCode = WIFEXITED(status) ? WEXITSTATUS(status) : -1;
    return { exitCode, output };
#else
    return { -1, "Process execution is only implemented for Unix-like systems." };
#endif
}

std::string trimGSettingsValue(std::string value) {
    while (!value.empty() && (value.back() == '\n' || value.back() == '\r' || value.back() == ' ')) {
        value.pop_back();
    }
    if (value.size() >= 2 && value.front() == '\'' && value.back() == '\'') {
        value = value.substr(1, value.size() - 2);
    }
    return value;
}

Result gsettingsSet(const std::string& schema, const std::string& key, const std::string& value) {
    if (!commandExists("gsettings")) {
        return Result::failure("gsettings is not installed. Install GLib/GIO tools for GNOME wallpaper support.");
    }
    CommandResult result = runCommand({ "gsettings", "set", schema, key, value });
    if (result.exitCode != 0) {
        return Result::failure("gsettings failed while setting " + schema + "." + key + ": " + result.output);
    }
    return Result::success();
}

std::string gsettingsGet(const std::string& schema, const std::string& key) {
    if (!commandExists("gsettings")) {
        return {};
    }
    CommandResult result = runCommand({ "gsettings", "get", schema, key });
    if (result.exitCode != 0) {
        return {};
    }
    return trimGSettingsValue(result.output);
}

std::string gnomePictureOption(WallpaperFit fit) {
    switch (fit) {
        case WallpaperFit::Fill:
            return "zoom";
        case WallpaperFit::Fit:
            return "scaled";
        case WallpaperFit::Stretch:
            return "stretched";
        case WallpaperFit::Center:
            return "centered";
    }
    return "zoom";
}

bool shellExtensionInstalled() {
    constexpr std::string_view extensionId = "tuxkit@emagenware.com";
    std::vector<std::filesystem::path> roots;
    std::filesystem::path home = homeDirectory();
    if (!home.empty()) {
        roots.push_back(home / ".local/share/gnome-shell/extensions" / extensionId);
    }
    roots.emplace_back("/usr/share/gnome-shell/extensions/tuxkit@emagenware.com");

    return std::any_of(roots.begin(), roots.end(), [](const std::filesystem::path& path) {
        return std::filesystem::exists(path / "metadata.json");
    });
}

std::filesystem::path runtimeStatePath() {
    std::string runtime = getenvString("XDG_RUNTIME_DIR");
    std::filesystem::path root = runtime.empty()
        ? std::filesystem::temp_directory_path()
        : std::filesystem::path(runtime);
    return root / "tuxkit" / "state.ini";
}

Result writeGnomeLiveState(const WallpaperRequest& request) {
    std::filesystem::path absolute = std::filesystem::absolute(request.source);
    std::filesystem::path statePath = runtimeStatePath();
    std::error_code error;
    std::filesystem::create_directories(statePath.parent_path(), error);
    if (error) {
        return Result::failure("Could not create TuxKit runtime directory: " + error.message());
    }

    std::ofstream file(statePath);
    if (!file) {
        return Result::failure("Could not write TuxKit live state file: " + statePath.string());
    }
    file << "image=" << absolute.string() << "\n";
    file << "kind=" << toString(request.kind) << "\n";
    file << "fit=" << toString(request.fit) << "\n";
    file << "dim=0.0\n";
    return Result::success("TuxKit live state updated. GNOME Shell extension will pick it up.");
}

class UnknownBackend final : public Backend {
public:
    explicit UnknownBackend(Environment environment)
        : environment_(std::move(environment)) {}

    const char* name() const override { return "unknown"; }
    Environment environment() const override { return environment_; }
    Capabilities capabilities() const override {
        Capabilities result;
        result.notes.push_back("No supported Linux desktop backend was detected.");
        result.requiredComponents.push_back("GNOME Shell 45+ for the current TuxKit backend");
        return result;
    }
    WallpaperStatus status() const override {
        WallpaperStatus status;
        status.desktop = environment_.desktop;
        return status;
    }
    Result applyWallpaper(const WallpaperRequest&) override {
        return Result::failure("TuxKit could not detect a supported desktop backend.");
    }

private:
    Environment environment_;
};

class GnomeBackend final : public Backend {
public:
    explicit GnomeBackend(Environment environment)
        : environment_(std::move(environment)) {}

    const char* name() const override { return "gnome"; }
    Environment environment() const override { return environment_; }

    Capabilities capabilities() const override {
        Capabilities result;
        result.staticWallpapers = commandExists("gsettings");
        result.liveWallpapers = shellExtensionInstalled();
        result.interactiveWallpapers = shellExtensionInstalled();
        result.desktopFocusedPlayback = shellExtensionInstalled();
        result.multiMonitor = shellExtensionInstalled();
        result.needsShellExtensionForLive = true;
        result.requiredComponents = {
            "C++20 TuxKit core",
            "gsettings from GLib/GIO",
            "GNOME Shell extension written in GJS for Wayland-safe live surfaces",
            "GStreamer or libmpv renderer component for video and GIF playback",
        };
        if (!shellExtensionInstalled()) {
            result.notes.push_back("Static wallpapers work through GNOME settings. Live, video, and interactive wallpapers need the TuxKit GNOME Shell extension.");
        }
        if (environment_.isWayland()) {
            result.notes.push_back("GNOME Wayland does not allow normal apps to own the desktop layer; compositor integration must happen through a Shell extension.");
        }
        return result;
    }

    WallpaperStatus status() const override {
        WallpaperStatus status;
        status.desktop = DesktopEnvironment::GNOME;
        status.activeUri = gsettingsGet("org.gnome.desktop.background", "picture-uri");
        status.activeDarkUri = gsettingsGet("org.gnome.desktop.background", "picture-uri-dark");
        status.fit = gsettingsGet("org.gnome.desktop.background", "picture-options");
        status.shellExtensionInstalled = shellExtensionInstalled();
        return status;
    }

    Result applyWallpaper(const WallpaperRequest& request) override {
        if (request.source.empty()) {
            return Result::failure("No wallpaper source was provided.");
        }

        if (request.kind != WallpaperKind::StaticImage) {
            if (!shellExtensionInstalled()) {
                return Result::failure("Live wallpaper requested, but the TuxKit GNOME Shell extension is not installed.");
            }
            return writeGnomeLiveState(request);
        }

        std::filesystem::path absolute = std::filesystem::absolute(request.source);
        if (!std::filesystem::exists(absolute)) {
            return Result::failure("Wallpaper file does not exist: " + absolute.string());
        }

        const std::string uri = fileUriForPath(absolute);
        const std::string option = gnomePictureOption(request.fit);
        std::vector<Result> results;
        results.push_back(gsettingsSet("org.gnome.desktop.background", "picture-uri", uri));
        if (request.applyDarkVariant) {
            results.push_back(gsettingsSet("org.gnome.desktop.background", "picture-uri-dark", uri));
        }
        results.push_back(gsettingsSet("org.gnome.desktop.background", "picture-options", option));
        if (request.applyLockScreen) {
            results.push_back(gsettingsSet("org.gnome.desktop.screensaver", "picture-uri", uri));
        }

        for (const Result& result : results) {
            if (!result.ok) {
                return result;
            }
        }
        return Result::success("GNOME wallpaper applied.");
    }

private:
    Environment environment_;
};

} // namespace

Result Result::success(std::string message) {
    return { true, std::move(message) };
}

Result Result::failure(std::string message) {
    return { false, std::move(message) };
}

Environment TuxKit::detectEnvironment() {
    Environment environment;
    environment.currentDesktop = getenvString("XDG_CURRENT_DESKTOP");
    environment.desktopSession = getenvString("DESKTOP_SESSION");
    environment.shellVersion = getenvString("GNOME_SHELL_SESSION_MODE");

    std::string session = lowercase(getenvString("XDG_SESSION_TYPE"));
    if (session == "wayland") {
        environment.session = SessionType::Wayland;
    } else if (session == "x11") {
        environment.session = SessionType::X11;
    }

    if (containsToken(environment.currentDesktop, "gnome") ||
        containsToken(environment.desktopSession, "gnome") ||
        !getenvString("GNOME_DESKTOP_SESSION_ID").empty()) {
        environment.desktop = DesktopEnvironment::GNOME;
    }
    return environment;
}

std::unique_ptr<Backend> TuxKit::createBackend() {
    return createBackend(detectEnvironment());
}

std::unique_ptr<Backend> TuxKit::createBackend(Environment environment) {
    if (environment.desktop == DesktopEnvironment::GNOME) {
        return std::make_unique<GnomeBackend>(std::move(environment));
    }
    return std::make_unique<UnknownBackend>(std::move(environment));
}

std::string toString(DesktopEnvironment value) {
    switch (value) {
        case DesktopEnvironment::GNOME:
            return "gnome";
        case DesktopEnvironment::Unknown:
            return "unknown";
    }
    return "unknown";
}

std::string toString(SessionType value) {
    switch (value) {
        case SessionType::X11:
            return "x11";
        case SessionType::Wayland:
            return "wayland";
        case SessionType::Unknown:
            return "unknown";
    }
    return "unknown";
}

std::string toString(WallpaperKind value) {
    switch (value) {
        case WallpaperKind::StaticImage:
            return "static";
        case WallpaperKind::Gif:
            return "gif";
        case WallpaperKind::Video:
            return "video";
        case WallpaperKind::Web:
            return "web";
        case WallpaperKind::Interactive:
            return "interactive";
    }
    return "static";
}

std::string toString(WallpaperFit value) {
    switch (value) {
        case WallpaperFit::Fill:
            return "fill";
        case WallpaperFit::Fit:
            return "fit";
        case WallpaperFit::Stretch:
            return "stretch";
        case WallpaperFit::Center:
            return "center";
    }
    return "fill";
}

std::optional<WallpaperFit> parseWallpaperFit(std::string value) {
    value = lowercase(std::move(value));
    if (value == "fill" || value == "zoom" || value == "cover") {
        return WallpaperFit::Fill;
    }
    if (value == "fit" || value == "scaled" || value == "contain") {
        return WallpaperFit::Fit;
    }
    if (value == "stretch" || value == "stretched") {
        return WallpaperFit::Stretch;
    }
    if (value == "center" || value == "centered") {
        return WallpaperFit::Center;
    }
    return std::nullopt;
}

std::optional<WallpaperKind> parseWallpaperKind(std::string value) {
    value = lowercase(std::move(value));
    if (value == "static" || value == "image" || value == "png" || value == "jpg") {
        return WallpaperKind::StaticImage;
    }
    if (value == "gif") {
        return WallpaperKind::Gif;
    }
    if (value == "video" || value == "mp4") {
        return WallpaperKind::Video;
    }
    if (value == "web" || value == "html") {
        return WallpaperKind::Web;
    }
    if (value == "interactive" || value == "lua") {
        return WallpaperKind::Interactive;
    }
    return std::nullopt;
}

std::string fileUriForPath(const std::filesystem::path& path) {
    std::string input = std::filesystem::absolute(path).generic_string();
    std::ostringstream output;
    output << "file://";
    constexpr std::string_view safe = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-._~/";
    constexpr char hex[] = "0123456789ABCDEF";
    for (unsigned char c : input) {
        if (safe.find(static_cast<char>(c)) != std::string_view::npos) {
            output << static_cast<char>(c);
        } else {
            output << '%' << hex[(c >> 4) & 0x0F] << hex[c & 0x0F];
        }
    }
    return output.str();
}

} // namespace tuxkit
