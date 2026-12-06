#pragma once

#include <optional>

#include "t6club/assets/mesh_data.hpp"
#include "t6club/assets/mesh_geometry.hpp"
#include "t6club/base/result.hpp"

namespace T6::assets {

struct Box {
    Vec min;
    Vec max;
};

// One level. New vertices are pulled toward the tangent planes of their edge's endpoints (Phong tessellation)
// so silhouettes round off; roundness 0 is plain midpoints, 1 the full pull.
// Without a region every triangle becomes four. With one, only triangles whose centroid lies inside the box
// are split that way, and their neighbours are cut just enough (two or three triangles) to stay watertight.
base::Result<MeshData> subdivide(const MeshData& source, float roundness, const std::optional<Box>& region = std::nullopt);

}
