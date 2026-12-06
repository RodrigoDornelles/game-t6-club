#pragma once

#include "t6club/game/proportions.hpp"
#include "t6club/assets/mesh_data.hpp"
#include "t6club/game/skeleton.hpp"

namespace T6::assets {

// Expects the mesh as import_character_glb leaves it: one unit tall, feet on y = 0, facing +Z.
void shape_body(MeshData& mesh, const game::Proportions& proportions);

// Soft tissue: four joints with no bones behind them (BustLeft, BustRight, GluteLeft, GluteRight). add_soft_joints appends them to the
// skeleton once, dropping unused rig controls to make room; bind_soft_weights then hands them part of the weight of the vertices over
// each breast and cheek of any mesh made from the same neutral bind pose. The animator moves them with springs.
bool add_soft_joints(const MeshData& mesh, game::Skeleton& skeleton);
void bind_soft_weights(MeshData& mesh, const game::Skeleton& skeleton);

// The mesh hands are mittens with a stiff thumb that only gets in the way; this folds the vertices that belong to the named
// thumb joints into the thumb's root, which leaves degenerate triangles nobody can see.
void remove_thumb(MeshData& mesh, const game::Skeleton& skeleton, const char* first_joint, const char* second_joint);

}
