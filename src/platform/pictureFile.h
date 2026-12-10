#pragma once

// Pictures on disk for the player's own backgrounds (exported and read back):
// PNG written, PNG, JPG, BMP or TGA read (stb_image), and resized.

#include <cstdint>
#include <string>
#include <vector>

// Writes width x height colours 0xAABBGGRR as a PNG without alpha. False if
// it cannot be written
bool writePicturePng(const std::string& path, int width, int height, const uint32_t* rgba);

// Writes width x height bytes as a grey PNG
bool writeGreyPng(const std::string& path, int width, int height, const uint8_t* grey);

// Reads a picture as colours 0xAABBGGRR (alpha 255). False if missing or not
// a picture
bool readPicture(const std::string& path, int& width, int& height, std::vector<uint32_t>& rgba);

// Reads a picture as bytes of grey (the brightness of a colour picture)
bool readGreyPicture(const std::string& path, int& width, int& height, std::vector<uint8_t>& grey);

// The same from the bytes of a picture file already read (from a texture pack);
// keepAlpha: its own see-through parts kept (else opaque)
bool decodePicture(const std::vector<uint8_t>& bytes, int& width, int& height, std::vector<uint32_t>& rgba,
                   bool keepAlpha = false);
bool decodeGreyPicture(const std::vector<uint8_t>& bytes, int& width, int& height, std::vector<uint8_t>& grey);

// The colours of a picture at another size (smoothed)
std::vector<uint32_t> resizePicture(const std::vector<uint32_t>& rgba, int width, int height, int newWidth,
                                    int newHeight);
