#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <vector>

#include "t6club/game/side.hpp"
#include "t6club/game/skeleton.hpp"
#include "t6club/game/skin.hpp"
#include "t6club/base/math.hpp"

namespace T6::game {

enum class ModelId : std::uint8_t { Floor, Table, CharacterHome, CharacterAway, Ball, Paddle, SkirtHome, SkirtAway };

inline constexpr std::size_t kModelCount = 8;

// A skirt is a ring of sectors from the waist down to the hem; its points are simulated every frame and handed to the renderer in
// the character's own space (one unit tall).
inline constexpr int kSkirtSectors = 20;
inline constexpr int kSkirtRings = 5;

struct SkirtShape {
    std::array<base::Vec3, kSkirtSectors * kSkirtRings> position;
};

constexpr ModelId character_model(Side side) { return side == Side::Home ? ModelId::CharacterHome : ModelId::CharacterAway; }
constexpr ModelId skirt_model(Side side) { return side == Side::Home ? ModelId::SkirtHome : ModelId::SkirtAway; }

struct Prop {
    ModelId model;
    base::Mat4 transform;
    std::optional<Skin> skin;
    int pose = -1;
};

struct Camera {
    base::Mat4 view;
    float fov_y;
    float near_plane;
    float far_plane;
};

struct Scene {
    Camera camera;
    base::Vec3 sun;
    base::Vec3 sky;
    std::vector<Prop> props;
    std::array<SkinPalette, 2> palettes;
    std::array<SkirtShape, 2> skirts;
};

}
