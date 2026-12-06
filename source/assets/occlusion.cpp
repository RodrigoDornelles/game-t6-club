#include "t6club/assets/occlusion.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>
#include <meshoptimizer.h>

#include "t6club/assets/mesh_geometry.hpp"

namespace T6::assets {

namespace {

// How far a surface can bend away from a vertex and still shade it, in metres: a fold of radius R shades by reach / R, a flat or convex
// surface not at all. Measured once after a single smoothing pass and once after several, which sees the broader folds.
constexpr float kNearReach = 0.030f;
constexpr float kFarReach = 0.060f;
constexpr float kNearWeight = 0.65f;
constexpr float kFarWeight = 0.65f;
constexpr int kFarPasses = 5;
constexpr float kPullToNeighbours = 0.5f;
// The occlusion itself is spread over the neighbours so the mesh's own tessellation does not show, and never takes more than this from the light.
constexpr int kSpreadPasses = 2;
constexpr float kDarkest = 0.40f;

// The vertices as one table of neighbours: row i of `to` lists, between `first[i]` and `first[i + 1]`, every vertex joined to i by an edge.
struct Graph {
    std::vector<std::uint32_t> first;
    std::vector<std::uint32_t> to;
};

Graph graph_of(std::size_t count, const std::vector<std::uint32_t>& corner) {
    Graph graph;
    graph.first.assign(count + 1, 0);
    for (std::size_t i = 0; i + 2 < corner.size(); i += 3) {
        for (std::size_t k = 0; k < 3; ++k) {
            ++graph.first[corner[i + k] + 1];
            ++graph.first[corner[i + (k + 1) % 3] + 1];
        }
    }
    for (std::size_t i = 0; i < count; ++i) graph.first[i + 1] += graph.first[i];
    graph.to.resize(graph.first[count]);
    std::vector<std::uint32_t> filled(graph.first.begin(), graph.first.end() - 1);
    for (std::size_t i = 0; i + 2 < corner.size(); i += 3) {
        for (std::size_t k = 0; k < 3; ++k) {
            const std::uint32_t a = corner[i + k];
            const std::uint32_t b = corner[i + (k + 1) % 3];
            graph.to[filled[a]++] = b;
            graph.to[filled[b]++] = a;
        }
    }
    return graph;
}

template <class T, class Mix>
void smooth(const Graph& graph, const std::vector<T>& from, std::vector<T>& into, Mix mix) {
    for (std::size_t i = 0; i + 1 < graph.first.size(); ++i) {
        const std::uint32_t begin = graph.first[i];
        const std::uint32_t end = graph.first[i + 1];
        if (begin == end) {
            into[i] = from[i];
            continue;
        }
        T mean{};
        for (std::uint32_t e = begin; e < end; ++e) mean = mean + from[graph.to[e]];
        into[i] = mix(from[i], mean * (1.0f / static_cast<float>(end - begin)));
    }
}

}

void bake_occlusion(MeshData& mesh) {
    const std::size_t count = mesh.vertices.size();
    if (count == 0 || mesh.indices.size() < 3) return;

    std::vector<std::uint32_t> weld(count);
    const std::size_t places = meshopt_generateVertexRemap(weld.data(), nullptr, count, &mesh.vertices[0].position[0], count, sizeof(Vertex));
    std::vector<std::uint32_t> corner(mesh.indices.size());
    for (std::size_t i = 0; i < corner.size(); ++i) corner[i] = weld[mesh.indices[i]];

    std::vector<Vec> position(places);
    for (std::size_t i = 0; i < count; ++i) position[weld[i]] = mesh.vertices[i].position;

    std::vector<Vec> normal(places, Vec{0.0f, 0.0f, 0.0f});
    for (std::size_t i = 0; i + 2 < corner.size(); i += 3) {
        const Vec& a = position[corner[i]];
        const Vec face = cross(position[corner[i + 1]] - a, position[corner[i + 2]] - a);
        for (std::size_t k = 0; k < 3; ++k) normal[corner[i + k]] = normal[corner[i + k]] + face;
    }
    for (Vec& n : normal) n = normalized(n);

    const Graph graph = graph_of(places, corner);
    const auto relax = [](const Vec& at, const Vec& mean) { return at + (mean - at) * kPullToNeighbours; };

    // Dividing a vertex's displacement by the square of its edge length turns it into a curvature (1 / radius of the fold), so the result
    // does not depend on how finely the mesh happens to be cut there.
    std::vector<float> edge2(places, 1.0f);
    for (std::size_t i = 0; i < places; ++i) {
        float sum = 0.0f;
        for (std::uint32_t e = graph.first[i]; e < graph.first[i + 1]; ++e) {
            const Vec d = position[graph.to[e]] - position[i];
            sum += dot(d, d);
        }
        if (graph.first[i + 1] > graph.first[i]) edge2[i] = std::max(sum / static_cast<float>(graph.first[i + 1] - graph.first[i]), 1e-8f);
    }
    const auto curvature = [&](const std::vector<Vec>& moved, std::size_t i, float passes) {
        return 2.0f * dot(moved[i] - position[i], normal[i]) / (passes * kPullToNeighbours * edge2[i]);
    };

    std::vector<Vec> rounded(places);
    std::vector<Vec> scratch(places);
    smooth(graph, position, rounded, relax);
    std::vector<float> dent(places);
    for (std::size_t i = 0; i < places; ++i) dent[i] = kNearWeight * std::clamp(curvature(rounded, i, 1.0f) * kNearReach, 0.0f, 1.0f);
    for (int pass = 0; pass < kFarPasses; ++pass) {
        smooth(graph, rounded, scratch, relax);
        rounded.swap(scratch);
    }
    for (std::size_t i = 0; i < places; ++i) dent[i] += kFarWeight * std::clamp(curvature(rounded, i, static_cast<float>(kFarPasses + 1)) * kFarReach, 0.0f, 1.0f);

    std::vector<float> spread(places);
    for (int pass = 0; pass < kSpreadPasses; ++pass) {
        smooth(graph, dent, spread, [](float at, float mean) { return 0.5f * (at + mean); });
        dent.swap(spread);
    }

    for (std::size_t i = 0; i < count; ++i) {
        const float light = 1.0f - kDarkest * std::min(dent[weld[i]], 1.0f);
        const auto grey = static_cast<std::uint8_t>(std::lround(light * 255.0f));
        mesh.vertices[i].color = {grey, grey, grey, 255};
    }
}

}
