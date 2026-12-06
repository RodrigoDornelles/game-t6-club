#include "t6club/assets/subdivide.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <set>
#include <tuple>
#include <unordered_map>
#include <utility>

#include "t6club/assets/mesh_geometry.hpp"

namespace T6::assets {

namespace {

Vec decode_normal(const Vertex& v) {
    return {static_cast<float>(v.normal[0]) / 127.0f, static_cast<float>(v.normal[1]) / 127.0f, static_cast<float>(v.normal[2]) / 127.0f};
}

// Edges are matched by position, not index: a UV seam is two index pairs but one physical edge, and both sides must agree on splitting it.
using EdgeKey = std::pair<PositionKey, PositionKey>;

EdgeKey edge_key(const Vertex& a, const Vertex& b) {
    const PositionKey ka = position_key(a.position);
    const PositionKey kb = position_key(b.position);
    return ka < kb ? EdgeKey{ka, kb} : EdgeKey{kb, ka};
}

bool inside(const Box& box, const Vec& p) {
    for (int axis = 0; axis < 3; ++axis) {
        if (p[axis] < box.min[axis] || p[axis] > box.max[axis]) return false;
    }
    return true;
}

// Two vertices rarely share the same four joints, so the midpoint keeps the four strongest influences of the union.
void blend_skin(const Vertex& a, const Vertex& b, Vertex& out) {
    std::array<std::pair<int, int>, 8> entries{};
    int count = 0;
    for (const Vertex* source : {&a, &b}) {
        for (int k = 0; k < 4; ++k) {
            if (source->weights[k] == 0) continue;
            int slot = 0;
            while (slot < count && entries[slot].first != source->joints[k]) ++slot;
            if (slot == count) entries[count++] = {source->joints[k], 0};
            entries[slot].second += source->weights[k];
        }
    }
    std::sort(entries.begin(), entries.begin() + count, [](const auto& l, const auto& r) { return l.second > r.second; });

    int total = 0;
    const int kept = std::min(count, 4);
    for (int k = 0; k < kept; ++k) total += entries[k].second;
    out.joints = {};
    out.weights = {255, 0, 0, 0};
    if (total == 0) return;

    int assigned = 0;
    for (int k = 0; k < kept; ++k) {
        out.joints[k] = static_cast<std::uint8_t>(entries[k].first);
        out.weights[k] = static_cast<std::uint8_t>(entries[k].second * 255 / total);
        assigned += out.weights[k];
    }
    out.weights[0] = static_cast<std::uint8_t>(out.weights[0] + (255 - assigned));
}

std::uint8_t average(std::uint8_t a, std::uint8_t b) { return static_cast<std::uint8_t>((a + b + 1) / 2); }

}

base::Result<MeshData> subdivide(const MeshData& source, float roundness, const std::optional<Box>& region) {
    const WeldedNormals welded{source};

    MeshData result;
    result.vertices = source.vertices;
    result.indices.reserve(source.indices.size() * 4);

    std::unordered_map<std::uint32_t, std::uint16_t> midpoints;
    bool overflow = false;

    const auto midpoint = [&](std::uint16_t a, std::uint16_t b) -> std::uint16_t {
        const std::uint32_t key = (static_cast<std::uint32_t>(std::min(a, b)) << 16) | std::max(a, b);
        if (const auto found = midpoints.find(key); found != midpoints.end()) return found->second;

        if (result.vertices.size() >= std::numeric_limits<std::uint16_t>::max()) {
            overflow = true;
            return 0;
        }

        const Vertex& va = source.vertices[a];
        const Vertex& vb = source.vertices[b];
        const Vec flat = (va.position + vb.position) * 0.5f;
        const Vec na = welded.at(va.position);
        const Vec nb = welded.at(vb.position);
        const Vec pulled = flat - (na * dot(flat - va.position, na) + nb * dot(flat - vb.position, nb)) * (0.5f * roundness);
        const Vec normal = normalized(decode_normal(va) + decode_normal(vb));

        Vertex made{};
        made.position = pulled;
        for (int axis = 0; axis < 3; ++axis) made.normal[axis] = static_cast<std::int8_t>(std::lround(normal[axis] * 127.0f));
        for (int channel = 0; channel < 4; ++channel) made.color[channel] = average(va.color[channel], vb.color[channel]);
        blend_skin(va, vb, made);
        for (int axis = 0; axis < 2; ++axis) made.uv[axis] = static_cast<std::uint16_t>((static_cast<std::uint32_t>(va.uv[axis]) + vb.uv[axis]) / 2);

        const auto index = static_cast<std::uint16_t>(result.vertices.size());
        result.vertices.push_back(made);
        midpoints.emplace(key, index);
        return index;
    };

    std::set<EdgeKey> split;
    for (std::size_t i = 0; i + 2 < source.indices.size(); i += 3) {
        const Vertex& va = source.vertices[source.indices[i]];
        const Vertex& vb = source.vertices[source.indices[i + 1]];
        const Vertex& vc = source.vertices[source.indices[i + 2]];
        if (region && !inside(*region, (va.position + vb.position + vc.position) * (1.0f / 3.0f))) continue;
        for (const EdgeKey& edge : {edge_key(va, vb), edge_key(vb, vc), edge_key(vc, va)}) split.insert(edge);
    }

    const auto emit = [&](std::uint16_t a, std::uint16_t b, std::uint16_t c) {
        for (std::uint16_t index : {a, b, c}) result.indices.push_back(index);
    };

    for (std::size_t i = 0; i + 2 < source.indices.size(); i += 3) {
        std::uint16_t a = source.indices[i];
        std::uint16_t b = source.indices[i + 1];
        std::uint16_t c = source.indices[i + 2];
        const auto is_split = [&](std::uint16_t from, std::uint16_t to) { return !region || split.count(edge_key(source.vertices[from], source.vertices[to])) > 0; };
        bool on_ab = is_split(a, b);
        bool on_bc = is_split(b, c);
        bool on_ca = is_split(c, a);
        const int count = static_cast<int>(on_ab) + static_cast<int>(on_bc) + static_cast<int>(on_ca);

        if (count == 0) {
            emit(a, b, c);
        } else if (count == 3) {
            const std::uint16_t ab = midpoint(a, b);
            const std::uint16_t bc = midpoint(b, c);
            const std::uint16_t ca = midpoint(c, a);
            emit(a, ab, ca);
            emit(b, bc, ab);
            emit(c, ca, bc);
            emit(ab, bc, ca);
        } else {
            // Rotating the corners keeps the winding; it puts the lone split edge on ab, or the lone unsplit edge on ca.
            while (count == 1 ? !on_ab : on_ca) {
                std::tie(a, b, c, on_ab, on_bc, on_ca) = std::make_tuple(b, c, a, on_bc, on_ca, on_ab);
            }
            if (count == 1) {
                const std::uint16_t ab = midpoint(a, b);
                emit(a, ab, c);
                emit(ab, b, c);
            } else {
                const std::uint16_t ab = midpoint(a, b);
                const std::uint16_t bc = midpoint(b, c);
                emit(ab, b, bc);
                emit(a, ab, bc);
                emit(a, bc, c);
            }
        }
    }

    if (overflow) return base::fail("subdivided mesh exceeds 16-bit indices");
    return result;
}

}
