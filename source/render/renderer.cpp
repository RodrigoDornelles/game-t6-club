#include "render/renderer.hpp"

#include <cstddef>
#include <string>

#include "base/math.hpp"

namespace pingping::render {

namespace {

enum Attribute : gl::GLuint { kPosition = 0, kNormal = 1, kColor = 2, kUv = 3, kJoints = 4, kWeights = 5 };

constexpr const char* kSkinnedPrefix = "#define SKINNED 1\n";

const void* offset_pointer(std::size_t offset) { return reinterpret_cast<const void*>(offset); }

}

base::Result<gl::GLuint> Renderer::compile(gl::GLenum type, const std::string& source) {
    const gl::GLuint shader = gl_.CreateShader(type);
    const char* text = source.c_str();
    gl_.ShaderSource(shader, 1, &text, nullptr);
    gl_.CompileShader(shader);

    gl::GLint compiled = 0;
    gl_.GetShaderiv(shader, gl::kCompileStatus, &compiled);
    if (compiled) return shader;

    char log[512]{};
    gl_.GetShaderInfoLog(shader, sizeof log, nullptr, log);
    gl_.DeleteShader(shader);
    return base::fail(std::string{"shader compile failed: "} + log);
}

base::Result<void> Renderer::link_program(Program& program, const assets::ShaderSources& sources, bool skinned) {
    auto vertex = compile(gl::kVertexShader, skinned ? kSkinnedPrefix + sources.vertex : sources.vertex);
    if (!vertex) return std::unexpected{std::move(vertex.error())};
    auto fragment = compile(gl::kFragmentShader, sources.fragment);
    if (!fragment) {
        gl_.DeleteShader(*vertex);
        return std::unexpected{std::move(fragment.error())};
    }

    program.id = gl_.CreateProgram();
    gl_.AttachShader(program.id, *vertex);
    gl_.AttachShader(program.id, *fragment);
    gl_.BindAttribLocation(program.id, kPosition, "aPosition");
    gl_.BindAttribLocation(program.id, kNormal, "aNormal");
    gl_.BindAttribLocation(program.id, kColor, "aColor");
    gl_.BindAttribLocation(program.id, kUv, "aUv");
    gl_.BindAttribLocation(program.id, kJoints, "aJoints");
    gl_.BindAttribLocation(program.id, kWeights, "aWeights");
    gl_.LinkProgram(program.id);
    gl_.DeleteShader(*vertex);
    gl_.DeleteShader(*fragment);

    gl::GLint linked = 0;
    gl_.GetProgramiv(program.id, gl::kLinkStatus, &linked);
    if (!linked) {
        char log[512]{};
        gl_.GetProgramInfoLog(program.id, sizeof log, nullptr, log);
        gl_.DeleteProgram(program.id);
        program.id = 0;
        return base::fail(std::string{"program link failed: "} + log);
    }

    program.view_projection = gl_.GetUniformLocation(program.id, "uViewProj");
    program.model = gl_.GetUniformLocation(program.id, "uModel");
    program.sun = gl_.GetUniformLocation(program.id, "uSun");
    program.skin = gl_.GetUniformLocation(program.id, "uSkin");
    program.bones = gl_.GetUniformLocation(program.id, "uBones");
    return {};
}

void Renderer::upload(GpuMesh& target, const assets::MeshData& mesh) {
    if (!target.vertices) gl_.GenBuffers(1, &target.vertices);
    gl_.BindBuffer(gl::kArrayBuffer, target.vertices);
    gl_.BufferData(gl::kArrayBuffer, static_cast<gl::GLsizeiptr>(mesh.vertices.size() * sizeof(assets::Vertex)), mesh.vertices.data(), gl::kStaticDraw);

    if (!target.indices) gl_.GenBuffers(1, &target.indices);
    gl_.BindBuffer(gl::kElementArrayBuffer, target.indices);
    gl_.BufferData(gl::kElementArrayBuffer, static_cast<gl::GLsizeiptr>(mesh.indices.size() * sizeof(std::uint16_t)), mesh.indices.data(), gl::kStaticDraw);
    target.index_count = static_cast<gl::GLsizei>(mesh.indices.size());
}

gl::GLuint Renderer::upload(const assets::TextureData& texture) {
    gl::GLuint id = 0;
    gl_.GenTextures(1, &id);
    gl_.BindTexture(gl::kTexture2d, id);
    gl_.TexImage2D(gl::kTexture2d, 0, static_cast<gl::GLint>(gl::kRgba), texture.width, texture.height, 0, gl::kRgba, gl::kUnsignedShort5551, texture.pixels.data());
    gl_.GenerateMipmap(gl::kTexture2d);
    const bool mipmapped = texture.width > 1;
    gl_.TexParameteri(gl::kTexture2d, gl::kTextureMinFilter, static_cast<gl::GLint>(mipmapped ? gl::kLinearMipmapNearest : gl::kLinear));
    gl_.TexParameteri(gl::kTexture2d, gl::kTextureMagFilter, static_cast<gl::GLint>(gl::kLinear));
    gl_.TexParameteri(gl::kTexture2d, gl::kTextureWrapS, static_cast<gl::GLint>(gl::kClampToEdge));
    gl_.TexParameteri(gl::kTexture2d, gl::kTextureWrapT, static_cast<gl::GLint>(gl::kClampToEdge));
    return id;
}

base::Result<void> Renderer::initialize(const assets::AssetSet& content) {
    if (auto linked = link_program(flat_, content.lit, false); !linked) return linked;
    if (auto linked = link_program(skinned_, content.lit, true); !linked) return linked;

    for (std::size_t i = 0; i < meshes_.size(); ++i) upload(meshes_[i], content.meshes[i]);
    skirt_vertices_[0] = content[game::ModelId::SkirtHome].vertices;
    skirt_vertices_[1] = content[game::ModelId::SkirtAway].vertices;

    gl_.PixelStorei(gl::kUnpackAlignment, 1);
    for (std::size_t i = 0; i < skins_.size(); ++i) skins_[i] = upload(content.skins[i]);
    plain_ = upload(assets::TextureData{1, 1, {0xFFFF}});
    gl_.PixelStorei(gl::kUnpackAlignment, 4);
    gl_.BindTexture(gl::kTexture2d, 0);
    gl_.BindBuffer(gl::kArrayBuffer, 0);
    gl_.BindBuffer(gl::kElementArrayBuffer, 0);
    return {};
}

void Renderer::update_mesh(game::ModelId model, const assets::MeshData& mesh) {
    upload(meshes_[static_cast<std::size_t>(model)], mesh);
    gl_.BindBuffer(gl::kArrayBuffer, 0);
    gl_.BindBuffer(gl::kElementArrayBuffer, 0);
}

// Normals come from the neighbouring points of the grid and are turned to face away from the skirt's axis; the inner face is the same
// surface seen from inside.
void Renderer::refresh_skirt(std::size_t index, const game::SkirtShape& shape) {
    constexpr int sectors = game::kSkirtSectors;
    constexpr int rings = game::kSkirtRings;
    std::vector<assets::Vertex>& vertices = skirt_vertices_[index];

    base::Vec3 axis;
    for (int s = 0; s < sectors; ++s) axis = axis + shape.position[static_cast<std::size_t>(s * rings)];
    axis = axis * (1.0f / static_cast<float>(sectors));

    const auto at = [&](int sector, int ring) { return shape.position[static_cast<std::size_t>(((sector + sectors) % sectors) * rings + ring)]; };
    std::array<base::Vec3, sectors * rings> raw;
    for (int s = 0; s < sectors; ++s) {
        for (int r = 0; r < rings; ++r) {
            const base::Vec3 point = at(s, r);
            const base::Vec3 around = at(s + 1, r) - at(s - 1, r);
            const base::Vec3 down = at(s, std::min(r + 1, rings - 1)) - at(s, std::max(r - 1, 0));
            base::Vec3 normal = around.cross(down);
            if (normal.length() < 1e-8f) normal = {0.0f, 0.0f, 1.0f};
            normal = normal.normalized();
            const base::Vec3 outward{point.x - axis.x, 0.0f, point.z - axis.z};
            if (normal.dot(outward) < 0.0f) normal = normal * -1.0f;
            raw[static_cast<std::size_t>(s * rings + r)] = normal;
        }
    }

    for (int s = 0; s < sectors; ++s) {
        for (int r = 0; r < rings; ++r) {
            const auto grid = [&](int sector, int ring) { return raw[static_cast<std::size_t>(((sector + sectors) % sectors) * rings + std::clamp(ring, 0, rings - 1))]; };
            const base::Vec3 point = at(s, r);
            const base::Vec3 blended = grid(s, r) * 2.0f + grid(s - 1, r) + grid(s + 1, r) + grid(s, r - 1) + grid(s, r + 1);
            const base::Vec3 normal = blended.length() > 1e-8f ? blended.normalized() : grid(s, r);
            for (int face = 0; face < 2; ++face) {
                assets::Vertex& v = vertices[static_cast<std::size_t>((face * sectors + s) * rings + r)];
                v.position = {point.x, point.y, point.z};
                const float sign = face == 0 ? 1.0f : -1.0f;
                v.normal = {static_cast<std::int8_t>(std::lround(normal.x * sign * 127.0f)), static_cast<std::int8_t>(std::lround(normal.y * sign * 127.0f)),
                            static_cast<std::int8_t>(std::lround(normal.z * sign * 127.0f)), 0};
            }
        }
    }

    const game::ModelId model = index == 0 ? game::ModelId::SkirtHome : game::ModelId::SkirtAway;
    const GpuMesh& mesh = meshes_[static_cast<std::size_t>(model)];
    gl_.BindBuffer(gl::kArrayBuffer, mesh.vertices);
    gl_.BufferData(gl::kArrayBuffer, static_cast<gl::GLsizeiptr>(vertices.size() * sizeof(assets::Vertex)), vertices.data(), gl::kStreamDraw);
}

void Renderer::release() {
    release_ui();
    for (GpuMesh& mesh : meshes_) {
        if (mesh.vertices) gl_.DeleteBuffers(1, &mesh.vertices);
        if (mesh.indices) gl_.DeleteBuffers(1, &mesh.indices);
        mesh = {};
    }
    for (gl::GLuint& skin : skins_) {
        if (skin) gl_.DeleteTextures(1, &skin);
        skin = 0;
    }
    if (plain_) gl_.DeleteTextures(1, &plain_);
    plain_ = 0;
    for (Program* program : {&flat_, &skinned_}) {
        if (program->id) gl_.DeleteProgram(program->id);
        *program = {};
    }
}

void Renderer::draw(const game::Scene& scene, RenderTarget target) {
    gl_.BindFramebuffer(gl::kFramebuffer, target.framebuffer);
    gl_.Viewport(0, 0, target.width, target.height);
    gl_.Disable(gl::kBlend);
    gl_.Disable(gl::kScissorTest);
    gl_.Enable(gl::kDepthTest);
    gl_.DepthFunc(gl::kLessOrEqual);
    gl_.DepthMask(1);
    gl_.Enable(gl::kCullFace);
    gl_.CullFace(gl::kBack);
    gl_.FrontFace(gl::kCounterClockwise);

    gl_.ClearColor(scene.sky.x, scene.sky.y, scene.sky.z, 1.0f);
    if (gl_.ClearDepthf) gl_.ClearDepthf(1.0f);
    gl_.Clear(gl::kColorBufferBit | gl::kDepthBufferBit);

    const float aspect = static_cast<float>(target.width) / static_cast<float>(target.height);
    const base::Mat4 projection = base::Mat4::perspective(scene.camera.fov_y, aspect, scene.camera.near_plane, scene.camera.far_plane);
    const base::Mat4 view_projection = projection * scene.camera.view;

    for (gl::GLuint attribute : {kPosition, kNormal, kColor, kUv, kJoints, kWeights}) gl_.EnableVertexAttribArray(attribute);
    gl_.ActiveTexture(gl::kTexture0);

    const Program* active = nullptr;
    const auto use = [&](const Program& program) {
        if (active == &program) return;
        active = &program;
        gl_.UseProgram(program.id);
        gl_.UniformMatrix4fv(program.view_projection, 1, 0, view_projection.m.data());
        gl_.Uniform3f(program.sun, scene.sun.x, scene.sun.y, scene.sun.z);
        gl_.Uniform1i(program.skin, 0);
    };

    for (const game::Prop& prop : scene.props) {
        if (prop.model == game::ModelId::SkirtHome || prop.model == game::ModelId::SkirtAway) refresh_skirt(prop.model == game::ModelId::SkirtHome ? 0 : 1, scene.skirts[prop.model == game::ModelId::SkirtHome ? 0 : 1]);
        const GpuMesh& mesh = meshes_[static_cast<std::size_t>(prop.model)];
        const bool skinned = prop.pose >= 0;
        const Program& program = skinned ? skinned_ : flat_;
        use(program);
        if (skinned) gl_.Uniform4fv(program.bones, static_cast<gl::GLsizei>(game::kMaxJoints * 3), scene.palettes[static_cast<std::size_t>(prop.pose)].rows.data());

        gl_.UniformMatrix4fv(program.model, 1, 0, prop.transform.m.data());
        gl_.BindTexture(gl::kTexture2d, prop.skin ? skins_[game::index_of(*prop.skin)] : plain_);

        gl_.BindBuffer(gl::kArrayBuffer, mesh.vertices);
        gl_.BindBuffer(gl::kElementArrayBuffer, mesh.indices);
        gl_.VertexAttribPointer(kPosition, 3, gl::kFloat, 0, sizeof(assets::Vertex), offset_pointer(offsetof(assets::Vertex, position)));
        gl_.VertexAttribPointer(kNormal, 3, gl::kByte, 1, sizeof(assets::Vertex), offset_pointer(offsetof(assets::Vertex, normal)));
        gl_.VertexAttribPointer(kColor, 4, gl::kUnsignedByte, 1, sizeof(assets::Vertex), offset_pointer(offsetof(assets::Vertex, color)));
        gl_.VertexAttribPointer(kUv, 2, gl::kUnsignedShort, 1, sizeof(assets::Vertex), offset_pointer(offsetof(assets::Vertex, uv)));
        gl_.VertexAttribPointer(kJoints, 4, gl::kUnsignedByte, 0, sizeof(assets::Vertex), offset_pointer(offsetof(assets::Vertex, joints)));
        gl_.VertexAttribPointer(kWeights, 4, gl::kUnsignedByte, 1, sizeof(assets::Vertex), offset_pointer(offsetof(assets::Vertex, weights)));
        gl_.DrawElements(gl::kTriangles, mesh.index_count, gl::kUnsignedShort, nullptr);
    }

    gl_.DisableVertexAttribArray(kPosition);
    gl_.DisableVertexAttribArray(kNormal);
    gl_.DisableVertexAttribArray(kColor);
    gl_.DisableVertexAttribArray(kUv);
    gl_.DisableVertexAttribArray(kJoints);
    gl_.DisableVertexAttribArray(kWeights);
    gl_.BindTexture(gl::kTexture2d, 0);
    gl_.BindBuffer(gl::kArrayBuffer, 0);
    gl_.BindBuffer(gl::kElementArrayBuffer, 0);
    gl_.UseProgram(0);
}

}
