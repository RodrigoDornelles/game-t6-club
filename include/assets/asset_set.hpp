#pragma once

#include <array>
#include <cstdint>
#include <string>

#include "game/scene.hpp"
#include "game/court.hpp"
#include "game/skeleton.hpp"
#include "game/skin.hpp"
#include "assets/manifest.hpp"
#include "assets/mesh_data.hpp"
#include "assets/texture_data.hpp"
#include "base/result.hpp"

namespace pingping::assets {

struct ShaderSources {
    std::string vertex;
    std::string fragment;
};

struct AssetSet {
    std::array<MeshData, game::kModelCount> meshes;
    std::array<TextureData, game::kSkins.size()> skins;
    ShaderSources lit;
    // The neutral mesh after the global subdivision; each player's mesh is refined further over the bust and glutes according to how
    // much of them there is, then shaped. refined/levels cache that refinement until the amount crosses a threshold.
    MeshData character_coarse;
    std::array<MeshData, 2> refined;
    std::array<std::array<int, 2>, 2> levels{{{-1, -1}, {-1, -1}}};
    game::Skeleton skeleton;

    MeshData& operator[](game::ModelId id) { return meshes[static_cast<std::size_t>(id)]; }
    const MeshData& operator[](game::ModelId id) const { return meshes[static_cast<std::size_t>(id)]; }
};

base::Result<AssetSet> load_assets(const std::string& directory, const Manifest& manifest, const game::Court& court);

// Rebuilds one player's character from the coarse mesh. More bust or glutes means more subdivision over them, so the vertex and index
// counts can change: the GPU copy has to be replaced, not just refreshed.
// Draft skips the edge-collapse pass, which costs several times the shaping itself: meant for while a slider is being dragged, with a Final call
// once it rests.
enum class Detail : std::uint8_t { Draft, Final };
base::Result<void> shape_character(AssetSet& set, game::Side side, const game::Proportions& shape, Detail detail = Detail::Final);

}
