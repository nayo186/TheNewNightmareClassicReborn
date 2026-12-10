// Updates from GitHub's releases (see updater.h)

#include "updater.h"

#include "gameFolder.h"
#include "userData.h"
#if defined(__ANDROID__)
#include "androidJava.h"
#endif

#include <SDL3/SDL.h>

#include <atomic>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <sstream>
#include <thread>
#include <utility>
#include <vector>

#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#endif

namespace fs = std::filesystem;

#ifndef NEWNIGHTMARE_VERSION
#define NEWNIGHTMARE_VERSION "dev"
#endif

namespace {

#define REPOSITORY "nayo186/TheNewNightmareClassicReborn"
// The releases, newest first (/releases/latest leaves out the pre-releases,
// and the alphas are)
const char* const kReleasesUrl = "https://api.github.com/repos/" REPOSITORY "/releases?per_page=1";
const char* const kDownloadUrl = "https://github.com/" REPOSITORY "/releases/download/";
const char* const kPackageStart = "NewNightmareClassicReborn-";
#ifdef _WIN32
const char* const kPackageEnd = "-windows-x64.zip";
const char* const kLauncherFile = "Launcher.exe";
const char* const kGameFile = "NewNightmare.exe";
#elif defined(__ANDROID__)
// The app itself, handed to Android's installer
const char* const kPackageEnd = "-android.apk";
#elif defined(__APPLE__)
// One package for Apple Silicon and Intel; a .tar.gz, as on Linux
const char* const kPackageEnd = "-macos.tar.gz";
const char* const kLauncherFile = "Launcher";
const char* const kGameFile = "NewNightmare";
#else
// A .tar.gz keeps the programs' "executable" mark (a .zip loses it)
const char* const kPackageEnd = "-linux-x64.tar.gz";
const char* const kLauncherFile = "Launcher";
const char* const kGameFile = "NewNightmare";
#endif
const char* const kUpdateFolder = "Update";
#if !defined(__ANDROID__)
const char* const kUserDataName = "UserData";
#endif

std::atomic<int> s_state{ int(UpdateState::Idle) };
std::atomic<bool> s_replacing{ false };
std::mutex s_mutex;
std::string s_latestVersion;  // under s_mutex

fs::path updateFolder()
{
#if defined(__ANDROID__)
    // The app's own folder (the program's cannot be written)
    return fs::u8path(userDataFolder()) / kUpdateFolder;
#else
    return fs::u8path(programFolder()) / kUpdateFolder;
#endif
}

// --- Versions: "0.1.0-alpha.1" < "0.1.0-alpha.2" < "0.1.0-beta.1" < "0.1.0" ---

std::vector<std::string> splitDots(const std::string& text)
{
    std::vector<std::string> parts;
    std::stringstream stream(text);
    std::string part;
    while (std::getline(stream, part, '.'))
        parts.push_back(part);
    return parts;
}

bool isNumber(const std::string& text)
{
    if (text.empty())
        return false;
    for (char c : text)
        if (!std::isdigit(static_cast<unsigned char>(c)))
            return false;
    return true;
}

// <0, 0 or >0 as a is older, the same or newer than b; parts by dots,
// numbers as numbers, words as words
int compareParts(const std::string& a, const std::string& b)
{
    const std::vector<std::string> partsA = splitDots(a), partsB = splitDots(b);
    for (size_t i = 0; i < partsA.size() && i < partsB.size(); i++) {
        if (isNumber(partsA[i]) && isNumber(partsB[i])) {
            const long numberA = std::atol(partsA[i].c_str()), numberB = std::atol(partsB[i].c_str());
            if (numberA != numberB)
                return numberA < numberB ? -1 : 1;
        } else if (partsA[i] != partsB[i])
            return partsA[i] < partsB[i] ? -1 : 1;
    }
    return int(partsA.size()) - int(partsB.size());
}

// A version without "-alpha.N" or "-beta.N" is newer than those
int compareVersions(const std::string& a, const std::string& b)
{
    const size_t dashA = a.find('-'), dashB = b.find('-');
    const int numbers = compareParts(a.substr(0, dashA), b.substr(0, dashB));
    if (numbers != 0)
        return numbers;
    if (dashA == std::string::npos || dashB == std::string::npos)
        return (dashA == std::string::npos ? 1 : 0) - (dashB == std::string::npos ? 1 : 0);
    return compareParts(a.substr(dashA + 1), b.substr(dashB + 1));
}

#if !defined(__ANDROID__)
// --- curl and tar of Windows, without a window ---

int runTool(const char* tool, const std::vector<std::string>& args)
{
#ifdef _WIN32
    // From System32, never a curl.exe or tar.exe placed next to the launcher
    wchar_t system[MAX_PATH] = {};
    GetSystemDirectoryW(system, MAX_PATH);
    const std::wstring program = std::wstring(system) + L"\\" + fs::u8path(tool).wstring() + L".exe";
    std::wstring commandLine = L"\"" + program + L"\"";
    for (const std::string& arg : args)
        commandLine += L" \"" + fs::u8path(arg).wstring() + L"\"";
    STARTUPINFOW startup = {};
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION process = {};
    if (!CreateProcessW(program.c_str(), &commandLine[0], nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr,
                        nullptr, &startup, &process))
        return -1;
    WaitForSingleObject(process.hProcess, INFINITE);
    DWORD exitCode = 1;
    GetExitCodeProcess(process.hProcess, &exitCode);
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    return int(exitCode);
#else
    std::vector<const char*> argv = { tool };
    for (const std::string& arg : args)
        argv.push_back(arg.c_str());
    argv.push_back(nullptr);
    SDL_Process* process = SDL_CreateProcess(argv.data(), false);
    if (!process)
        return -1;
    int exitCode = 1;
    SDL_WaitProcess(process, true, &exitCode);
    SDL_DestroyProcess(process);
    return exitCode;
#endif
}

#endif

bool download(const std::string& url, const fs::path& file, int seconds)
{
#if defined(__ANDROID__)
    return androidDownload(url, file.u8string(), seconds);
#else
    return runTool("curl", { "-fsSL", "--max-time", std::to_string(seconds), "-o", file.u8string(), url }) == 0;
#endif
}

std::string readFile(const fs::path& file)
{
    std::ifstream stream(file, std::ios::binary);
    std::stringstream text;
    text << stream.rdbuf();
    return text.str();
}

// The first string value of "key" in GitHub's answer (enough for "tag_name")
std::string jsonString(const std::string& json, const char* key)
{
    const std::string quoted = std::string("\"") + key + "\"";
    size_t at = json.find(quoted);
    if (at == std::string::npos)
        return "";
    at = json.find(':', at + quoted.size());
    at = at == std::string::npos ? at : json.find('"', at);
    if (at == std::string::npos)
        return "";
    const size_t end = json.find('"', at + 1);
    return end == std::string::npos ? "" : json.substr(at + 1, end - at - 1);
}

std::string packageName(const std::string& version)
{
    return kPackageStart + version + kPackageEnd;
}

// --- Check ---

void checkThread()
{
    std::error_code ec;
    fs::create_directories(updateFolder(), ec);
    const fs::path answer = updateFolder() / "latest.json";
    if (!download(kReleasesUrl, answer, 30)) {
        s_state = int(UpdateState::CheckFailed);
        return;
    }
    const std::string json = readFile(answer);
    fs::remove(answer, ec);
    fs::remove(updateFolder(), ec);  // only if empty
    const std::string tag = jsonString(json, "tag_name");
    const std::string version = !tag.empty() && tag[0] == 'v' ? tag.substr(1) : tag;
    if (version.empty()) {
        s_state = int(UpdateState::CheckFailed);
        return;
    }
    {
        std::lock_guard<std::mutex> lock(s_mutex);
        s_latestVersion = version;
    }
    // A release may be published some minutes before its package is uploaded
    const bool newer = compareVersions(version, launcherVersion()) > 0;
    const bool packaged = json.find(packageName(version)) != std::string::npos;
    s_state = int(newer && packaged ? UpdateState::Available : UpdateState::UpToDate);
}

// --- Install ---

#if !defined(__ANDROID__)
// The unpacked folder that holds the programs: the package itself or its
// only folder
fs::path findPackageRoot(const fs::path& unpacked)
{
    std::error_code ec;
    if (fs::exists(unpacked / kLauncherFile, ec) && fs::exists(unpacked / kGameFile, ec))
        return unpacked;
    for (const fs::directory_entry& entry : fs::directory_iterator(unpacked, ec))
        if (entry.is_directory(ec) && fs::exists(entry.path() / kLauncherFile, ec)
            && fs::exists(entry.path() / kGameFile, ec))
            return entry.path();
    return fs::path();
}

// The package's files at its top (never UserData) take the place of the old
// ones, which go to Update\old; all or nothing
bool replaceFiles(const fs::path& root, const fs::path& oldFolder)
{
    const fs::path target = fs::u8path(programFolder());
    std::error_code ec;
    fs::create_directories(oldFolder, ec);
    std::vector<std::pair<fs::path, bool>> done;  // file name, an old one was moved
    bool ok = true;
    for (const fs::directory_entry& entry : fs::directory_iterator(root, ec)) {
        const fs::path name = entry.path().filename();
        if (!entry.is_regular_file(ec) || name == kUserDataName)
            continue;
        const bool hadOld = fs::exists(target / name, ec);
        if (hadOld) {
            fs::rename(target / name, oldFolder / name, ec);
            if (ec) {
                ok = false;
                break;
            }
        }
        fs::rename(entry.path(), target / name, ec);
        if (ec) {
            if (hadOld)
                fs::rename(oldFolder / name, target / name, ec);
            ok = false;
            break;
        }
        done.push_back({ name, hadOld });
    }
    if (ok)
        return true;
    // Back as it was
    for (const auto& [name, hadOld] : done) {
        fs::remove(target / name, ec);
        if (hadOld)
            fs::rename(oldFolder / name, target / name, ec);
    }
    return false;
}

#endif

void installThread(std::string version)
{
#if defined(__ANDROID__)
    // The new app to Android's installer, which asks the player and then
    // replaces this one (UserData stays); the package is removed at the next
    // start (updaterCleanup)
    std::error_code ec;
    fs::create_directories(updateFolder(), ec);
    const fs::path package = updateFolder() / packageName(version);
    const bool ok = download(kDownloadUrl + std::string("v") + version + "/" + packageName(version), package, 600)
                    && androidInstallPackage(package.u8string());
    s_state = int(ok ? UpdateState::Installed : UpdateState::InstallFailed);
#else
    const fs::path folder = updateFolder();
    const fs::path package = folder / packageName(version);
    const fs::path unpacked = folder / "new";
    std::error_code ec;
    fs::remove_all(unpacked, ec);
    fs::create_directories(unpacked, ec);
    bool ok = download(kDownloadUrl + std::string("v") + version + "/" + packageName(version), package, 600);
    if (ok)
        ok = runTool("tar", { "-xf", package.u8string(), "-C", unpacked.u8string() }) == 0;
    fs::path root;
    if (ok) {
        root = findPackageRoot(unpacked);
        ok = !root.empty();
    }
    if (ok) {
        s_replacing = true;
        ok = replaceFiles(root, folder / "old");
        s_replacing = false;
    }
    // The old files stay in Update\old until the next start (the running
    // launcher is one of them)
    fs::remove(package, ec);
    fs::remove_all(unpacked, ec);
    s_state = int(ok ? UpdateState::Installed : UpdateState::InstallFailed);
#endif
}

}  // namespace

const char* launcherVersion()
{
    return NEWNIGHTMARE_VERSION;
}

bool updatesEnabled()
{
    return std::strcmp(NEWNIGHTMARE_VERSION, "dev") != 0;
}

UpdateState updaterState()
{
    return UpdateState(s_state.load());
}

std::string updaterLatestVersion()
{
    std::lock_guard<std::mutex> lock(s_mutex);
    return s_latestVersion;
}

void updaterCleanup()
{
    std::error_code ec;
    if (fs::exists(updateFolder(), ec))
        fs::remove_all(updateFolder(), ec);
}

void updaterStartCheck()
{
    const UpdateState state = updaterState();
    if (!updatesEnabled() || state == UpdateState::Checking || state == UpdateState::Installing
        || state == UpdateState::Installed)
        return;
    s_state = int(UpdateState::Checking);
    std::thread(checkThread).detach();
}

void updaterStartInstall()
{
    if (updaterState() != UpdateState::Available && updaterState() != UpdateState::InstallFailed)
        return;
    s_state = int(UpdateState::Installing);
    std::thread(installThread, updaterLatestVersion()).detach();
}

void updaterShutdown()
{
    while (s_replacing)
        SDL_Delay(10);
}

bool launcherDownload(const std::string& url, const fs::path& file, int seconds)
{
    return download(url, file, seconds);
}
