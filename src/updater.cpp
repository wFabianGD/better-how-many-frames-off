// Keeps the mod up to date from FabianGD's GitHub releases. Written by taiagoglazer for the original
// mod, changed to only ever look at this version and to pick the file for this Geometry Dash version.
//
// Whenever you reach the main menu (at most every 30 minutes) it asks GitHub for the newest release.
// If that's newer than this version, it's downloaded, checked, and put in place of the current file.
// GD loads it the next time it starts. Can be turned off in the mod's settings.
//
// Mods on the Geode Index get their updates from Geode and aren't allowed to do this themselves:
// for a version on the Index, delete this file and the "auto-update" setting.

#include <Geode/Geode.hpp>
#include <Geode/modify/MenuLayer.hpp>
#include <Geode/ui/Notification.hpp>
#include <Geode/utils/async.hpp>
#include <Geode/utils/file.hpp>
#include <Geode/utils/web.hpp>

#if GEODE_COMP_GD_VERSION >= 22091
#include <Geode/utils/crypto.hpp>
#include <asp/fs/fs.hpp>
#else
#include <Geode/utils/hash.hpp>
#endif

#include <chrono>
#include <optional>
#include <string>

using namespace geode::prelude;

namespace {

constexpr auto kLatestRelease = "https://api.github.com/repos/wFabianGD/better-how-many-frames-off/releases/latest";
// Files are only ever downloaded from here.
constexpr std::string_view kDownloads = "https://github.com/wFabianGD/better-how-many-frames-off/releases/download/";
constexpr auto kUserAgent = "better-how-many-frames-off-updater";
constexpr auto kCheckEvery = std::chrono::minutes(30);

// What differs between the two Geometry Dash versions: the end of the file name, as the build
// workflow names them, and a few types.
#if GEODE_COMP_GD_VERSION >= 22091
constexpr auto kFileEnd = "-gd2.2091.geode";
auto seconds(int n) { return asp::Duration::fromSecs(n); }
void removeFile(asp::fs::Path const& path) { (void)asp::fs::remove(path); }
#else
constexpr auto kFileEnd = "-gd2.2081.geode";
auto seconds(int n) { return std::chrono::seconds(n); }
void removeFile(std::filesystem::path const& path) {
    std::error_code ec;
    std::filesystem::remove(path, ec);
}
#endif

struct Release {
    VersionInfo version;
    std::string url;
    std::string sha256;
};

std::optional<VersionInfo> g_installed;  // the version that will load on the next start
bool g_busy = false;

VersionInfo installedVersion() {
    return g_installed.value_or(Mod::get()->getVersion());
}

std::string text(matjson::Value const& json, std::string_view key) {
    auto value = json.get(key);
    if (value.isErr()) return "";
    return value.unwrap().asString().unwrapOr("");
}

Result<Release> readRelease(matjson::Value const& json) {
    std::string tag = text(json, "tag_name");
    auto version = VersionInfo::parse(tag);
    if (version.isErr()) return Err("can't read the version \"{}\"", tag);
    auto assets = json.get("assets");
    if (assets.isErr()) return Err("release {} has no files", tag);

    std::string wanted = fmt::format("{}{}", Mod::get()->getID(), kFileEnd);
    constexpr std::string_view kind = "sha256:";
    for (matjson::Value const& asset : assets.unwrap()) {
        if (text(asset, "name") != wanted) continue;
        std::string url = text(asset, "browser_download_url"), digest = text(asset, "digest");
        if (!url.starts_with(kDownloads)) return Err("unexpected download address");
        if (!digest.starts_with(kind)) return Err("the release has no checksum");
        return Ok(Release{version.unwrap(), url, digest.substr(kind.size())});
    }
    return Err("release {} has no {}", tag, wanted);
}

// Only replaces the mod once the new file has turned out to be complete, the right mod,
// the right version, and made for this GD, Geode and platform.
Result<> install(Release const& release, ByteVector const& data) {
    if (geode::sha256(std::span<uint8_t const>(data)).toString() != release.sha256) return Err("the checksum doesn't match");

    auto mod = Mod::get();
    GEODE_UNWRAP_INTO(auto zip, file::Unzip::create(ByteSpan(data)));
    if (!zip.hasEntry(mod->getMetadata().getBinaryName().view())) return Err("it isn't made for this platform");

    auto temp = mod->getSaveDir() / "update.geode";
    GEODE_UNWRAP(file::writeBinary(temp, data));
    auto info = ModMetadata::createFromGeodeFile(temp);
    removeFile(temp);
    if (info.hasErrors()) return Err("its mod.json can't be read");
    if (info.getID() != mod->getID()) return Err("it's a different mod");
    if (info.getVersion() != release.version) return Err("it's version {}, not {}", info.getVersion(), release.version);
    GEODE_UNWRAP(info.checkTargetVersions());

    // Written next to the old file first and then swapped, so there's never half a file there.
    GEODE_UNWRAP(file::writeBinarySafe(mod->getPackagePath(), data));
    return Ok();
}

void download(Release release) {
    auto request = web::WebRequest().userAgent(kUserAgent).followRedirects(true).timeout(seconds(120));
    async::spawn(request.get(release.url), [release](web::WebResponse response) {
        g_busy = false;
        if (!response.ok()) return log::warn("update: download failed ({})", response.code());
        if (auto res = install(release, response.data()); !res)
            return log::warn("update: kept the current version, {}", res.unwrapErr());
        g_installed = release.version;
        log::info("update: {} is installed and loads on the next start", release.version);
        Notification::create(fmt::format("Better How Many Frames Off? {} is ready. Restart GD to use it.", release.version),
            NotificationIcon::Success, 4.f)->show();
    });
}

void checkForUpdate() {
    static std::optional<std::chrono::steady_clock::time_point> last;
    if (g_busy || !Mod::get()->getSettingValue<bool>("auto-update")) return;
    auto now = std::chrono::steady_clock::now();
    if (last && now - *last < kCheckEvery) return;
    last = now;
    g_busy = true;

    auto request = web::WebRequest().userAgent(kUserAgent).timeout(seconds(20));
    async::spawn(request.get(kLatestRelease), [](web::WebResponse response) {
        g_busy = false;
        if (!response.ok()) return log::info("update: couldn't check ({})", response.code());
        auto json = response.json();
        if (!json) return log::warn("update: couldn't read the answer");
        auto release = readRelease(json.unwrap());
        if (!release) return log::warn("update: {}", release.unwrapErr());
        auto found = release.unwrap();
        // Never goes back to an older version, for example from a test build.
        if (found.version <= installedVersion())
            return log::info("update: up to date ({}, newest release {})", installedVersion(), found.version);
        log::info("update: downloading {}", found.version);
        g_busy = true;
        download(found);
    });
}

}

class $modify(FCUpdateMenu, MenuLayer) {
    bool init() {
        if (!MenuLayer::init()) return false;
        checkForUpdate();
        return true;
    }
};
