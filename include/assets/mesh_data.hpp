#pragma once

#include <array>
#include <cstdint>
#include <vector>

namespace pingping::assets {

struct Vertex {
    std::array<float, 3> position;
    std::array<std::int8_t, 4> normal;
    std::array<std::uint8_t, 4> color;
    std::array<std::uint16_t, 2> uv;
    std::array<std::uint8_t, 4> joints{};
    std::array<std::uint8_t, 4> weights{};
};
static_assert(sizeof(Vertex) == 32, "vertex layout is consumed by GL attribute offsets");

struct MeshData {
    std::vector<Vertex> vertices;
    std::vector<std::uint16_t> indices;
};

}
