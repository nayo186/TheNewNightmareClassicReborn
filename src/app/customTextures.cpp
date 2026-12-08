#include "customTextures.h"

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <unordered_map>

#include <zlib.h>

#include "pictureFile.h"
#include "userData.h"

namespace {

namespace fs = std::filesystem;

std::string folderIn(const char* name)
{
    const std::string base = userDataFolder();
    if (base.empty())
        return {};
    std::error_code error;
    fs::create_directories(fs::u8path(base + name), error);
    return base + name + "/";
}

// The player's file of a name: the first of these extensions found
std::string customFile(const std::string& name)
{
    const std::string folder = texturesCustomFolder();
    if (folder.empty())
        return {};
    for (const char* extension : { ".png", ".jpg", ".jpeg", ".bmp", ".tga" }) {
        const std::string path = folder + name + extension;
        std::error_code error;
        if (fs::is_regular_file(fs::u8path(path), error))
            return path;
    }
    return {};
}

// The player's picture of a texture at a square size, with the game's
// texture's alpha (see-through where it is) made as large; empty if there is
// none or it cannot be read
ModelImage readCustomImage(const ModelTexture& texture, const std::string& name)
{
    const std::string path = customFile(name);
    int width = 0, height = 0;
    std::vector<uint32_t> rgba;
    if (path.empty() || !readPicture(path, width, height, rgba) || width <= 0 || height <= 0)
        return {};
    const int size = std::min(std::max(width, height), 4096);
    if (width != size || height != size)
        rgba = resizePicture(rgba, width, height, size, size);
    for (int y = 0; y < size; y++)
        for (int x = 0; x < size; x++) {
            const uint32_t original =
                texture.rgba[size_t(y * texture.size / size) * size_t(texture.size) + size_t(x * texture.size / size)];
            uint32_t& p = rgba[size_t(y) * size_t(size) + size_t(x)];
            p = (p & 0x00FFFFFFu) | (original & 0xFF000000u);
        }
    return { size, std::move(rgba) };
}

// The player's pictures read, by name (an empty one: none), kept while asked
// for
std::unordered_map<std::string, ModelImage> s_read;

// Whether a file of the game cannot hold models: videos, sounds, voices, the
// pictures of the cameras
bool skipped(const fs::path& path)
{
    std::string extension = path.extension().string();
    std::transform(extension.begin(), extension.end(), extension.begin(), [](char c) { return char(std::tolower(c)); });
    for (const char* e : { ".bik", ".wav", ".adx", ".afs", ".mp3", ".ogg", ".txt", ".csv", ".exe", ".dll", ".ini" })
        if (extension == e)
            return true;
    return path.filename().string().compare(0, 5, "view_") == 0;
}

} // namespace

std::string texturesExportFolder()
{
    return folderIn("Exports/Textures");
}

std::string texturesCustomFolder()
{
    return folderIn("Textures");
}

std::string textureName(const ModelTexture& texture)
{
    const uLong crc = crc32(crc32(0, nullptr, 0), reinterpret_cast<const Bytef*>(texture.rgba.data()),
                            uInt(texture.rgba.size() * sizeof(uint32_t)));
    char name[32];
    std::snprintf(name, sizeof(name), "T%d_%08lX", texture.size, static_cast<unsigned long>(crc));
    return name;
}

std::vector<ModelImage> modelImages(const std::vector<const ModelTexture*>& textures, bool custom)
{
    std::vector<ModelImage> images;
    images.reserve(textures.size());
    std::unordered_map<std::string, ModelImage> kept;
    for (const ModelTexture* texture : textures) {
        if (custom && texture->size > 0 && texture->rgba.size() == size_t(texture->size) * size_t(texture->size)) {
            const std::string name = textureName(*texture);
            auto found = kept.find(name);
            if (found == kept.end()) {
                auto read = s_read.find(name);
                found = kept.emplace(name, read != s_read.end() ? std::move(read->second)
                                                                : readCustomImage(*texture, name)).first;
            }
            if (found->second.size > 0) {
                images.push_back(found->second);
                continue;
            }
        }
        images.push_back({ texture->size, texture->rgba });
    }
    // Only the ones asked for this time stay read
    s_read.swap(kept);
    return images;
}

TextureExport::~TextureExport()
{
    stop_ = true;
    if (thread_.joinable())
        thread_.join();
}

void TextureExport::start(const std::string& dataFolder)
{
    if (running_)
        return;
    if (thread_.joinable())
        thread_.join();
    stop_ = false;
    finished_ = false;
    done_ = total_ = written_ = failed_ = 0;
    running_ = true;
    thread_ = std::thread(&TextureExport::run, this, dataFolder);
}

void TextureExport::run(std::string dataFolder)
{
    const std::string folder = texturesExportFolder();
    // Every file of the game that may hold a bank of models
    std::vector<std::string> files;
    std::error_code error;
    const fs::path root = fs::u8path(dataFolder);
    for (fs::recursive_directory_iterator it(root, error), end; !error && it != end; it.increment(error)) {
        if (!it->is_regular_file(error) || skipped(it->path()) || it->file_size(error) > 64u * 1024 * 1024)
            continue;
        files.push_back(fs::relative(it->path(), root, error).generic_u8string());
    }
    std::sort(files.begin(), files.end());
    total_ = int(files.size());
    // Each texture once, and the files it is in
    std::map<std::string, std::vector<std::string>> where;
    for (const std::string& file : files) {
        if (stop_ || folder.empty())
            break;
        std::vector<SkeletonModel> models;
        if (loadBankModels(dataFolder, file, models))
            for (const SkeletonModel& model : models)
                for (const ModelTexture& texture : model.textures) {
                    if (texture.size <= 0)
                        continue;
                    const std::string name = textureName(texture);
                    std::vector<std::string>& in = where[name];
                    if (in.empty()) {
                        if (writePicturePng(folder + name + ".png", texture.size, texture.size, texture.rgba.data()))
                            written_++;
                        else
                            failed_++;
                    }
                    if (std::find(in.begin(), in.end(), file) == in.end())
                        in.push_back(file);
                }
        done_++;
    }
    if (!folder.empty()) {
        std::ofstream list(fs::u8path(folder + "Textures.txt"));
        list << "Each texture of the game's 3D models and the files it is in. A picture with the same name in "
                "UserData\\Textures (png, jpg, bmp or tga, square, any size) is used instead.\n";
        for (const auto& [name, in] : where) {
            list << name << ":";
            for (const std::string& file : in)
                list << " " << file;
            list << "\n";
        }
    }
    finished_ = true;
    running_ = false;
}
