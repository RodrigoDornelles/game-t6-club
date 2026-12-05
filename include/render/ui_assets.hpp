#pragma once

#include <array>
#include <string>

#include "assets/asset_set.hpp"
#include "ui/theme.hpp"
#include "base/result.hpp"

namespace pingping::render {

struct UiAssets {
    assets::ShaderSources shaders;
    // In ui::Face order, ready for ui::Typography::load.
    std::array<std::string, ui::kFaceCount> fonts;
};

// Reads shaders/ui.vert, shaders/ui.frag and Fonts/Manrope-{Light,Medium,SemiBold}.ttf from the assets directory.
base::Result<UiAssets> load_ui_assets(const std::string& directory);

}
