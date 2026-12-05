#include "assets/asset_set.hpp"

#include "assets/body_shape.hpp"
#include "assets/files.hpp"
#include "assets/glb_import.hpp"
#include "assets/procedural.hpp"
#include "assets/simplify.hpp"
#include "assets/skin_import.hpp"
#include "assets/subdivide.hpp"

#include <algorithm>
#include <cmath>

namespace pingping::assets {

namespace {

// Every character comes from the same rig, reshaped by that player's proportions.
constexpr const char* kBaseRig = "body.glb";
constexpr float kSubdivisionRoundness = 0.75f;

// Subdividing makes room for the shape; once the shape is final, edges that no longer carry any of it are collapsed again.
constexpr float kSimplifyError = 0.001f;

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
    bind_soft_weights(mesh, set.skeleton);
    remove_thumb(mesh, set.skeleton, "LeftHandThumb1", "LeftHandThumb2");
    remove_thumb(mesh, set.skeleton, "RightHandThumb1", "RightHandThumb2");
    set.refined[index] = std::move(mesh);
    set.levels[index] = {chest, glutes};
    return {};
}

}

base::Result<void> shape_character(AssetSet& set, game::Side side, const game::Proportions& shape, Detail detail) {
    const std::size_t index = game::index_of(side);
    const int chest = chest_levels(shape.bust);
    const int glutes = glute_levels(shape.glutes);
    if (set.levels[index][0] != chest || set.levels[index][1] != glutes) {
        if (auto refined = refine(set, index, chest, glutes); !refined) return refined;
    }

    MeshData mesh = set.refined[index];
    shape_body(mesh, shape);
    set[game::character_model(side)] = detail == Detail::Final ? simplify(mesh, set.skeleton, kSimplifyError) : std::move(mesh);
    return {};
}

base::Result<AssetSet> load_assets(const std::string& directory, const Manifest& manifest, const game::Court& court) {
    AssetSet set;
    set[game::ModelId::Floor] = build_floor();
    set[game::ModelId::Table] = build_table(court);
    set[game::ModelId::Ball] = build_ball();
    set[game::ModelId::Paddle] = build_paddle();

    auto rig = import_character_glb(join_path(directory, kBaseRig));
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

    for (game::Skin skin : game::kSkins) {
        auto texture = import_skin_png(join_path(directory, "Skins/" + std::string{game::name_of(skin)} + ".png"));
        if (!texture) return std::unexpected{std::move(texture.error())};
        set.skins[game::index_of(skin)] = std::move(*texture);
    }

    auto vertex = read_file(join_path(directory, "shaders/lit.vert"));
    if (!vertex) return std::unexpected{std::move(vertex.error())};
    auto fragment = read_file(join_path(directory, "shaders/lit.frag"));
    if (!fragment) return std::unexpected{std::move(fragment.error())};
    set.lit = {std::move(*vertex), std::move(*fragment)};
    return set;
}

}
