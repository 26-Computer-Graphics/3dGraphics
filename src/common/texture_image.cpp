#include "texture_image.h"

#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <memory>

#define STB_IMAGE_STATIC
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_NO_STDIO
#define STBI_NO_HDR
#define STBI_NO_LINEAR
#define STBI_MAX_DIMENSIONS 4096
#include <stb_image.h>

namespace texture_image {
bool load(const wchar_t *filename, int channels, Image &image) {
    image = {};
    if (!filename || (channels != 1 && channels != 4)) return false;

    const std::filesystem::path path = std::filesystem::path("assets") / filename;
    std::ifstream input(path, std::ios::binary | std::ios::ate);
    if (!input) {
        std::wcerr << L"Failed to open texture: " << path << L'\n';
        return false;
    }
    const std::streamoff length = input.tellg();
    if (length <= 0 || length > std::numeric_limits<int>::max()) {
        std::wcerr << L"Invalid texture file size: " << path << L'\n';
        return false;
    }
    std::vector<unsigned char> encoded(static_cast<size_t>(length));
    input.seekg(0, std::ios::beg);
    if (!input.read(reinterpret_cast<char *>(encoded.data()), static_cast<std::streamsize>(length))) {
        std::wcerr << L"Failed to read texture: " << path << L'\n';
        return false;
    }

    int width = 0, height = 0, sourceChannels = 0;
    const std::unique_ptr<stbi_uc, decltype(&stbi_image_free)> pixels(
        stbi_load_from_memory(encoded.data(), static_cast<int>(encoded.size()), &width, &height,
                              &sourceChannels, channels),
        stbi_image_free);
    if (!pixels) {
        std::wcerr << L"Failed to decode texture: " << path << L" (" << stbi_failure_reason()
                   << L")\n";
        return false;
    }

    image.width = width;
    image.height = height;
    image.pixels.assign(pixels.get(), pixels.get() + static_cast<size_t>(width) * height * channels);
    return true;
}
}
