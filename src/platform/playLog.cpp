// The play log (see playLog.h)

#include "playLog.h"

#include "userData.h"

#include <ctime>
#include <filesystem>
#include <fstream>
#include <mutex>

namespace {

const char* const kLogName = "play.log";
const char* const kPreviousName = "play.prev.log";

bool s_started = false;

}  // namespace

void playLogStart()
{
    const std::string folder = userDataFolder();
    if (folder.empty())
        return;
    std::error_code error;
    std::filesystem::rename(std::filesystem::u8path(folder + kLogName), std::filesystem::u8path(folder + kPreviousName),
                            error);
    s_started = true;
    const std::time_t now = std::time(nullptr);
    char date[64] = {};
    std::strftime(date, sizeof(date), "%Y-%m-%d %H:%M:%S", std::localtime(&now));
    playLogLine(std::string("==== play log started ") + date);
}

void playLogLine(const std::string& line)
{
    // The music's clock writes from its own thread: one line at a time
    static std::mutex lock;
    std::lock_guard<std::mutex> hold(lock);
    if (!s_started)
        return;
    const std::string folder = userDataFolder();
    if (folder.empty())
        return;
    std::ofstream out(std::filesystem::u8path(folder + kLogName), std::ios::binary | std::ios::app);
    out << line << '\n';
}
