#pragma once

#include <cstdint>
#include <vector>

namespace pingping::assets {

// Packed as GL_UNSIGNED_SHORT_5_5_5_1: rrrrrgggggbbbbba.
struct TextureData {
    int width = 0;
    int height = 0;
    std::vector<std::uint16_t> pixels;
};

}
