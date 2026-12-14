#pragma once

#include <vector>

namespace texture_image {
struct Image {
    int width = 0;
    int height = 0;
    std::vector<unsigned char> pixels;
};

bool load(const wchar_t *filename, int channels, Image &image);
}
