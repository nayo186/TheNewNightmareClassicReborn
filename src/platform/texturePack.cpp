#include "texturePack.h"

#include "pictureFile.h"
#include "playLog.h"
#include "userData.h"
#include "zipArchive.h"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <fstream>
#include <filesystem>
#include <memory>
#include <mutex>

namespace {

namespace fs = std::filesystem;

const char* const kExtensions[] = { ".png", ".jpg", ".jpeg", ".bmp", ".tga" };

std::mutex s_lock;
std::vector<std::shared_ptr<const ZipArchive>> s_packs;  // by name

// The bytes of a file of the packs, from the first that has it
bool packBytes(const std::string& name, std::vector<uint8_t>& bytes)
{
    std::vector<std::shared_ptr<const ZipArchive>> packs;
    {
        std::lock_guard<std::mutex> hold(s_lock);
        packs = s_packs;
    }
    for (const auto& pack : packs)
        if (pack->read(name, bytes))
            return true;
    return false;
}

// The file's bytes: the loose one, else a pack's
bool userBytes(const std::string& folder, const std::string& name, std::vector<uint8_t>& bytes)
{
    const std::string base = userDataFolder();
    for (const char* extension : kExtensions) {
        if (base.empty())
            break;
        const fs::path path = fs::u8path(base + folder + "/" + name + extension);
        std::error_code error;
        if (fs::is_regular_file(path, error)) {
            // In one read: byte by byte is slow with big pictures
            std::ifstream file(path, std::ios::binary | std::ios::ate);
            const std::streamoff size = file ? std::streamoff(file.tellg()) : 0;
            if (size <= 0)
                continue;
            bytes.resize(size_t(size));
            file.seekg(0);
            if (file.read(reinterpret_cast<char*>(bytes.data()), size))
                return true;
        }
    }
    for (const char* extension : kExtensions)
        if (packBytes(folder + "/" + name + extension, bytes))
            return true;
    return false;
}

} // namespace

void openTexturePacks()
{
    const std::string base = userDataFolder();
    std::vector<fs::path> files;
    std::error_code error;
    for (fs::directory_iterator it(fs::u8path(base), error), end; !base.empty() && !error && it != end;
         it.increment(error)) {
        std::string extension = it->path().extension().string();
        std::transform(extension.begin(), extension.end(), extension.begin(),
                       [](char c) { return char(std::tolower(static_cast<unsigned char>(c))); });
        if (extension == ".texture" && it->is_regular_file(error))
            files.push_back(it->path());
    }
    std::sort(files.begin(), files.end());
    std::vector<std::shared_ptr<const ZipArchive>> packs;
    for (const fs::path& file : files) {
        auto pack = std::make_shared<ZipArchive>();
        if (!pack->open(file)) {
            playLogLine("texture pack " + file.filename().u8string() + ": not a ZIP, left out");
            continue;
        }
        int pictures = 0;
        for (const auto& [name, entry] : pack->entries())
            for (const char* extension : kExtensions)
                if (name.size() > std::strlen(extension)
                    && name.compare(name.size() - std::strlen(extension), std::string::npos, extension) == 0) {
                    pictures++;
                    break;
                }
        playLogLine("texture pack " + file.filename().u8string() + ": " + std::to_string(pictures) + " pictures");
        packs.push_back(std::move(pack));
    }
    std::lock_guard<std::mutex> hold(s_lock);
    s_packs = std::move(packs);
}

bool readUserPicture(const std::string& folder, const std::string& name, int& width, int& height,
                     std::vector<uint32_t>& rgba)
{
    std::vector<uint8_t> bytes;
    return userBytes(folder, name, bytes) && decodePicture(bytes, width, height, rgba);
}

bool readUserGreyPicture(const std::string& folder, const std::string& name, int& width, int& height,
                         std::vector<uint8_t>& grey)
{
    std::vector<uint8_t> bytes;
    return userBytes(folder, name, bytes) && decodeGreyPicture(bytes, width, height, grey);
}
