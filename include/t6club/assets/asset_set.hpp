#pragma once

#include <array>
#include <cstdint>
#include <string>

#include "t6club/game/scene.hpp"
#include "t6club/game/court.hpp"
#include "t6club/game/skeleton.hpp"
#include "t6club/game/skin.hpp"
#include "t6club/assets/manifest.hpp"
#include "t6club/assets/mesh_data.hpp"
#include "t6club/assets/texture_data.hpp"
#include "t6club/base/result.hpp"
#include "t6club/settings/settings.hpp"

namespace T6::assets {

struct ShaderSources {
    std::string vertex;
    std::string fragment;
};

struct AssetSet {
    std::array<MeshData, game::kModelCount> meshes;
    std::array<TextureData, game::kSkins.size()> skins;
    ShaderSources lit;
    ShaderSources blob;
    // The neutral mesh after the global subdivision; each player's mesh is refined further over the bust and glutes according to how
    // much of them there is, then shaped. refined/levels cache that refinement until the amount crosses a threshold.
    MeshData character_coarse;
    std::array<MeshData, 2> refined;
    std::array<std::array<int, 2>, 2> levels{{{-1, -1}, {-1, -1}}};
    game::Skeleton skeleton;

    // What the meshes and skins above were built with, and what a quality change needs to build them again.
    settings::Quality models = settings::Quality::High;
    settings::Quality textures = settings::Quality::High;
    // Whether the meshes hand part of their weight to the soft joints (bust, glutes); without bouncing those joints would never move.
    bool soft_joints = true;
    // Whether the characters carry baked ambient occlusion in their vertex colour (any shadow setting but Off).
    bool occlusion = true;
    std::string directory;
    game::Court court;
    std::array<game::Proportions, 2> shapes;

    MeshData& operator[](game::ModelId id) { return meshes[static_cast<std::size_t>(id)]; }
    const MeshData& operator[](game::ModelId id) const { return meshes[static_cast<std::size_t>(id)]; }
};

base::Result<AssetSet> load_assets(const std::string& directory, const Manifest& manifest, const game::Court& court, const settings::Settings& quality = {});

// Rebuilds one player's character from the coarse mesh. More bust or glutes means more subdivision over them, so the vertex and index
// counts can change: the GPU copy has to be replaced, not just refreshed.
// Draft skips the edge-collapse pass, which costs several times the shaping itself, and the baked occlusion (the mesh stays white): meant for
// while a slider is being dragged, with a Final call once it rests.
enum class Detail : std::uint8_t { Draft, Final };
base::Result<void> shape_character(AssetSet& set, game::Side side, const game::Proportions& shape, Detail detail = Detail::Final);

// Model quality caps the subdivision over the chest and seat and the triangle count of the simplified character (High is the full mesh).
// A change shapes both characters again from the proportions they were last given; the refinement cache is keyed by the capped levels,
// so it stays valid exactly when the new cap leaves them alone. The caller uploads character_model(side) of both sides again.
base::Result<void> set_model_quality(AssetSet& set, settings::Quality quality);

// Texture quality is the largest side the skin atlases are decoded at (see skin_size); a change decodes them again from the PNGs.
// The caller uploads set.skins again.
base::Result<void> set_texture_quality(AssetSet& set, settings::Quality quality);

// Gives the soft joints their share of the weight again, or takes it away; the characters are shaped again.
base::Result<void> set_soft_joints(AssetSet& set, bool on);

// Bakes the ambient occlusion into the characters' vertex colour, or leaves them white; they are shaped again. Every shaping afterwards
// (a slider moved, a quality change) bakes it again on the new surface.
base::Result<void> set_occlusion(AssetSet& set, bool on);

// All of the above for whatever differs from what the set holds.
base::Result<void> apply(AssetSet& set, const settings::Settings& settings);

}
