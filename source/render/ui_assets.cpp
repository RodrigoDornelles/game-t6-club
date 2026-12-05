#include "render/ui_assets.hpp"

#include <string_view>

#include "assets/files.hpp"

namespace pingping::render {

namespace {

constexpr std::array<std::string_view, ui::kFaceCount> kFontFiles{"Fonts/Manrope-Light.ttf", "Fonts/Manrope-Medium.ttf", "Fonts/Manrope-SemiBold.ttf"};

}

base::Result<UiAssets> load_ui_assets(const std::string& directory) {
    UiAssets loaded;
    auto vertex = assets::read_file(assets::join_path(directory, "shaders/ui.vert"));
    if (!vertex) return std::unexpected{std::move(vertex.error())};
    auto fragment = assets::read_file(assets::join_path(directory, "shaders/ui.frag"));
    if (!fragment) return std::unexpected{std::move(fragment.error())};
    loaded.shaders = {std::move(*vertex), std::move(*fragment)};
    for (std::size_t i = 0; i < kFontFiles.size(); ++i) {
        auto font = assets::read_file(assets::join_path(directory, kFontFiles[i]));
        if (!font) return std::unexpected{std::move(font.error())};
        loaded.fonts[i] = std::move(*font);
    }
    return loaded;
}

}
