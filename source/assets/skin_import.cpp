#include "t6club/assets/skin_import.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <memory>
#include <vector>

#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_NO_STDIO
#define STBI_NO_LINEAR
#include <stb_image.h>

#include "t6club/assets/files.hpp"

namespace T6::assets {

namespace {

using Pixels = std::unique_ptr<stbi_uc, void (*)(void*)>;

constexpr float kFlatTolerance = 3.0f;
constexpr std::array<int, 16> kBayer4{0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5};

struct Rgba {
    float r, g, b, a;
};

// Colors are averaged weighted by alpha so transparent texels do not bleed black into island edges.
Rgba average_block(const stbi_uc* rgba, int stride_pixels, int x0, int y0, int factor) {
    float r = 0, g = 0, b = 0, a = 0;
    for (int y = 0; y < factor; ++y) {
        for (int x = 0; x < factor; ++x) {
            const stbi_uc* p = rgba + ((y0 + y) * stride_pixels + (x0 + x)) * 4;
            const float weight = static_cast<float>(p[3]);
            r += p[0] * weight;
            g += p[1] * weight;
            b += p[2] * weight;
            a += weight;
        }
    }
    const float texels = static_cast<float>(factor * factor);
    if (a <= 0.0f) return {0, 0, 0, 0};
    return {r / a, g / a, b / a, a / texels};
}

bool flat_around(const std::vector<Rgba>& blocks, int size, int x, int y) {
    const Rgba& c = blocks[static_cast<std::size_t>(y) * size + x];
    for (int dy = -1; dy <= 1; ++dy) {
        for (int dx = -1; dx <= 1; ++dx) {
            const int nx = std::clamp(x + dx, 0, size - 1);
            const int ny = std::clamp(y + dy, 0, size - 1);
            const Rgba& n = blocks[static_cast<std::size_t>(ny) * size + nx];
            if (std::fabs(n.r - c.r) > kFlatTolerance || std::fabs(n.g - c.g) > kFlatTolerance || std::fabs(n.b - c.b) > kFlatTolerance) return false;
        }
    }
    return true;
}

// Ordered dithering hides banding in gradients, but on a flat color that falls between two levels it prints a grain; flat areas are rounded plainly.
std::uint16_t pack_5551(Rgba c, int x, int y, bool flat) {
    const float dither = flat ? 0.0f : (static_cast<float>(kBayer4[(y & 3) * 4 + (x & 3)]) + 0.5f) / 16.0f - 0.5f;
    const auto quantize = [&](float v) {
        const float scaled = v * (31.0f / 255.0f) + dither;
        return static_cast<std::uint16_t>(scaled < 0.0f ? 0.0f : (scaled > 31.0f ? 31.0f : scaled + 0.5f));
    };
    const std::uint16_t opaque = c.a >= 127.5f ? 1 : 0;
    return static_cast<std::uint16_t>((quantize(c.r) << 11) | (quantize(c.g) << 6) | (quantize(c.b) << 1) | opaque);
}

}

base::Result<TextureData> import_skin_png(const std::string& path, int max_size) {
    auto file = read_file(path);
    if (!file) return std::unexpected{std::move(file.error())};

    int width = 0;
    int height = 0;
    int channels = 0;
    Pixels source{stbi_load_from_memory(reinterpret_cast<const stbi_uc*>(file->data()), static_cast<int>(file->size()), &width, &height, &channels, 4), &stbi_image_free};
    if (!source) return base::fail(path + ": " + stbi_failure_reason());

    const int factor = width > max_size ? width / max_size : 1;
    const int size = width / factor;
    if (width != height || width % factor != 0 || !std::has_single_bit(static_cast<unsigned>(size))) {
        return base::fail(path + ": skin must be a square power-of-two image");
    }

    std::vector<Rgba> blocks(static_cast<std::size_t>(size) * size);
    for (int y = 0; y < size; ++y) {
        for (int x = 0; x < size; ++x) blocks[static_cast<std::size_t>(y) * size + x] = average_block(source.get(), width, x * factor, y * factor, factor);
    }
    TextureData texture{size, size, std::vector<std::uint16_t>(static_cast<std::size_t>(size) * size)};
    for (int y = 0; y < size; ++y) {
        for (int x = 0; x < size; ++x) {
            texture.pixels[static_cast<std::size_t>(y) * size + x] = pack_5551(blocks[static_cast<std::size_t>(y) * size + x], x, y, flat_around(blocks, size, x, y));
        }
    }
    return texture;
}

}
