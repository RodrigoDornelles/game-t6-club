#include "t6club/assets/asset_set.hpp"

#include "t6club/assets/body_shape.hpp"
#include "t6club/assets/files.hpp"
#include "t6club/assets/layout.hpp"
#include "t6club/assets/glb_import.hpp"
#include "t6club/assets/occlusion.hpp"
#include "t6club/assets/procedural.hpp"
#include "t6club/assets/simplify.hpp"
#include "t6club/assets/skin_import.hpp"
#include "t6club/assets/subdivide.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace T6::assets {

namespace {

// Every character comes from the same rig, reshaped by that player's proportions.
constexpr const char* kBaseRig = "body.glb";
constexpr float kSubdivisionRoundness = 0.75f;

// Subdividing makes room for the shape; once the shape is final, edges that no longer carry any of it are collapsed again. The lower levels
// also stop at a triangle count, which the larger error lets them reach.
struct ModelBudget {
    float error;
    std::size_t triangles;
    int chest_levels;
    int glute_levels;
};

constexpr std::array<ModelBudget, 3> kModelBudgets{{
    {0.010f, 2000, 2, 1},
    {0.004f, 4000, 3, 2},
    {0.001f, 0, 4, 3},
}};

const ModelBudget& budget_of(settings::Quality quality) { return kModelBudgets[static_cast<std::size_t>(quality)]; }

// The chest front and the back of the hips get extra levels so a bust or a cheek can be round without paying for them on the whole body.
constexpr Box kChest{{-0.20f, 0.57f, 0.02f}, {0.20f, 0.83f, 0.24f}};
constexpr Box kGlutes{{-0.15f, 0.30f, -0.20f}, {0.15f, 0.61f, 0.04f}};

// One more level every time the base doubles in width, so the faces stay as small however big the breast gets.
int chest_levels(float bust) { return std::clamp(2 + static_cast<int>(game::reversal(bust) > 0.0f) + static_cast<int>(std::ceil(std::log2(game::bust_radius(bust) / 0.05f))), 2, 4); }
int glute_levels(float glutes) { return std::clamp(static_cast<int>(std::ceil(std::log2(1.0f + game::cheek_depth(glutes) / 0.02f))), 0, 3); }

base::Result<void> refine(AssetSet& set, std::size_t index, int chest, int glutes) {
    MeshData mesh = set.character_coarse;
    for (int level = 0; level < chest; ++level) {
        auto next = subdivide(mesh, kSubdivisionRoundness, kChest);
        if (!next) return std::unexpected{std::move(next.error())};
        mesh = std::move(*next);
    }
    for (int level = 0; level < glutes; ++level) {
        auto next = subdivide(mesh, kSubdivisionRoundness, kGlutes);
        if (!next) return std::unexpected{std::move(next.error())};
        mesh = std::move(*next);
    }
    if (set.soft_joints) bind_soft_weights(mesh, set.skeleton);
    remove_thumb(mesh, set.skeleton, "LeftHandThumb1", "LeftHandThumb2");
    remove_thumb(mesh, set.skeleton, "RightHandThumb1", "RightHandThumb2");
    set.refined[index] = std::move(mesh);
    set.levels[index] = {chest, glutes};
    return {};
}

}

base::Result<void> shape_character(AssetSet& set, game::Side side, const game::Proportions& shape, Detail detail) {
    const std::size_t index = game::index_of(side);
    const ModelBudget& budget = budget_of(set.models);
    const int chest = std::min(chest_levels(shape.bust), budget.chest_levels);
    const int glutes = std::min(glute_levels(shape.glutes), budget.glute_levels);
    set.shapes[index] = shape;
    if (set.levels[index][0] != chest || set.levels[index][1] != glutes) {
        if (auto refined = refine(set, index, chest, glutes); !refined) return refined;
    }

    MeshData mesh = set.refined[index];
    shape_body(mesh, shape);
    if (detail == Detail::Final) {
        mesh = simplify(mesh, set.skeleton, budget.error, budget.triangles);
        if (set.occlusion) bake_occlusion(mesh);
    }
    set[game::character_model(side)] = std::move(mesh);
    return {};
}

base::Result<void> set_model_quality(AssetSet& set, settings::Quality quality) {
    if (set.models == quality) return {};
    set.models = quality;
    for (game::Side side : game::kSides) {
        if (auto shaped = shape_character(set, side, set.shapes[game::index_of(side)]); !shaped) return shaped;
    }
    return {};
}

base::Result<void> set_texture_quality(AssetSet& set, settings::Quality quality) {
    if (set.textures == quality && !set.skins[0].pixels.empty()) return {};
    std::array<TextureData, game::kSkins.size()> decoded;
    for (game::Skin skin : game::kSkins) {
        auto texture = import_skin_png(join_path(join_path(set.directory, kSkinsDirectory), std::string{game::name_of(skin)} + ".png"), skin_size(quality));
        if (!texture) return std::unexpected{std::move(texture.error())};
        decoded[game::index_of(skin)] = std::move(*texture);
    }
    set.skins = std::move(decoded);
    set.textures = quality;
    return {};
}

base::Result<void> set_soft_joints(AssetSet& set, bool on) {
    if (set.soft_joints == on) return {};
    set.soft_joints = on;
    set.levels = {{{-1, -1}, {-1, -1}}};
    for (game::Side side : game::kSides) {
        if (auto shaped = shape_character(set, side, set.shapes[game::index_of(side)]); !shaped) return shaped;
    }
    return {};
}

base::Result<void> set_occlusion(AssetSet& set, bool on) {
    if (set.occlusion == on) return {};
    set.occlusion = on;
    for (game::Side side : game::kSides) {
        if (auto shaped = shape_character(set, side, set.shapes[game::index_of(side)]); !shaped) return shaped;
    }
    return {};
}

base::Result<void> apply(AssetSet& set, const settings::Settings& settings) {
    if (auto shadows = set_occlusion(set, settings.shadows != settings::Shadows::Off); !shadows) return shadows;
    if (auto bounce = set_soft_joints(set, settings.bounce == settings::Bounce::On); !bounce) return bounce;
    if (auto textures = set_texture_quality(set, settings.textures); !textures) return textures;
    return set_model_quality(set, settings.models);
}

base::Result<AssetSet> load_assets(const std::string& directory, const Manifest& manifest, const game::Court& court, const settings::Settings& quality) {
    AssetSet set;
    set.directory = directory;
    set.court = court;
    set.models = quality.models;
    set.soft_joints = quality.bounce == settings::Bounce::On;
    set.occlusion = quality.shadows != settings::Shadows::Off;
    set[game::ModelId::Floor] = build_floor();
    set[game::ModelId::Table] = build_table(court);
    set[game::ModelId::Ball] = build_ball();
    set[game::ModelId::Paddle] = build_paddle();

    auto rig = import_character_glb(join_path(join_path(directory, kModelsDirectory), kBaseRig));
    if (!rig) return std::unexpected{std::move(rig.error())};
    set.skeleton = std::move(rig->skeleton);
    auto dense = subdivide(rig->mesh, kSubdivisionRoundness);
    if (!dense) return std::unexpected{std::move(dense.error())};

    std::array<std::uint16_t, 2> pants{};
    float nearest = 1e9f;
    for (const Vertex& v : dense->vertices) {
        const float dx = std::fabs(v.position[0]) - 0.07f, dy = v.position[1] - 0.38f, dz = v.position[2];
        const float distance = dx * dx + dy * dy + dz * dz;
        if (distance < nearest) {
            nearest = distance;
            pants = v.uv;
        }
    }
    set[game::ModelId::SkirtHome] = build_skirt(pants);
    set[game::ModelId::SkirtAway] = build_skirt(pants);

    if (!add_soft_joints(*dense, set.skeleton)) return base::fail("character has no room for soft-tissue joints");
    set.character_coarse = std::move(*dense);
    if (auto shaped = shape_character(set, game::Side::Home, manifest.roster.home.shape); !shaped) return std::unexpected{std::move(shaped.error())};
    if (auto shaped = shape_character(set, game::Side::Away, manifest.roster.away.shape); !shaped) return std::unexpected{std::move(shaped.error())};

    if (auto textures = set_texture_quality(set, quality.textures); !textures) return std::unexpected{std::move(textures.error())};

    for (auto [target, name] : {std::pair{&set.lit, "lit"}, std::pair{&set.blob, "blob"}}) {
        auto vertex = read_file(join_path(join_path(directory, kShadersDirectory), std::string{name} + ".vert"));
        if (!vertex) return std::unexpected{std::move(vertex.error())};
        auto fragment = read_file(join_path(join_path(directory, kShadersDirectory), std::string{name} + ".frag"));
        if (!fragment) return std::unexpected{std::move(fragment.error())};
        *target = {std::move(*vertex), std::move(*fragment)};
    }
    return set;
}

}
