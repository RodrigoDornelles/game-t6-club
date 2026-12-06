#include "t6club/render/renderer.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>

#include "t6club/base/math.hpp"
#include "t6club/game/rally.hpp"

namespace T6::render {

namespace {

enum Attribute : gl::GLuint { kPosition = 0, kNormal = 1, kColor = 2, kUv = 3, kJoints = 4, kWeights = 5 };

constexpr std::string_view kSkinned = "#define SKINNED 1\n";
constexpr std::string_view kReceiver = "#define RECEIVER 1\n";
constexpr std::string_view kCaster = "#define CASTER 1\n";
constexpr std::string_view kSkinnedCaster = "#define CASTER 1\n#define SKINNED 1\n";

// The shadow map covers the floor around the court from straight above: texels are 1.6 cm, enough for the ball's shadow.
constexpr int kMaskSize = 512;
constexpr float kMaskExtent = 8.0f;
constexpr float kMaskTexel = 1.0f / static_cast<float>(kMaskSize);

// Each pass of the map: the plane it flattens onto (a height or the table top), the channel it adds to and the models that cast into it.
// The table top's own map holds only what flies over it.
constexpr unsigned bit(game::ModelId model) { return 1u << static_cast<unsigned>(model); }
struct MapPass {
    bool table_top;
    std::array<float, 4> channel;
    unsigned casters;
};
constexpr std::array<MapPass, 2> kMapPasses{{
    {false, {1.0f, 0.0f, 0.0f, 0.0f}, bit(game::ModelId::Table) | bit(game::ModelId::CharacterHome) | bit(game::ModelId::CharacterAway) | bit(game::ModelId::Ball) | bit(game::ModelId::Paddle) | bit(game::ModelId::SkirtHome) | bit(game::ModelId::SkirtAway)},
    {true, {0.0f, 1.0f, 0.0f, 0.0f}, bit(game::ModelId::Ball) | bit(game::ModelId::Paddle)},
}};

constexpr float kBlobCorners[8] = {-1.0f, -1.0f, 1.0f, -1.0f, 1.0f, 1.0f, -1.0f, 1.0f};
constexpr std::uint16_t kBlobIndices[6] = {0, 1, 2, 0, 2, 3};
constexpr std::array<float, 3> kBlobColor{0.04f, 0.06f, 0.12f};

// Decals under the characters: a soft disc a bit behind the feet, away from the sun, that fades and widens as the character leaves the floor.
constexpr float kCharacterBlobRadius = 0.28f;
constexpr float kCharacterBlobAlpha = 0.42f;
constexpr float kCharacterBlobShift = 0.10f;
constexpr float kCharacterFade = 1.4f;
// The ball's: tight and dark on the surface, wider and fainter with height, gone by kBallFade metres.
constexpr float kBallBlobAlpha = 0.55f;
constexpr float kBallBlobRadius = 1.5f;
constexpr float kBallBlobSpread = 2.5f;
constexpr float kBallFade = 1.6f;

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

base::Result<void> Renderer::link_program(Program& program, const assets::ShaderSources& sources, std::string_view defines) {
    auto vertex = compile(gl::kVertexShader, std::string{defines} + sources.vertex);
    if (!vertex) return std::unexpected{std::move(vertex.error())};
    auto fragment = compile(gl::kFragmentShader, std::string{defines} + sources.fragment);
    if (!fragment) {
        gl_.DeleteShader(*vertex);
        return std::unexpected{std::move(fragment.error())};
    }

    program.id = gl_.CreateProgram();
    gl_.AttachShader(program.id, *vertex);
    gl_.AttachShader(program.id, *fragment);
    gl_.BindAttribLocation(program.id, kPosition, "aPosition");
    gl_.BindAttribLocation(program.id, kPosition, "aCorner");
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
    program.plane = gl_.GetUniformLocation(program.id, "uPlane");
    program.mask = gl_.GetUniformLocation(program.id, "uMask");
    program.channel = gl_.GetUniformLocation(program.id, "uChannel");
    program.shadow = gl_.GetUniformLocation(program.id, "uShadow");
    program.blob = gl_.GetUniformLocation(program.id, "uBlob");
    program.tint = gl_.GetUniformLocation(program.id, "uTint");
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

base::Result<void> Renderer::initialize(const assets::AssetSet& content, const settings::Settings& settings) {
    if (auto linked = link_program(flat_, content.lit, ""); !linked) return linked;
    if (auto linked = link_program(skinned_, content.lit, kSkinned); !linked) return linked;
    if (auto linked = link_program(blob_, content.blob, ""); !linked) return linked;

    for (std::size_t i = 0; i < meshes_.size(); ++i) upload(meshes_[i], content.meshes[i]);
    skirt_vertices_[0] = content[game::ModelId::SkirtHome].vertices;
    skirt_vertices_[1] = content[game::ModelId::SkirtAway].vertices;
    court_ = content.court;
    model_quality_ = content.models;
    occluded_ = content.occlusion;
    soft_ = content.soft_joints;

    gl_.GenBuffers(1, &blob_vertices_);
    gl_.BindBuffer(gl::kArrayBuffer, blob_vertices_);
    gl_.BufferData(gl::kArrayBuffer, sizeof kBlobCorners, kBlobCorners, gl::kStaticDraw);
    gl_.GenBuffers(1, &blob_indices_);
    gl_.BindBuffer(gl::kElementArrayBuffer, blob_indices_);
    gl_.BufferData(gl::kElementArrayBuffer, sizeof kBlobIndices, kBlobIndices, gl::kStaticDraw);

    replace_skins(content);
    gl_.PixelStorei(gl::kUnpackAlignment, 1);
    plain_ = upload(assets::TextureData{1, 1, {0xFFFF}});
    gl_.PixelStorei(gl::kUnpackAlignment, 4);
    gl_.BindTexture(gl::kTexture2d, 0);
    gl_.BindBuffer(gl::kArrayBuffer, 0);
    gl_.BindBuffer(gl::kElementArrayBuffer, 0);
    // Projected shadows the device cannot do are not a reason to refuse the context; the caller sees them in shadows().
    static_cast<void>(apply(settings, content));
    return {};
}

void Renderer::replace_skins(const assets::AssetSet& content) {
    gl_.PixelStorei(gl::kUnpackAlignment, 1);
    for (std::size_t i = 0; i < skins_.size(); ++i) {
        if (skins_[i]) gl_.DeleteTextures(1, &skins_[i]);
        skins_[i] = upload(content.skins[i]);
    }
    gl_.PixelStorei(gl::kUnpackAlignment, 4);
    gl_.BindTexture(gl::kTexture2d, 0);
    skin_quality_ = content.textures;
}

base::Result<void> Renderer::apply(const settings::Settings& settings, const assets::AssetSet& content) {
    if (content.textures != skin_quality_) replace_skins(content);
    if (content.models != model_quality_ || content.occlusion != occluded_ || content.soft_joints != soft_) {
        for (game::Side side : game::kSides) update_mesh(game::character_model(side), content[game::character_model(side)]);
        model_quality_ = content.models;
        occluded_ = content.occlusion;
        soft_ = content.soft_joints;
    }

    shadows_ = settings.shadows;
    if (shadows_ != settings::Shadows::High) return {};
    auto ready = prepare_projected_shadows(content.lit);
    if (!ready) shadows_ = settings::Shadows::Low;
    return ready;
}

// The map is a plain RGBA texture drawn into through a framebuffer without depth: the one thing that all ES 2.0 hardware renders to.
base::Result<void> Renderer::prepare_projected_shadows(const assets::ShaderSources& lit) {
    if (mask_framebuffer_) return {};
    if (!receiver_.id) {
        if (auto linked = link_program(receiver_, lit, kReceiver); !linked) return linked;
        if (auto linked = link_program(caster_flat_, lit, kCaster); !linked) return linked;
        if (auto linked = link_program(caster_skinned_, lit, kSkinnedCaster); !linked) return linked;
    }

    gl_.GenTextures(1, &mask_texture_);
    gl_.BindTexture(gl::kTexture2d, mask_texture_);
    gl_.TexImage2D(gl::kTexture2d, 0, static_cast<gl::GLint>(gl::kRgba), kMaskSize, kMaskSize, 0, gl::kRgba, gl::kUnsignedByte, nullptr);
    gl_.TexParameteri(gl::kTexture2d, gl::kTextureMinFilter, static_cast<gl::GLint>(gl::kLinear));
    gl_.TexParameteri(gl::kTexture2d, gl::kTextureMagFilter, static_cast<gl::GLint>(gl::kLinear));
    gl_.TexParameteri(gl::kTexture2d, gl::kTextureWrapS, static_cast<gl::GLint>(gl::kClampToEdge));
    gl_.TexParameteri(gl::kTexture2d, gl::kTextureWrapT, static_cast<gl::GLint>(gl::kClampToEdge));
    gl_.BindTexture(gl::kTexture2d, 0);

    gl_.GenFramebuffers(1, &mask_framebuffer_);
    gl_.BindFramebuffer(gl::kFramebuffer, mask_framebuffer_);
    gl_.FramebufferTexture2D(gl::kFramebuffer, gl::kColorAttachment0, gl::kTexture2d, mask_texture_, 0);
    const bool complete = gl_.CheckFramebufferStatus(gl::kFramebuffer) == gl::kFramebufferComplete;
    gl_.BindFramebuffer(gl::kFramebuffer, 0);
    if (complete) return {};

    gl_.DeleteFramebuffers(1, &mask_framebuffer_);
    gl_.DeleteTextures(1, &mask_texture_);
    mask_framebuffer_ = mask_texture_ = 0;
    return base::fail("this device cannot render to a texture, projected shadows are unavailable");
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
    for (gl::GLuint* buffer : {&blob_vertices_, &blob_indices_}) {
        if (*buffer) gl_.DeleteBuffers(1, buffer);
        *buffer = 0;
    }
    if (mask_framebuffer_) gl_.DeleteFramebuffers(1, &mask_framebuffer_);
    mask_framebuffer_ = 0;
    for (gl::GLuint* texture : {&mask_texture_, &plain_}) {
        if (*texture) gl_.DeleteTextures(1, texture);
        *texture = 0;
    }
    for (gl::GLuint& skin : skins_) {
        if (skin) gl_.DeleteTextures(1, &skin);
        skin = 0;
    }
    for (Program* program : {&flat_, &skinned_, &receiver_, &caster_flat_, &caster_skinned_, &blob_}) {
        if (program->id) gl_.DeleteProgram(program->id);
        *program = {};
    }
}

void Renderer::bind_mesh(const GpuMesh& mesh) {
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

// Everything that casts is flattened along the sun onto the ground and added into the map; a texel that two shapes cover is still just covered,
// so the shadow is drawn once however much overlaps (arms over the torso, the table over its legs), with no stencil and no depth.
void Renderer::draw_shadow_map(const game::Scene& scene) {
    gl_.BindFramebuffer(gl::kFramebuffer, mask_framebuffer_);
    gl_.Viewport(0, 0, kMaskSize, kMaskSize);
    gl_.Disable(gl::kDepthTest);
    gl_.Disable(gl::kCullFace);
    gl_.Disable(gl::kScissorTest);
    gl_.ClearColor(0.0f, 0.0f, 0.0f, 0.0f);
    gl_.Clear(gl::kColorBufferBit);
    gl_.Enable(gl::kBlend);
    gl_.BlendFunc(gl::kOne, gl::kOne);

    const Program* active = nullptr;
    for (const MapPass& pass : kMapPasses) {
        active = nullptr;
        for (const game::Prop& prop : scene.props) {
            if (!(pass.casters & bit(prop.model))) continue;
            const bool skinned = prop.pose >= 0;
            const Program& program = skinned ? caster_skinned_ : caster_flat_;
            if (active != &program) {
                active = &program;
                gl_.UseProgram(program.id);
                gl_.Uniform3f(program.sun, scene.sun.x, scene.sun.y, scene.sun.z);
                gl_.Uniform4f(program.mask, 0.0f, 0.0f, 2.0f / kMaskExtent, kMaskTexel);
                gl_.Uniform1f(program.plane, pass.table_top ? court_.surface_height : 0.0f);
                gl_.Uniform4f(program.channel, pass.channel[0], pass.channel[1], pass.channel[2], pass.channel[3]);
            }
            if (skinned) gl_.Uniform4fv(program.bones, static_cast<gl::GLsizei>(game::kMaxJoints * 3), scene.palettes[static_cast<std::size_t>(prop.pose)].rows.data());
            gl_.UniformMatrix4fv(program.model, 1, 0, prop.transform.m.data());
            bind_mesh(meshes_[static_cast<std::size_t>(prop.model)]);
        }
    }
    gl_.Disable(gl::kBlend);
}

void Renderer::draw_blobs(const game::Scene& scene, const base::Mat4& view_projection) {
    constexpr std::array<gl::GLuint, 5> unused{kNormal, kColor, kUv, kJoints, kWeights};
    for (gl::GLuint attribute : unused) gl_.DisableVertexAttribArray(attribute);

    gl_.Enable(gl::kBlend);
    gl_.BlendFunc(gl::kSrcAlpha, gl::kOneMinusSrcAlpha);
    gl_.Disable(gl::kCullFace);
    gl_.DepthMask(0);
    gl_.UseProgram(blob_.id);
    gl_.UniformMatrix4fv(blob_.view_projection, 1, 0, view_projection.m.data());
    gl_.BindBuffer(gl::kArrayBuffer, blob_vertices_);
    gl_.BindBuffer(gl::kElementArrayBuffer, blob_indices_);
    gl_.VertexAttribPointer(kPosition, 2, gl::kFloat, 0, 2 * sizeof(float), nullptr);

    const auto stamp = [&](const Decal& decal) {
        if (decal.alpha <= 0.0f) return;
        gl_.Uniform4f(blob_.blob, decal.center.x, decal.center.y, decal.center.z, decal.radius);
        gl_.Uniform4f(blob_.tint, kBlobColor[0], kBlobColor[1], kBlobColor[2], decal.alpha);
        gl_.DrawElements(gl::kTriangles, 6, gl::kUnsignedShort, nullptr);
    };

    const float half_width = court_.width * 0.5f;
    const float half_length = court_.length * 0.5f;
    for (const game::Prop& prop : scene.props) {
        const std::array<float, 16>& m = prop.transform.m;
        if (prop.model == game::ModelId::CharacterHome || prop.model == game::ModelId::CharacterAway) {
            const float scale = std::sqrt(m[4] * m[4] + m[5] * m[5] + m[6] * m[6]);
            const float height = std::max(m[13], 0.0f);
            const float lift = std::clamp(1.0f - height * kCharacterFade, 0.0f, 1.0f);
            const float reach = kCharacterBlobShift * scale;
            stamp({{m[12] - scene.sun.x * reach, 0.0f, m[14] - scene.sun.z * reach}, kCharacterBlobRadius * scale * (2.0f - lift), kCharacterBlobAlpha * lift});
        } else if (prop.model == game::ModelId::Ball) {
            const float x = m[12];
            const float z = m[14];
            const bool over_table = std::fabs(x) < half_width && std::fabs(z) < half_length && m[13] >= court_.surface_height;
            const float surface = over_table ? court_.surface_height : 0.0f;
            const float height = std::max(m[13] - surface, 0.0f);
            const float radius = game::kBallRadius * (kBallBlobRadius + kBallBlobSpread * height);
            stamp({{x, surface, z}, radius, kBallBlobAlpha * std::clamp(1.0f - height / kBallFade, 0.0f, 1.0f)});
        }
    }
    gl_.Disable(gl::kBlend);
    gl_.DepthMask(1);
    gl_.Enable(gl::kCullFace);
}

void Renderer::draw(const game::Scene& scene, RenderTarget target) {
    for (gl::GLuint attribute : {kPosition, kNormal, kColor, kUv, kJoints, kWeights}) gl_.EnableVertexAttribArray(attribute);
    gl_.ActiveTexture(gl::kTexture0);

    for (std::size_t index = 0; index < scene.skirts.size(); ++index) {
        const game::ModelId model = index == 0 ? game::ModelId::SkirtHome : game::ModelId::SkirtAway;
        for (const game::Prop& prop : scene.props) {
            if (prop.model == model) refresh_skirt(index, scene.skirts[index]);
        }
    }

    const bool projected = shadows_ == settings::Shadows::High && mask_framebuffer_;
    if (projected) draw_shadow_map(scene);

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

    const float aspect = (target.turn & 1) != 0 ? static_cast<float>(target.height) / static_cast<float>(target.width)
                                       : static_cast<float>(target.width) / static_cast<float>(target.height);
    const base::Mat4 projection = base::Mat4::perspective(scene.camera.fov_y, aspect, scene.camera.near_plane, scene.camera.far_plane);
    constexpr std::array<float, 4> kCosine{1.0f, 0.0f, -1.0f, 0.0f};
    constexpr std::array<float, 4> kSine{0.0f, 1.0f, 0.0f, -1.0f};
    const auto way = static_cast<std::size_t>(target.turn & 3);
    base::Mat4 quarter_turn = base::Mat4::identity();
    quarter_turn.m[0] = kCosine[way];
    quarter_turn.m[1] = kSine[way];
    quarter_turn.m[4] = -kSine[way];
    quarter_turn.m[5] = kCosine[way];
    const base::Mat4 view_projection = (target.turn != 0 ? quarter_turn * projection : projection) * scene.camera.view;

    if (projected) {
        gl_.ActiveTexture(gl::kTexture1);
        gl_.BindTexture(gl::kTexture2d, mask_texture_);
        gl_.ActiveTexture(gl::kTexture0);
    }

    const Program* active = nullptr;
    const auto use = [&](const Program& program) {
        if (active == &program) return;
        active = &program;
        gl_.UseProgram(program.id);
        gl_.UniformMatrix4fv(program.view_projection, 1, 0, view_projection.m.data());
        gl_.Uniform3f(program.sun, scene.sun.x, scene.sun.y, scene.sun.z);
        gl_.Uniform1i(program.skin, 0);
        gl_.Uniform1i(program.shadow, 1);
        gl_.Uniform4f(program.mask, 0.0f, 0.0f, 2.0f / kMaskExtent, kMaskTexel);
    };

    for (const game::Prop& prop : scene.props) {
        const bool skinned = prop.pose >= 0;
        const bool receives = projected && (prop.model == game::ModelId::Floor || prop.model == game::ModelId::Table);
        const Program& program = skinned ? skinned_ : (receives ? receiver_ : flat_);
        use(program);
        if (skinned) gl_.Uniform4fv(program.bones, static_cast<gl::GLsizei>(game::kMaxJoints * 3), scene.palettes[static_cast<std::size_t>(prop.pose)].rows.data());

        gl_.UniformMatrix4fv(program.model, 1, 0, prop.transform.m.data());
        gl_.BindTexture(gl::kTexture2d, prop.skin ? skins_[game::index_of(*prop.skin)] : plain_);
        bind_mesh(meshes_[static_cast<std::size_t>(prop.model)]);
    }

    if (shadows_ == settings::Shadows::Low) draw_blobs(scene, view_projection);

    if (projected) {
        gl_.ActiveTexture(gl::kTexture1);
        gl_.BindTexture(gl::kTexture2d, 0);
        gl_.ActiveTexture(gl::kTexture0);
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
