#include "gamePath.h"

#if defined(_WIN32)

std::string gamePath(const std::string& path)
{
    return path;
}

#else

#include <cctype>
#include <filesystem>
#include <map>
#include <mutex>
#include <vector>

namespace fs = std::filesystem;

namespace {

std::string lower(std::string text)
{
    for (char& c : text)
        c = char(std::tolower(static_cast<unsigned char>(c)));
    return text;
}

// The names in a folder, read once (the game's folders do not change while
// it runs). The music's clock opens files from its own thread: one at a time
std::mutex s_lock;
std::map<std::string, std::map<std::string, std::string>> s_folders;  // folder -> lower name -> name

const std::map<std::string, std::string>& folderNames(const std::string& folder)
{
    auto found = s_folders.find(folder);
    if (found != s_folders.end())
        return found->second;
    std::map<std::string, std::string>& names = s_folders[folder];
    std::error_code error;
    for (fs::directory_iterator it(folder.empty() ? "." : folder, error), end; !error && it != end; it.increment(error)) {
        const std::string name = it->path().filename().string();
        names.emplace(lower(name), name);
    }
    return names;
}

} // namespace

std::string gamePath(const std::string& path)
{
    std::string slashed;
    slashed.reserve(path.size());
    for (char c : path) {
        const char d = c == '\\' ? '/' : c;
        if (d == '/' && !slashed.empty() && slashed.back() == '/')
            continue;  // folder + "\\midi": one separator
        slashed += d;
    }
    std::error_code error;
    if (slashed.empty() || fs::exists(slashed, error))
        return slashed;

    std::lock_guard<std::mutex> hold(s_lock);
    std::string done = slashed[0] == '/' ? "/" : "";
    size_t at = done.size();
    while (at <= slashed.size()) {
        size_t next = slashed.find('/', at);
        if (next == std::string::npos)
            next = slashed.size();
        const std::string part = slashed.substr(at, next - at);
        at = next + 1;
        if (part.empty() || part == ".")
            continue;
        std::string name = part;
        if (part != ".." && !fs::exists(done + part, error)) {
            const auto& names = folderNames(done.empty() ? "" : done);
            const auto found = names.find(lower(part));
            if (found == names.end())
                return slashed;
            name = found->second;
        }
        done += name;
        if (next < slashed.size())
            done += '/';
    }
    return done;
}

#endif
