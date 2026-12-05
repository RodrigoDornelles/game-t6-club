#pragma once

#include <string>

#include "assets/mesh_data.hpp"
#include "base/result.hpp"
#include "game/skeleton.hpp"

namespace pingping::assets {

struct CharacterRig {
    MeshData mesh;
    game::Skeleton skeleton;
};

// The mesh comes out in its bind pose, one unit tall with its feet at the origin, and the skeleton is moved
// into that same space. Joints are reordered parents first and the vertex joint indices follow.
base::Result<CharacterRig> import_character_glb(const std::string& path);

}
