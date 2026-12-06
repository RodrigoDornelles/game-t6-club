#pragma once

#include <array>
#include <string>
#include <string_view>
#include <vector>

#include "t6club/base/math.hpp"

namespace T6::game {

inline constexpr std::size_t kMaxJoints = 48;

struct Joint {
    std::string name;
    int parent;
    base::Vec3 offset;
    base::Mat3 rotation;
};

// Joints are stored parents first. Offsets are in the character's own space, one unit tall with the feet on y = 0.
struct Skeleton {
    std::vector<Joint> joints;
    std::vector<base::Vec3> bind_position;
    std::vector<base::Mat3> bind_rotation;

    void finalize();
    int find(std::string_view name) const;
};

// One 3x4 row-major matrix per joint, laid out as GLSL vec4 rows: world pose times the inverse bind pose.
struct SkinPalette {
    std::array<float, kMaxJoints * 12> rows{};
};

}
