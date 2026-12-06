#pragma once

#include <string_view>

namespace T6::assets {

// Where things live under the directory of the content file (assets/t6club.toml): 3d for what the renderer draws, 2d for what the
// interface shows.
inline constexpr std::string_view kContentFile = "t6club.toml";
inline constexpr std::string_view kModelsDirectory = "3d/models";
inline constexpr std::string_view kShadersDirectory = "3d/shaders";
inline constexpr std::string_view kSkinsDirectory = "3d/skins";
inline constexpr std::string_view kFontsDirectory = "2d/texts/fonts";
inline constexpr std::string_view kLanguagesDirectory = "2d/texts/i18n";
inline constexpr std::string_view kCreditsFile = "2d/texts/credits.txt";

}
