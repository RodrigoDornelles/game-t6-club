#pragma once

#include "t6club/assets/mesh_data.hpp"

namespace T6::assets {

// Bakes ambient occlusion into the vertex colour (a grey multiplier, white where nothing shades the surface): armpits, under the chin, the
// groin, under the bust and every fold come out darker, and a convex surface stays white. It reads the mesh as it is, at rest, and costs
// time proportional to its vertices and edges (no rays): where a vertex sits below the average of its neighbours, smoothing the mesh would
// raise it, and the height it would gain is how deep the dent is. Vertices that share a position (UV seams) are shaded alike.
void bake_occlusion(MeshData& mesh);

}
