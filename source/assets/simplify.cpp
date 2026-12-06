#include "t6club/assets/simplify.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <numeric>
#include <meshoptimizer.h>

namespace T6::assets {

namespace {

constexpr std::size_t kMaxAttributes = 32;
constexpr std::size_t kSurfaceAttributes = 5;
constexpr float kUvWeight = 0.5f;
constexpr float kNormalWeight = 0.4f;
constexpr float kSkinWeight = 1.0f;

struct Attributes {
    std::vector<float> values;
    std::vector<float> weights;
    std::size_t count = 0;
};

// The simplifier takes at most 32 attributes, so joints that few vertices use are folded into their nearest parent that has a slot.
std::array<int, 256> skin_slots(const MeshData& mesh, const game::Skeleton& skeleton) {
    std::array<int, 256> usage{};
    for (const Vertex& v : mesh.vertices) {
        for (int k = 0; k < 4; ++k) usage[v.joints[k]] += v.weights[k] != 0;
    }
    std::array<int, 256> order{};
    std::iota(order.begin(), order.end(), 0);
    std::ranges::sort(order, [&](int a, int b) { return usage[a] > usage[b]; });

    std::array<int, 256> slot{};
    slot.fill(-1);
    const int budget = static_cast<int>(kMaxAttributes - kSurfaceAttributes);
    for (int rank = 0; rank < budget && usage[order[rank]] > 0; ++rank) slot[order[rank]] = rank;

    std::array<int, 256> folded = slot;
    for (int joint = 0; joint < static_cast<int>(skeleton.joints.size()); ++joint) {
        int owner = joint;
        while (owner >= 0 && slot[owner] < 0) owner = skeleton.joints[owner].parent;
        folded[joint] = owner >= 0 ? slot[owner] : -1;
    }
    return folded;
}

Attributes describe(const MeshData& mesh, const game::Skeleton& skeleton) {
    const std::array<int, 256> slot = skin_slots(mesh, skeleton);
    Attributes out;
    out.count = kMaxAttributes;
    out.values.assign(mesh.vertices.size() * out.count, 0.0f);
    out.weights.assign(out.count, kSkinWeight);
    out.weights[0] = out.weights[1] = kUvWeight;
    out.weights[2] = out.weights[3] = out.weights[4] = kNormalWeight;

    for (std::size_t i = 0; i < mesh.vertices.size(); ++i) {
        const Vertex& v = mesh.vertices[i];
        float* a = &out.values[i * out.count];
        a[0] = v.uv[0] / 65535.0f;
        a[1] = v.uv[1] / 65535.0f;
        for (int k = 0; k < 3; ++k) a[2 + k] = v.normal[k] / 127.0f;
        for (int k = 0; k < 4; ++k) {
            if (slot[v.joints[k]] >= 0) a[kSurfaceAttributes + slot[v.joints[k]]] += v.weights[k] / 255.0f;
        }
    }
    return out;
}

}

MeshData simplify(const MeshData& source, const game::Skeleton& skeleton, float error, std::size_t target_triangles) {
    if (source.vertices.empty() || source.indices.empty()) return source;
    const Attributes attributes = describe(source, skeleton);
    std::vector<unsigned int> wide(source.indices.begin(), source.indices.end());
    std::vector<unsigned int> reduced(wide.size());
    const std::size_t kept = meshopt_simplifyWithAttributes(
        reduced.data(), wide.data(), wide.size(),
        &source.vertices[0].position[0], source.vertices.size(), sizeof(Vertex),
        attributes.values.data(), attributes.count * sizeof(float), attributes.weights.data(), attributes.count,
        nullptr, target_triangles * 3, error, meshopt_SimplifyErrorAbsolute, nullptr);
    reduced.resize(kept);

    constexpr std::uint32_t kUnmapped = ~0u;
    std::vector<std::uint32_t> remap(source.vertices.size(), kUnmapped);
    MeshData out;
    out.indices.reserve(kept);
    for (unsigned int index : reduced) {
        if (remap[index] == kUnmapped) {
            remap[index] = static_cast<std::uint32_t>(out.vertices.size());
            out.vertices.push_back(source.vertices[index]);
        }
        out.indices.push_back(static_cast<std::uint16_t>(remap[index]));
    }
    return out;
}

}
