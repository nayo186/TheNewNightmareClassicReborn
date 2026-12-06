#include "customBackgrounds.h"

#include <cstdio>
#include <filesystem>
#include <future>
#include <utility>

#include "pictureFile.h"
#include "userData.h"
#include "viewScene.h"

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

const char* layerLetter(ViewLayer layer)
{
    return layer == ViewLayer::Dark ? "D" : layer == ViewLayer::LightsOn ? "B" : "S";
}

// The player's file of a name: the first of these extensions found
std::string customFile(const std::string& name, bool mask)
{
    const std::string folder = backgroundsCustomFolder(mask);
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

} // namespace

std::string backgroundsExportFolder(bool masks)
{
    return folderIn(masks ? "Exports/Masks" : "Exports/Backgrounds");
}

std::string backgroundsCustomFolder(bool masks)
{
    return folderIn(masks ? "Masks" : "Backgrounds");
}

std::string backgroundName(int level, int camera, ViewLayer layer)
{
    char name[32];
    std::snprintf(name, sizeof(name), "L%03d_C%02d_%s", level, camera, layerLetter(layer));
    return name;
}

bool loadCustomBackground(int level, int camera, ViewLayer layer, int& width, int& height,
                          std::vector<uint32_t>& rgba)
{
    const std::string path = customFile(backgroundName(level, camera, layer), false);
    return !path.empty() && readPicture(path, width, height, rgba);
}

bool loadCustomMask(int level, int camera, ViewLayer layer, int& width, int& height, std::vector<uint8_t>& mask)
{
    const std::string path = customFile(backgroundName(level, camera, layer) + "_mask", true);
    return !path.empty() && readGreyPicture(path, width, height, mask);
}

CustomCamera loadCustomCamera(int level, int camera, ViewLayer darkLayer)
{
    CustomCamera files;
    auto dark = std::async(std::launch::async, [&] {
        if (!loadCustomBackground(level, camera, darkLayer, files.darkWidth, files.darkHeight, files.dark))
            files.darkWidth = files.darkHeight = 0;
    });
    auto mask = std::async(std::launch::async, [&] {
        if (!loadCustomMask(level, camera, darkLayer, files.maskWidth, files.maskHeight, files.mask))
            files.maskWidth = files.maskHeight = 0;
    });
    if (!loadCustomBackground(level, camera, ViewLayer::Lit, files.litWidth, files.litHeight, files.lit))
        files.litWidth = files.litHeight = 0;
    dark.get();
    mask.get();
    return files;
}

BackgroundExport::~BackgroundExport()
{
    stop_ = true;
    if (thread_.joinable())
        thread_.join();
}

void BackgroundExport::start(const std::string& dataFolder)
{
    if (running_)
        return;
    if (thread_.joinable())
        thread_.join();
    stop_ = false;
    finished_ = false;
    done_ = total_ = written_ = failed_ = 0;
    running_ = true;
    thread_ = std::thread(&BackgroundExport::run, this, dataFolder);
}

void BackgroundExport::run(std::string dataFolder)
{
    const std::string folder = backgroundsExportFolder(false), maskFolder = backgroundsExportFolder(true);
    std::vector<std::pair<int, int>> cameras;
    for (int level : levelNumbers(dataFolder))
        for (int camera : cameraNumbers(dataFolder, level))
            cameras.push_back({ level, camera });
    total_ = int(cameras.size());
    for (const auto& [level, camera] : cameras) {
        if (stop_ || folder.empty() || maskFolder.empty())
            break;
        for (ViewLayer layer : { ViewLayer::Dark, ViewLayer::LightsOn, ViewLayer::Lit }) {
            ViewSheet sheet;
            if (!loadViewSheet(dataFolder, level, camera, layer, sheet) || sheet.width < kViewWidth
                || sheet.height < kViewHeight)
                continue;
            std::vector<uint32_t> picture(size_t(kViewWidth) * kViewHeight);
            for (int y = 0; y < kViewHeight; y++)
                for (int x = 0; x < kViewWidth; x++)
                    picture[size_t(y) * kViewWidth + x] = sheet.palette[sheet.pixels[size_t(y) * sheet.width + x]];
            const std::string name = backgroundName(level, camera, layer);
            if (writePicturePng(folder + name + ".png", kViewWidth, kViewHeight, picture.data()))
                written_++;
            else
                failed_++;
            // The mask of the sheets the foreground uses (dark, lights on)
            if (layer != ViewLayer::Lit) {
                const std::vector<uint8_t> mask = foregroundMask(sheet);
                if (writeGreyPng(maskFolder + name + "_mask.png", sheet.width, sheet.height, mask.data()))
                    written_++;
                else
                    failed_++;
            }
        }
        done_++;
    }
    finished_ = true;
    running_ = false;
}
