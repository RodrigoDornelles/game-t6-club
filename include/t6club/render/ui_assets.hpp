#pragma once

#include <array>
#include <string>

#include "t6club/assets/asset_set.hpp"
#include "t6club/ui/theme.hpp"
#include "t6club/base/result.hpp"

namespace T6::render {

struct UiAssets {
    assets::ShaderSources shaders;
    // In ui::Face order, ready for ui::Typography::load.
    std::array<std::string, ui::kFaceCount> fonts;
};

// Reads shaders/ui.vert, shaders/ui.frag and Fonts/Manrope-{Light,Medium,SemiBold}.ttf from the assets directory.
base::Result<UiAssets> load_ui_assets(const std::string& directory);

}
