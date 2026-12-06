#include "t6club/assets/mesh_geometry.hpp"

#include <cmath>

namespace T6::assets {

PositionKey position_key(const Vec& p) {
    return {static_cast<int>(std::lround(p[0] * 10000.0f)), static_cast<int>(std::lround(p[1] * 10000.0f)), static_cast<int>(std::lround(p[2] * 10000.0f))};
}

Vec normalized(const Vec& v) {
    const float length = std::sqrt(dot(v, v));
    return length > 0.0f ? v * (1.0f / length) : Vec{};
}

WeldedNormals::WeldedNormals(const MeshData& mesh) {
    for (std::size_t i = 0; i + 2 < mesh.indices.size(); i += 3) {
        const Vec& a = mesh.vertices[mesh.indices[i]].position;
        const Vec& b = mesh.vertices[mesh.indices[i + 1]].position;
        const Vec& c = mesh.vertices[mesh.indices[i + 2]].position;
        const Vec area_weighted = cross(b - a, c - a);
        for (const Vec* corner : {&a, &b, &c}) {
            Vec& sum = sums_[position_key(*corner)];
            sum = sum + area_weighted;
        }
    }
}

Vec WeldedNormals::at(const Vec& position) const {
    const auto found = sums_.find(position_key(position));
    return found == sums_.end() ? Vec{} : normalized(found->second);
}

}
