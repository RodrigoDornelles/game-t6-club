#pragma once

#include <array>
#include <map>

#include "t6club/assets/mesh_data.hpp"

namespace T6::assets {

using Vec = std::array<float, 3>;

inline Vec operator+(const Vec& a, const Vec& b) { return {a[0] + b[0], a[1] + b[1], a[2] + b[2]}; }
inline Vec operator-(const Vec& a, const Vec& b) { return {a[0] - b[0], a[1] - b[1], a[2] - b[2]}; }
inline Vec operator*(const Vec& a, float s) { return {a[0] * s, a[1] * s, a[2] * s}; }
inline float dot(const Vec& a, const Vec& b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
inline Vec cross(const Vec& a, const Vec& b) { return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]}; }
Vec normalized(const Vec& v);

// Positions closer than 1e-4 are the same place: duplicated vertices (UV seams, hard edges) must be treated alike.
using PositionKey = std::array<int, 3>;
PositionKey position_key(const Vec& p);

// Duplicated vertices (UV seams, hard edges) share a position, so a normal averaged across them
// keeps anything derived from it identical on both sides and the surface closed.
class WeldedNormals {
public:
    explicit WeldedNormals(const MeshData& mesh);

    // Zero when the position belongs to no triangle.
    Vec at(const Vec& position) const;

private:
    std::map<std::array<int, 3>, Vec> sums_;
};

}
