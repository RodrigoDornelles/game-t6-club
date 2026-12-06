#pragma once

#include <cstddef>

#include "t6club/assets/mesh_data.hpp"
#include "t6club/game/skeleton.hpp"

namespace T6::assets {

// Edge collapse driven by quadric error. The error is the largest distance, in model units, a vertex may move
// when its edge collapses; UV seams, skin weights and normals count as part of that distance, so a collapse
// that would smear the texture, the skinning or the shading is paid for as if the surface had moved.
// target_triangles, when not 0, keeps collapsing past what the error alone would allow until that many triangles remain or the error runs
// out, so give it a generous error.
MeshData simplify(const MeshData& source, const game::Skeleton& skeleton, float error, std::size_t target_triangles = 0);

}
