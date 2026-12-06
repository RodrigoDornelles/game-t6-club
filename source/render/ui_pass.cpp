#include "t6club/render/renderer.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace T6::render {

namespace {

enum UiAttribute : gl::GLuint { kUiPosition = 0, kUiUv = 1, kUiShape = 2, kUiSoftness = 3, kUiColor = 4 };
constexpr std::array<UiAttribute, 5> kUiAttributes{kUiPosition, kUiUv, kUiShape, kUiSoftness, kUiColor};

constexpr const char* kFlatPrefix = "#define FLAT 1\n";

const void* offset_pointer(std::size_t offset) { return reinterpret_cast<const void*>(offset); }

}

base::Result<void> Renderer::link_ui_program(UiProgram& program, const assets::ShaderSources& sources, bool flat) {
    auto vertex = compile(gl::kVertexShader, sources.vertex);
    if (!vertex) return std::unexpected{std::move(vertex.error())};
    auto fragment = compile(gl::kFragmentShader, flat ? kFlatPrefix + sources.fragment : sources.fragment);
    if (!fragment) {
        gl_.DeleteShader(*vertex);
        return std::unexpected{std::move(fragment.error())};
    }

    program.id = gl_.CreateProgram();
    gl_.AttachShader(program.id, *vertex);
    gl_.AttachShader(program.id, *fragment);
    gl_.BindAttribLocation(program.id, kUiPosition, "aPosition");
    gl_.BindAttribLocation(program.id, kUiUv, "aUv");
    gl_.BindAttribLocation(program.id, kUiShape, "aShape");
    gl_.BindAttribLocation(program.id, kUiSoftness, "aSoftness");
    gl_.BindAttribLocation(program.id, kUiColor, "aColor");
    gl_.LinkProgram(program.id);
    gl_.DeleteShader(*vertex);
    gl_.DeleteShader(*fragment);

    gl::GLint linked = 0;
    gl_.GetProgramiv(program.id, gl::kLinkStatus, &linked);
    if (!linked) {
        char log[512]{};
        gl_.GetProgramInfoLog(program.id, sizeof log, nullptr, log);
        gl_.DeleteProgram(program.id);
        program = {};
        return base::fail(std::string{"ui program link failed: "} + log);
    }
    program.row_x = gl_.GetUniformLocation(program.id, "uRowX");
    program.row_y = gl_.GetUniformLocation(program.id, "uRowY");
    program.texture = gl_.GetUniformLocation(program.id, "uTexture");
    program.alpha_only = gl_.GetUniformLocation(program.id, "uAlphaOnly");
    return {};
}

base::Result<void> Renderer::initialize_ui(const assets::ShaderSources& sources) {
    release_ui();
    if (auto linked = link_ui_program(ui_shapes_, sources, false); !linked) return linked;
    if (auto linked = link_ui_program(ui_flat_, sources, true); !linked) {
        release_ui();
        return linked;
    }

    // Every DrawCommand is a run of quads, so one static index list serves them all; the vertex pointers move to each run's first quad.
    std::vector<std::uint16_t> indices;
    indices.reserve(ui::kMaxQuadsPerCommand * 6);
    for (std::uint32_t quad = 0; quad < ui::kMaxQuadsPerCommand; ++quad) {
        const auto base = static_cast<std::uint16_t>(quad * 4);
        for (std::uint16_t corner : {0, 1, 2, 0, 2, 3}) indices.push_back(static_cast<std::uint16_t>(base + corner));
    }
    gl_.GenBuffers(1, &ui_quads_);
    gl_.BindBuffer(gl::kElementArrayBuffer, ui_quads_);
    gl_.BufferData(gl::kElementArrayBuffer, static_cast<gl::GLsizeiptr>(indices.size() * sizeof(std::uint16_t)), indices.data(), gl::kStaticDraw);
    gl_.BindBuffer(gl::kElementArrayBuffer, 0);
    gl_.GenBuffers(1, &ui_vertices_);
    atlas_revision_ = 0;
    return {};
}

void Renderer::upload_atlas(const ui::Atlas& atlas) {
    if (!atlas_) gl_.GenTextures(1, &atlas_);
    gl_.BindTexture(gl::kTexture2d, atlas_);
    gl_.PixelStorei(gl::kUnpackAlignment, 1);
    gl_.TexImage2D(gl::kTexture2d, 0, static_cast<gl::GLint>(gl::kAlpha), atlas.width, atlas.height, 0, gl::kAlpha, gl::kUnsignedByte, atlas.alpha.data());
    gl_.PixelStorei(gl::kUnpackAlignment, 4);
    gl_.TexParameteri(gl::kTexture2d, gl::kTextureMinFilter, static_cast<gl::GLint>(gl::kLinear));
    gl_.TexParameteri(gl::kTexture2d, gl::kTextureMagFilter, static_cast<gl::GLint>(gl::kLinear));
    gl_.TexParameteri(gl::kTexture2d, gl::kTextureWrapS, static_cast<gl::GLint>(gl::kClampToEdge));
    gl_.TexParameteri(gl::kTexture2d, gl::kTextureWrapT, static_cast<gl::GLint>(gl::kClampToEdge));
    atlas_revision_ = atlas.revision;
}

void Renderer::release_ui() {
    for (UiProgram* program : {&ui_shapes_, &ui_flat_}) {
        if (program->id) gl_.DeleteProgram(program->id);
        *program = {};
    }
    for (gl::GLuint* buffer : {&ui_vertices_, &ui_quads_}) {
        if (*buffer) gl_.DeleteBuffers(1, buffer);
        *buffer = 0;
    }
    if (atlas_) gl_.DeleteTextures(1, &atlas_);
    atlas_ = 0;
    atlas_revision_ = 0;
}

void Renderer::draw(const ui::DrawList& list, RenderTarget target) {
    if (!ui_shapes_.id || list.commands().empty()) return;
    const ui::Atlas& atlas = list.typography().atlas();
    if (atlas.revision != atlas_revision_ && !atlas.alpha.empty()) upload_atlas(atlas);

    gl_.BindFramebuffer(gl::kFramebuffer, target.framebuffer);
    gl_.Viewport(0, 0, target.width, target.height);
    gl_.Disable(gl::kDepthTest);
    gl_.Disable(gl::kCullFace);
    gl_.DepthMask(0);
    gl_.Enable(gl::kBlend);
    gl_.BlendFunc(gl::kSrcAlpha, gl::kOneMinusSrcAlpha);
    gl_.ActiveTexture(gl::kTexture0);

    const std::span<const ui::Vertex> vertices = list.vertices();
    gl_.BindBuffer(gl::kArrayBuffer, ui_vertices_);
    gl_.BufferData(gl::kArrayBuffer, static_cast<gl::GLsizeiptr>(vertices.size_bytes()), vertices.data(), gl::kStreamDraw);
    gl_.BindBuffer(gl::kElementArrayBuffer, ui_quads_);
    for (gl::GLuint attribute : kUiAttributes) gl_.EnableVertexAttribArray(attribute);

    const float frame_w = static_cast<float>(target.width);
    const float frame_h = static_cast<float>(target.height);
    // Clip x and y from a DrawList pixel, for each way the picture can lie in the frame.
    const std::array<std::array<float, 3>, 4> rows_x{{{2.0f / frame_w, 0.0f, -1.0f}, {0.0f, 2.0f / frame_w, -1.0f}, {-2.0f / frame_w, 0.0f, 1.0f}, {0.0f, -2.0f / frame_w, 1.0f}}};
    const std::array<std::array<float, 3>, 4> rows_y{{{0.0f, -2.0f / frame_h, 1.0f}, {2.0f / frame_h, 0.0f, -1.0f}, {0.0f, 2.0f / frame_h, -1.0f}, {-2.0f / frame_h, 0.0f, 1.0f}}};
    const std::size_t way = static_cast<std::size_t>(target.turn & 3);
    const std::array<float, 3>& row_x = rows_x[way];
    const std::array<float, 3>& row_y = rows_y[way];

    const UiProgram* active = nullptr;
    gl::GLuint bound = 0;
    bool first_bind = true;
    bool scissor = false;
    for (const ui::DrawCommand& command : list.commands()) {
        const UiProgram& program = command.flat ? ui_flat_ : ui_shapes_;
        const gl::GLuint texture = command.texture == ui::kAtlasTexture ? atlas_ : command.texture;
        const bool switched = active != &program;
        if (switched) {
            active = &program;
            gl_.UseProgram(program.id);
            gl_.Uniform3f(program.row_x, row_x[0], row_x[1], row_x[2]);
            gl_.Uniform3f(program.row_y, row_y[0], row_y[1], row_y[2]);
            gl_.Uniform1i(program.texture, 0);
        }
        if (switched || first_bind || texture != bound) {
            gl_.BindTexture(gl::kTexture2d, texture);
            gl_.Uniform1f(program.alpha_only, command.texture == ui::kAtlasTexture ? 1.0f : 0.0f);
            bound = texture;
            first_bind = false;
        }

        if (command.clip.active() != scissor) {
            scissor = command.clip.active();
            scissor ? gl_.Enable(gl::kScissorTest) : gl_.Disable(gl::kScissorTest);
        }
        if (scissor) {
            const ui::Clip& c = command.clip;
            switch (way) {
                case 1: gl_.Scissor(c.y, c.x, c.h, c.w); break;
                case 2: gl_.Scissor(target.width - c.x - c.w, c.y, c.w, c.h); break;
                case 3: gl_.Scissor(target.width - c.y - c.h, target.height - c.x - c.w, c.h, c.w); break;
                default: gl_.Scissor(c.x, target.height - c.y - c.h, c.w, c.h); break;
            }
        }

        const std::size_t base = static_cast<std::size_t>(command.first_quad) * 4 * sizeof(ui::Vertex);
        constexpr auto stride = static_cast<gl::GLsizei>(sizeof(ui::Vertex));
        gl_.VertexAttribPointer(kUiPosition, 2, gl::kFloat, 0, stride, offset_pointer(base + offsetof(ui::Vertex, x)));
        gl_.VertexAttribPointer(kUiUv, 2, gl::kFloat, 0, stride, offset_pointer(base + offsetof(ui::Vertex, u)));
        gl_.VertexAttribPointer(kUiShape, 4, gl::kFloat, 0, stride, offset_pointer(base + offsetof(ui::Vertex, corner_x)));
        gl_.VertexAttribPointer(kUiSoftness, 1, gl::kFloat, 0, stride, offset_pointer(base + offsetof(ui::Vertex, softness)));
        gl_.VertexAttribPointer(kUiColor, 4, gl::kUnsignedByte, 1, stride, offset_pointer(base + offsetof(ui::Vertex, color)));
        gl_.DrawElements(gl::kTriangles, static_cast<gl::GLsizei>(command.quad_count * 6), gl::kUnsignedShort, nullptr);
    }

    for (gl::GLuint attribute : kUiAttributes) gl_.DisableVertexAttribArray(attribute);
    gl_.Disable(gl::kScissorTest);
    gl_.Disable(gl::kBlend);
    gl_.Enable(gl::kDepthTest);
    gl_.Enable(gl::kCullFace);
    gl_.DepthMask(1);
    gl_.BindTexture(gl::kTexture2d, 0);
    gl_.BindBuffer(gl::kArrayBuffer, 0);
    gl_.BindBuffer(gl::kElementArrayBuffer, 0);
    gl_.UseProgram(0);
}

}
