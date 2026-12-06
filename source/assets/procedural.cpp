#include "t6club/assets/procedural.hpp"

#include <cmath>

#include "t6club/base/math.hpp"
#include "t6club/game/body.hpp"
#include "t6club/game/rally.hpp"
#include "t6club/game/scene.hpp"

namespace T6::assets {

namespace {

using base::Vec3;

struct Rgb {
    float r, g, b;
};

struct Face {
    Vec3 normal;
    Vec3 u;
    Vec3 v;
};

// u x v == normal, so (-u-v, +u-v, +u+v, -u+v) winds counter-clockwise seen from outside.
constexpr Face kFaces[6] = {
    {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}},
    {{-1, 0, 0}, {0, 0, 1}, {0, 1, 0}},
    {{0, 1, 0}, {0, 0, 1}, {1, 0, 0}},
    {{0, -1, 0}, {1, 0, 0}, {0, 0, 1}},
    {{0, 0, 1}, {1, 0, 0}, {0, 1, 0}},
    {{0, 0, -1}, {0, 1, 0}, {1, 0, 0}},
};

float extent_along(Vec3 half, Vec3 axis) { return std::fabs(axis.x) * half.x + std::fabs(axis.y) * half.y + std::fabs(axis.z) * half.z; }

std::uint8_t byte_of(float v) { return static_cast<std::uint8_t>(std::lround(v * 255.0f)); }

void append_box(MeshData& mesh, Vec3 center, Vec3 half, Rgb color) {
    for (const Face& face : kFaces) {
        const Vec3 origin = center + face.normal * extent_along(half, face.normal);
        const Vec3 u = face.u * extent_along(half, face.u);
        const Vec3 v = face.v * extent_along(half, face.v);
        const Vec3 corners[4] = {origin - u - v, origin + u - v, origin + u + v, origin - u + v};

        const auto base = static_cast<std::uint16_t>(mesh.vertices.size());
        for (const Vec3& corner : corners) {
            mesh.vertices.push_back(Vertex{
                {corner.x, corner.y, corner.z},
                {static_cast<std::int8_t>(face.normal.x * 127), static_cast<std::int8_t>(face.normal.y * 127), static_cast<std::int8_t>(face.normal.z * 127), 0},
                {byte_of(color.r), byte_of(color.g), byte_of(color.b), 255},
                {0, 0},
            });
        }
        for (std::uint16_t offset : {0, 1, 2, 0, 2, 3}) mesh.indices.push_back(static_cast<std::uint16_t>(base + offset));
    }
}

std::int8_t normal_byte(float v) { return static_cast<std::int8_t>(std::lround(v * 127.0f)); }

Vertex shaded_vertex(Vec3 position, Vec3 normal, Rgb color) {
    return Vertex{
        {position.x, position.y, position.z},
        {normal_byte(normal.x), normal_byte(normal.y), normal_byte(normal.z), 0},
        {byte_of(color.r), byte_of(color.g), byte_of(color.b), 255},
        {0, 0},
    };
}

// A cylinder along Z: front cap, back cap and a smooth side.
void append_disc(MeshData& mesh, Vec3 center, float radius, float half_thickness, int segments, Rgb front, Rgb back, Rgb rim) {
    const auto start = static_cast<std::uint16_t>(mesh.vertices.size());
    const auto at = [&](int i) { return static_cast<std::uint16_t>(start + i); };

    mesh.vertices.push_back(shaded_vertex(center + Vec3{0, 0, half_thickness}, {0, 0, 1}, front));
    mesh.vertices.push_back(shaded_vertex(center - Vec3{0, 0, half_thickness}, {0, 0, -1}, back));
    for (int i = 0; i < segments; ++i) {
        const float angle = 2.0f * base::kPi * static_cast<float>(i) / static_cast<float>(segments);
        const Vec3 radial{std::cos(angle), std::sin(angle), 0};
        const Vec3 rim_point = center + radial * radius;
        mesh.vertices.push_back(shaded_vertex(rim_point + Vec3{0, 0, half_thickness}, {0, 0, 1}, front));
        mesh.vertices.push_back(shaded_vertex(rim_point - Vec3{0, 0, half_thickness}, {0, 0, -1}, back));
        mesh.vertices.push_back(shaded_vertex(rim_point + Vec3{0, 0, half_thickness}, radial, rim));
        mesh.vertices.push_back(shaded_vertex(rim_point - Vec3{0, 0, half_thickness}, radial, rim));
    }

    for (int i = 0; i < segments; ++i) {
        const int next = (i + 1) % segments;
        const int a = 2 + i * 4;
        const int b = 2 + next * 4;
        for (int index : {0, a, b}) mesh.indices.push_back(at(index));
        for (int index : {1, b + 1, a + 1}) mesh.indices.push_back(at(index));
        for (int index : {a + 2, a + 3, b + 2, b + 2, a + 3, b + 3}) mesh.indices.push_back(at(index));
    }
}

}

MeshData build_ball() {
    constexpr int kRings = 6;
    constexpr int kSegments = 10;
    constexpr Rgb kColor{1.0f, 0.80f, 0.38f};

    MeshData mesh;
    for (int i = 0; i <= kRings; ++i) {
        const float theta = base::kPi * static_cast<float>(i) / kRings;
        for (int j = 0; j <= kSegments; ++j) {
            const float phi = 2.0f * base::kPi * static_cast<float>(j) / kSegments;
            const Vec3 normal{std::sin(theta) * std::cos(phi), std::cos(theta), std::sin(theta) * std::sin(phi)};
            mesh.vertices.push_back(shaded_vertex(normal * game::kBallRadius, normal, kColor));
        }
    }
    for (int i = 0; i < kRings; ++i) {
        for (int j = 0; j < kSegments; ++j) {
            const auto p00 = static_cast<std::uint16_t>(i * (kSegments + 1) + j);
            const auto p01 = static_cast<std::uint16_t>(p00 + 1);
            const auto p10 = static_cast<std::uint16_t>(p00 + kSegments + 1);
            const auto p11 = static_cast<std::uint16_t>(p10 + 1);
            for (std::uint16_t index : {p00, p01, p10, p01, p11, p10}) mesh.indices.push_back(index);
        }
    }
    return mesh;
}

MeshData build_paddle() {
    constexpr float kUnit = 1.0f / game::kStandingHeight;
    constexpr float kBladeRadius = 0.075f;

    MeshData mesh;
    append_disc(mesh, {0, 0, 0}, kBladeRadius, 0.006f, 20, {0.78f, 0.10f, 0.10f}, {0.08f, 0.08f, 0.09f}, {0.86f, 0.74f, 0.55f});
    append_box(mesh, {0, -(kBladeRadius + 0.035f), 0}, {0.013f, 0.045f, 0.009f}, {0.80f, 0.60f, 0.36f});
    for (Vertex& v : mesh.vertices) v.position = {v.position[0] * kUnit, v.position[1] * kUnit, v.position[2] * kUnit};
    return mesh;
}

MeshData build_table(const game::Court& court) {
    constexpr float kTopThickness = 0.025f;
    constexpr float kLegHalf = 0.03f;
    const float half_width = court.width * 0.5f;
    const float half_length = court.length * 0.5f;
    const float leg_height = (court.surface_height - kTopThickness) * 0.5f;

    MeshData mesh;
    append_box(mesh, {0, court.surface_height - kTopThickness * 0.5f, 0}, {half_width, kTopThickness * 0.5f, half_length}, {0.08f, 0.28f, 0.60f});
    append_box(mesh, {0, court.surface_height + court.net_height * 0.5f, 0}, {half_width + court.net_overhang, court.net_height * 0.5f, 0.004f}, {0.92f, 0.92f, 0.92f});

    for (float sx : {-1.0f, 1.0f}) {
        for (float sz : {-1.0f, 1.0f}) {
            append_box(mesh, {sx * (half_width - 0.10f), leg_height, sz * (half_length - 0.25f)}, {kLegHalf, leg_height, kLegHalf}, {0.18f, 0.18f, 0.20f});
        }
    }
    return mesh;
}

MeshData build_floor() {
    MeshData mesh;
    append_box(mesh, {0, -0.01f, 0}, {3.5f, 0.01f, 5.5f}, {0.42f, 0.46f, 0.50f});
    return mesh;
}

MeshData build_skirt(std::array<std::uint16_t, 2> uv) {
    constexpr int sectors = game::kSkirtSectors;
    constexpr int rings = game::kSkirtRings;

    MeshData mesh;
    mesh.vertices.resize(static_cast<std::size_t>(2 * sectors * rings));
    for (int face = 0; face < 2; ++face) {
        for (int s = 0; s < sectors; ++s) {
            for (int r = 0; r < rings; ++r) {
                const float shade = 1.0f - 0.04f * static_cast<float>(r) / static_cast<float>(rings - 1);
                Vertex& v = mesh.vertices[static_cast<std::size_t>((face * sectors + s) * rings + r)];
                v.position = {0.0f, 0.0f, 0.0f};
                v.color = {byte_of(shade), byte_of(shade), byte_of(shade), 255};
                v.uv = uv;
            }
        }
    }

    const auto index = [&](int face, int s, int r) { return static_cast<std::uint16_t>((face * sectors + (s % sectors)) * rings + r); };
    for (int face = 0; face < 2; ++face) {
        for (int s = 0; s < sectors; ++s) {
            for (int r = 0; r + 1 < rings; ++r) {
                const std::uint16_t a = index(face, s, r);
                const std::uint16_t b = index(face, s, r + 1);
                const std::uint16_t c = index(face, s + 1, r + 1);
                const std::uint16_t d = index(face, s + 1, r);
                const std::uint16_t order[6] = {a, b, c, a, c, d};
                if (face == 0) {
                    mesh.indices.insert(mesh.indices.end(), order, order + 6);
                } else {
                    for (int k = 5; k >= 0; --k) mesh.indices.push_back(order[k]);
                }
            }
        }
    }
    return mesh;
}

}
