#pragma once

#include "assets/mesh_data.hpp"
#include "game/skeleton.hpp"

namespace pingping::assets {

// Edge collapse driven by quadric error. The error is the largest distance, in model units, a vertex may move
// when its edge collapses; UV seams, skin weights and normals count as part of that distance, so a collapse
// that would smear the texture, the skinning or the shading is paid for as if the surface had moved.
MeshData simplify(const MeshData& source, const game::Skeleton& skeleton, float error);

}
