#pragma once

#include "t6club/game/court.hpp"
#include "t6club/assets/mesh_data.hpp"

namespace T6::assets {

MeshData build_table(const game::Court& court);

MeshData build_floor();

MeshData build_ball();

// Built in the character's own space, where one unit is a standing player's height.
MeshData build_paddle();

// Topology of a skirt (an outer and an inner face over the sectors and rings of game::SkirtShape); the positions are rewritten every
// frame by the renderer, so only the colors and the index list matter here. Vertex index is (face * sectors + sector) * rings + ring.
MeshData build_skirt(std::array<std::uint16_t, 2> uv);

}
