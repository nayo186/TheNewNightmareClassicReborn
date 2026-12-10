#include "pictureFile.h"

#include <cstring>
#include <filesystem>
#include <fstream>

// Our own copies of stb (static: bgfx's bimg has its own); their unused
// functions are not warned about
#ifdef _MSC_VER
#pragma warning(push)
#pragma warning(disable : 4505 4244 4456 4457 4245 4701 4703)
#endif
#define STB_IMAGE_STATIC
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#define STBI_ONLY_BMP
#define STBI_ONLY_TGA
#include "stb_image.h"
#define STB_IMAGE_WRITE_STATIC
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"
#define STB_IMAGE_RESIZE_STATIC
#define STB_IMAGE_RESIZE_IMPLEMENTATION
#include "stb_image_resize.h"
#ifdef _MSC_VER
#pragma warning(pop)
#endif

namespace {

// stb writes into memory; the file is written here (paths in UTF-8)
void appendBytes(void* context, void* data, int size)
{
    auto* out = static_cast<std::vector<uint8_t>*>(context);
    const auto* bytes = static_cast<const uint8_t*>(data);
    out->insert(out->end(), bytes, bytes + size);
}

bool writeBytes(const std::string& path, const std::vector<uint8_t>& bytes)
{
    std::ofstream file(std::filesystem::u8path(path), std::ios::binary);
    file.write(reinterpret_cast<const char*>(bytes.data()), std::streamsize(bytes.size()));
    return bool(file);
}

bool readBytes(const std::string& path, std::vector<uint8_t>& bytes)
{
    // In one read: byte by byte is slow with big pictures
    std::ifstream file(std::filesystem::u8path(path), std::ios::binary | std::ios::ate);
    if (!file)
        return false;
    const std::streamoff size = file.tellg();
    if (size <= 0)
        return false;
    bytes.resize(size_t(size));
    file.seekg(0);
    return bool(file.read(reinterpret_cast<char*>(bytes.data()), size));
}

} // namespace

bool writePicturePng(const std::string& path, int width, int height, const uint32_t* rgba)
{
    std::vector<uint8_t> rgb(size_t(width) * height * 3);
    for (size_t i = 0; i < size_t(width) * height; i++) {
        rgb[3 * i] = uint8_t(rgba[i]);
        rgb[3 * i + 1] = uint8_t(rgba[i] >> 8);
        rgb[3 * i + 2] = uint8_t(rgba[i] >> 16);
    }
    std::vector<uint8_t> png;
    if (!stbi_write_png_to_func(appendBytes, &png, width, height, 3, rgb.data(), width * 3))
        return false;
    return writeBytes(path, png);
}

bool writeGreyPng(const std::string& path, int width, int height, const uint8_t* grey)
{
    std::vector<uint8_t> png;
    if (!stbi_write_png_to_func(appendBytes, &png, width, height, 1, grey, width))
        return false;
    return writeBytes(path, png);
}

bool readPicture(const std::string& path, int& width, int& height, std::vector<uint32_t>& rgba)
{
    std::vector<uint8_t> bytes;
    return readBytes(path, bytes) && decodePicture(bytes, width, height, rgba);
}

bool readGreyPicture(const std::string& path, int& width, int& height, std::vector<uint8_t>& grey)
{
    std::vector<uint8_t> bytes;
    return readBytes(path, bytes) && decodeGreyPicture(bytes, width, height, grey);
}

bool decodePicture(const std::vector<uint8_t>& bytes, int& width, int& height, std::vector<uint32_t>& rgba,
                   bool keepAlpha)
{
    if (bytes.empty())
        return false;
    int channels = 0;
    stbi_uc* pixels = stbi_load_from_memory(bytes.data(), int(bytes.size()), &width, &height, &channels, 4);
    if (!pixels)
        return false;
    // stb gives R, G, B, A in memory: our 0xAABBGGRR; opaque unless asked
    rgba.resize(size_t(width) * height);
    std::memcpy(rgba.data(), pixels, rgba.size() * 4);
    stbi_image_free(pixels);
    if (!keepAlpha && (channels == 2 || channels == 4))
        for (uint32_t& colour : rgba)
            colour |= 0xFF000000u;
    return true;
}

bool decodeGreyPicture(const std::vector<uint8_t>& bytes, int& width, int& height, std::vector<uint8_t>& grey)
{
    if (bytes.empty())
        return false;
    // Decoded straight to one byte a pixel (a mask of 4096 x 4096 would be
    // 64 MB of colours)
    int channels = 0;
    stbi_uc* pixels = stbi_load_from_memory(bytes.data(), int(bytes.size()), &width, &height, &channels, 1);
    if (!pixels)
        return false;
    grey.assign(pixels, pixels + size_t(width) * height);
    stbi_image_free(pixels);
    return true;
}

std::vector<uint32_t> resizePicture(const std::vector<uint32_t>& rgba, int width, int height, int newWidth,
                                    int newHeight)
{
    std::vector<uint32_t> out(size_t(newWidth) * newHeight);
    stbir_resize_uint8(reinterpret_cast<const unsigned char*>(rgba.data()), width, height, width * 4,
                       reinterpret_cast<unsigned char*>(out.data()), newWidth, newHeight, newWidth * 4, 4);
    return out;
}
