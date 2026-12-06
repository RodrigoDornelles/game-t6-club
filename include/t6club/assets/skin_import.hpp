#pragma once

#include <array>
#include <string>

#include "t6club/assets/texture_data.hpp"
#include "t6club/base/result.hpp"
#include "t6club/settings/settings.hpp"

namespace T6::assets {

// Largest side of the decoded atlas; a bigger source is box-filtered down by a whole factor, so 1024 keeps the full resolution.
constexpr int skin_size(settings::Quality quality) {
    constexpr std::array<int, 3> sizes{256, 512, 1024};
    return sizes[static_cast<std::size_t>(quality)];
}

base::Result<TextureData> import_skin_png(const std::string& path, int max_size);

}
