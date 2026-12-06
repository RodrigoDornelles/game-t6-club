#pragma once

#include "t6club/game/side.hpp"
#include "t6club/base/math.hpp"

namespace T6::game {

// ITTF regulation table, in meters. The table's long axis is Z, its center is the origin.
struct Court {
    float length = 2.74f;
    float width = 1.525f;
    float surface_height = 0.76f;
    float net_height = 0.1525f;
    float net_overhang = 0.1525f;
    float run_off = 1.25f;

    constexpr base::Vec3 stand_position(Side side) const {
        const float direction = side == Side::Home ? -1.0f : 1.0f;
        return {0.0f, 0.0f, direction * (length * 0.5f + run_off)};
    }
};

}
