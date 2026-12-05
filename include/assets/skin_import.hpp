#pragma once

#include <string>

#include "assets/texture_data.hpp"
#include "base/result.hpp"

namespace pingping::assets {

inline constexpr int kSkinSize = 1024;

base::Result<TextureData> import_skin_png(const std::string& path);

}
