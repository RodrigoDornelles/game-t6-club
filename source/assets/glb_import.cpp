#include "t6club/assets/glb_import.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <memory>
#include <vector>

#define CGLTF_IMPLEMENTATION
#include <cgltf.h>

namespace T6::assets {

namespace {

using GltfData = std::unique_ptr<cgltf_data, void (*)(cgltf_data*)>;

const cgltf_accessor* find_attribute(const cgltf_primitive& primitive, cgltf_attribute_type type) {
    for (cgltf_size i = 0; i < primitive.attributes_count; ++i) {
        const cgltf_attribute& attribute = primitive.attributes[i];
        if (attribute.type == type && attribute.index == 0) return attribute.data;
    }
    return nullptr;
}

std::int8_t quantize_normal(float v) { return static_cast<std::int8_t>(std::lround(std::clamp(v, -1.0f, 1.0f) * 127.0f)); }

std::uint8_t quantize_color(float v) { return static_cast<std::uint8_t>(std::lround(std::clamp(v, 0.0f, 1.0f) * 255.0f)); }

std::uint16_t quantize_uv(float v) { return static_cast<std::uint16_t>(std::lround(std::clamp(v, 0.0f, 1.0f) * 65535.0f)); }

std::array<std::uint8_t, 4> quantize_weights(const float (&w)[4]) {
    std::array<std::uint8_t, 4> out{};
    int total = 0;
    int largest = 0;
    float sum = w[0] + w[1] + w[2] + w[3];
    if (sum <= 0.0f) return {255, 0, 0, 0};
    for (int i = 0; i < 4; ++i) {
        out[i] = static_cast<std::uint8_t>(std::lround(w[i] / sum * 255.0f));
        total += out[i];
        if (out[i] > out[largest]) largest = i;
    }
    out[largest] = static_cast<std::uint8_t>(out[largest] + (255 - total));
    return out;
}

base::Result<void> append_primitive(const cgltf_primitive& primitive, const std::vector<int>& joint_remap, MeshData& mesh) {
    const cgltf_accessor* positions = find_attribute(primitive, cgltf_attribute_type_position);
    const cgltf_accessor* normals = find_attribute(primitive, cgltf_attribute_type_normal);
    const cgltf_accessor* colors = find_attribute(primitive, cgltf_attribute_type_color);
    const cgltf_accessor* uvs = find_attribute(primitive, cgltf_attribute_type_texcoord);
    const cgltf_accessor* joints = find_attribute(primitive, cgltf_attribute_type_joints);
    const cgltf_accessor* weights = find_attribute(primitive, cgltf_attribute_type_weights);
    if (primitive.type != cgltf_primitive_type_triangles || !positions || !primitive.indices) {
        return base::fail("primitive must be indexed triangles with positions");
    }

    const std::size_t base = mesh.vertices.size();
    if (base + positions->count > std::numeric_limits<std::uint16_t>::max()) {
        return base::fail("mesh exceeds 16-bit indices");
    }

    for (cgltf_size i = 0; i < positions->count; ++i) {
        float p[3]{};
        float n[3]{0.0f, 1.0f, 0.0f};
        float c[4]{1.0f, 1.0f, 1.0f, 1.0f};
        float t[2]{};
        cgltf_accessor_read_float(positions, i, p, 3);
        if (normals) cgltf_accessor_read_float(normals, i, n, 3);
        if (colors) cgltf_accessor_read_float(colors, i, c, cgltf_num_components(colors->type));
        if (uvs) cgltf_accessor_read_float(uvs, i, t, 2);

        Vertex vertex{
            {p[0], p[1], p[2]},
            {quantize_normal(n[0]), quantize_normal(n[1]), quantize_normal(n[2]), 0},
            {quantize_color(c[0]), quantize_color(c[1]), quantize_color(c[2]), quantize_color(c[3])},
            {quantize_uv(t[0]), quantize_uv(t[1])},
            {},
            {255, 0, 0, 0},
        };
        if (joints && weights) {
            cgltf_uint j[4]{};
            float w[4]{};
            cgltf_accessor_read_uint(joints, i, j, 4);
            cgltf_accessor_read_float(weights, i, w, 4);
            for (int k = 0; k < 4; ++k) {
                vertex.joints[k] = static_cast<std::uint8_t>(j[k] < joint_remap.size() ? joint_remap[j[k]] : 0);
                if (j[k] >= joint_remap.size()) w[k] = 0.0f;
            }
            vertex.weights = quantize_weights(w);
        }
        mesh.vertices.push_back(vertex);
    }

    for (cgltf_size i = 0; i < primitive.indices->count; ++i) {
        mesh.indices.push_back(static_cast<std::uint16_t>(base + cgltf_accessor_read_index(primitive.indices, i)));
    }
    return {};
}

struct Normalization {
    float scale;
    float center_x;
    float floor_y;
    float center_z;

    base::Vec3 apply(base::Vec3 p) const { return {(p.x - center_x) * scale, (p.y - floor_y) * scale, (p.z - center_z) * scale}; }
};

Normalization stand_on_origin_at_unit_height(MeshData& mesh) {
    constexpr float kInf = std::numeric_limits<float>::infinity();
    std::array<float, 3> lo{kInf, kInf, kInf};
    std::array<float, 3> hi{-kInf, -kInf, -kInf};
    for (const Vertex& v : mesh.vertices) {
        for (int axis = 0; axis < 3; ++axis) {
            lo[axis] = std::min(lo[axis], v.position[axis]);
            hi[axis] = std::max(hi[axis], v.position[axis]);
        }
    }

    const float scale = 1.0f / (hi[1] - lo[1]);
    const float center_x = (lo[0] + hi[0]) * 0.5f;
    const float center_z = (lo[2] + hi[2]) * 0.5f;
    for (Vertex& v : mesh.vertices) {
        v.position = {(v.position[0] - center_x) * scale, (v.position[1] - lo[1]) * scale, (v.position[2] - center_z) * scale};
    }
    return {scale, center_x, lo[1], center_z};
}

base::Mat3 rotation_of(const float (&m)[16]) {
    base::Mat3 r;
    for (int col = 0; col < 3; ++col) {
        const float length = std::sqrt(m[col * 4] * m[col * 4] + m[col * 4 + 1] * m[col * 4 + 1] + m[col * 4 + 2] * m[col * 4 + 2]);
        const float inverse = length > 0.0f ? 1.0f / length : 1.0f;
        for (int row = 0; row < 3; ++row) r.m[row * 3 + col] = m[col * 4 + row] * inverse;
    }
    return r;
}

// Skin joints are listed in no particular order; this lays them out parents first and says where each old index went.
struct SkeletonLayout {
    game::Skeleton skeleton;
    std::vector<int> remap;
};

base::Result<SkeletonLayout> read_skeleton(const cgltf_data& data) {
    if (data.skins_count == 0) return base::fail("no skin in file");
    const cgltf_skin& skin = data.skins[0];
    if (skin.joints_count > game::kMaxJoints) return base::fail("skeleton has too many joints");

    std::vector<int> node_to_joint(data.nodes_count, -1);
    for (cgltf_size i = 0; i < skin.joints_count; ++i) node_to_joint[static_cast<std::size_t>(skin.joints[i] - data.nodes)] = static_cast<int>(i);

    const auto joint_parent = [&](cgltf_size joint) {
        for (const cgltf_node* node = skin.joints[joint]->parent; node; node = node->parent) {
            if (const int found = node_to_joint[static_cast<std::size_t>(node - data.nodes)]; found >= 0) return found;
        }
        return -1;
    };

    std::vector<int> order;
    std::vector<bool> placed(skin.joints_count, false);
    while (order.size() < skin.joints_count) {
        for (cgltf_size i = 0; i < skin.joints_count; ++i) {
            const int parent = joint_parent(i);
            if (!placed[i] && (parent < 0 || placed[static_cast<std::size_t>(parent)])) {
                placed[i] = true;
                order.push_back(static_cast<int>(i));
            }
        }
    }

    SkeletonLayout layout;
    layout.remap.assign(skin.joints_count, 0);
    for (std::size_t n = 0; n < order.size(); ++n) layout.remap[static_cast<std::size_t>(order[n])] = static_cast<int>(n);

    for (const int old : order) {
        const cgltf_node& node = *skin.joints[old];
        const int parent = joint_parent(static_cast<cgltf_size>(old));
        float matrix[16];
        if (parent < 0) cgltf_node_transform_world(&node, matrix);
        else cgltf_node_transform_local(&node, matrix);

        game::Joint joint;
        joint.name = node.name ? node.name : "";
        joint.parent = parent < 0 ? -1 : layout.remap[static_cast<std::size_t>(parent)];
        joint.offset = {matrix[12], matrix[13], matrix[14]};
        joint.rotation = rotation_of(matrix);
        layout.skeleton.joints.push_back(std::move(joint));
    }
    return layout;
}

}

base::Result<CharacterRig> import_character_glb(const std::string& path) {
    cgltf_options options{};
    cgltf_data* raw = nullptr;
    if (cgltf_parse_file(&options, path.c_str(), &raw) != cgltf_result_success) return base::fail("cannot parse " + path);
    GltfData data{raw, &cgltf_free};

    if (cgltf_load_buffers(&options, data.get(), path.c_str()) != cgltf_result_success) return base::fail("cannot load buffers of " + path);
    if (data->meshes_count == 0) return base::fail("no mesh in " + path);

    auto layout = read_skeleton(*data);
    if (!layout) return base::fail(path + ": " + layout.error().message);

    CharacterRig rig;
    const cgltf_mesh& source = data->meshes[0];
    for (cgltf_size i = 0; i < source.primitives_count; ++i) {
        if (auto appended = append_primitive(source.primitives[i], layout->remap, rig.mesh); !appended) {
            return base::fail(path + ": " + appended.error().message);
        }
    }
    if (rig.mesh.vertices.empty()) return base::fail("empty mesh in " + path);

    const Normalization normalization = stand_on_origin_at_unit_height(rig.mesh);
    rig.skeleton = std::move(layout->skeleton);
    for (game::Joint& joint : rig.skeleton.joints) {
        joint.offset = joint.parent < 0 ? normalization.apply(joint.offset) : joint.offset * normalization.scale;
    }
    rig.skeleton.finalize();
    return rig;
}

}
