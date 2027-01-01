#include "texturePackDownload.h"

#include "updater.h"
#include "userData.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <thread>
#include <vector>

namespace {

namespace fs = std::filesystem;

// The pack published: its file name (game and version), where it is and its
// exact size. A new version: change these three; the old file is removed when
// the new one arrives (every file of the same prefix, "nayo_NewNightmare*.texture")
const char* const kPackName = "nayo_NewNightmareV4.texture";
const char* const kPackPrefix = "nayo_NewNightmare";
const char* const kPackUrl = "https://drive.usercontent.google.com/download?id=1xpsPJef9XvaFruz6uMA2UMLIwaoqUr-a&export=download&confirm=t";
const uint64_t kPackSize = 1243170320;

std::atomic<int> s_state{ -1 };  // -1: look at UserData
std::atomic<bool> s_running{ false };
std::thread s_thread;

fs::path userData()
{
    return fs::u8path(userDataFolder());
}

fs::path packPath()
{
    return userData() / kPackName;
}

fs::path partPath()
{
    return userData() / (std::string(kPackName) + ".part");
}

// The file arrived whole: its size, and a ZIP (a page of the server would not be)
bool wholePack(const fs::path& path)
{
    std::error_code error;
    if (fs::file_size(path, error) != kPackSize || error)
        return false;
    std::ifstream file(path, std::ios::binary);
    char magic[4] = {};
    file.read(magic, 4);
    return file && magic[0] == 'P' && magic[1] == 'K' && magic[2] == 3 && magic[3] == 4;
}

// The older versions of the pack in UserData
std::vector<fs::path> olderPacks()
{
    std::vector<fs::path> found;
    std::error_code error;
    for (fs::directory_iterator it(userData(), error), end; !error && it != end; it.increment(error)) {
        const std::string name = it->path().filename().u8string();
        if (name != kPackName && name.rfind(kPackPrefix, 0) == 0 && it->path().extension() == ".texture")
            found.push_back(it->path());
    }
    return found;
}

void finish(PackState state)
{
    s_state = int(state);
    s_running = false;
}

void downloadThread()
{
    std::error_code error;
    fs::remove(partPath(), error);
    if (!launcherDownload(kPackUrl, partPath(), 3600) || !wholePack(partPath())) {
        fs::remove(partPath(), error);
        finish(PackState::Failed);
        return;
    }
    fs::rename(partPath(), packPath(), error);
    if (error) {
        fs::remove(partPath(), error);
        finish(PackState::Failed);
        return;
    }
    // Older versions of the pack
    for (const fs::path& older : olderPacks())
        fs::remove(older, error);
    finish(PackState::Installed);
}

} // namespace

PackState texturePackState()
{
    if (s_running)
        return PackState::Downloading;
    if (s_state == int(PackState::Failed))
        return PackState::Failed;
    std::error_code error;
    if (fs::exists(packPath(), error))
        return PackState::Installed;
    // Looked at again only now and then: the panel asks every frame
    static auto lastLook = std::chrono::steady_clock::time_point();
    static bool older = false;
    const auto now = std::chrono::steady_clock::now();
    if (now - lastLook > std::chrono::seconds(1)) {
        lastLook = now;
        older = !olderPacks().empty();
    }
    return older ? PackState::Older : PackState::Missing;
}

int texturePackProgress()
{
    std::error_code error;
    const uint64_t size = fs::file_size(partPath(), error);
    return error ? 0 : int(std::min<uint64_t>(size * 100 / kPackSize, 100));
}

int texturePackMegabytes()
{
    return int((kPackSize + 500000) / 1000000);
}

void texturePackStartDownload()
{
    bool expected = false;
    if (!s_running.compare_exchange_strong(expected, true))
        return;
    s_state = int(PackState::Downloading);
    if (s_thread.joinable())
        s_thread.join();
    s_thread = std::thread(downloadThread);
}

void texturePackRemove()
{
    if (s_running)
        return;
    std::error_code error;
    fs::remove(packPath(), error);
    for (const fs::path& older : olderPacks())
        fs::remove(older, error);
    s_state = -1;
}

void texturePackShutdown()
{
    // curl keeps going until it ends: the launcher does not wait for it
    if (s_thread.joinable())
        s_thread.detach();
}
