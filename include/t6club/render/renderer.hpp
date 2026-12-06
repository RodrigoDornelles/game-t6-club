#pragma once

#include <array>
#include <string>
#include <string_view>
#include <vector>

#include "t6club/game/scene.hpp"
#include "t6club/assets/asset_set.hpp"
#include "t6club/render/gl.hpp"
#include "t6club/ui/draw_list.hpp"
#include "t6club/base/result.hpp"
#include "t6club/settings/settings.hpp"

namespace T6::render {

struct RenderTarget {
    unsigned int framebuffer;
    int width;
    int height;
    // Quarter turns, counter-clockwise, the picture is turned by into this frame (0 to 3); with an odd number it was laid out for a frame
    // of height x width.
    int turn = 0;
};

class Renderer {
public:
    explicit Renderer(const gl::Api& api) : gl_{api} {}
    Renderer(const Renderer&) = delete;
    Renderer& operator=(const Renderer&) = delete;

    base::Result<void> initialize(const assets::AssetSet& content, const settings::Settings& settings = {});
    // Brings the GPU in line with the settings: shadows switch on the spot, and whatever the content now holds that differs from what was
    // uploaded (skins decoded at another size, characters shaped at another level; run assets::apply first) is uploaded again.
    // High shadows are projected: they need a framebuffer to render into and two more programs; when the device refuses, the error says why
    // and the shadows fall back to Low (the blobs; the occlusion baked into the characters is the assets' business).
    base::Result<void> apply(const settings::Settings& settings, const assets::AssetSet& content);
    // The mode in force, which is Low when High was asked for and is not available here.
    settings::Shadows shadows() const { return shadows_; }
    // Replaces a model's vertices and indices; the counts may differ from before.
    void update_mesh(game::ModelId model, const assets::MeshData& mesh);
    void draw(const game::Scene& scene, RenderTarget target);
    // Compiles the 2D pass from shaders/ui.*; until it succeeds draw(DrawList) does nothing.
    base::Result<void> initialize_ui(const assets::ShaderSources& sources);
    // The 2D pass, after the scene on the same target: blended, no depth, scissored per command, one draw call per DrawCommand.
    // Uploads the typography atlas again whenever it was rebuilt, and leaves the GL state the way draw(Scene) expects it.
    void draw(const ui::DrawList& list, RenderTarget target);
    void release();

private:
    struct GpuMesh {
        gl::GLuint vertices = 0;
        gl::GLuint indices = 0;
        gl::GLsizei index_count = 0;
    };

    struct Program {
        gl::GLuint id = 0;
        gl::GLint view_projection = -1;
        gl::GLint model = -1;
        gl::GLint sun = -1;
        gl::GLint skin = -1;
        gl::GLint bones = -1;
        gl::GLint plane = -1;
        gl::GLint mask = -1;
        gl::GLint channel = -1;
        gl::GLint shadow = -1;
        gl::GLint blob = -1;
        gl::GLint tint = -1;
    };

    struct Decal {
        base::Vec3 center;
        float radius;
        float alpha;
    };

    struct UiProgram {
        gl::GLuint id = 0;
        gl::GLint row_x = -1;
        gl::GLint row_y = -1;
        gl::GLint texture = -1;
        gl::GLint alpha_only = -1;
    };

    base::Result<gl::GLuint> compile(gl::GLenum type, const std::string& source);
    base::Result<void> link_ui_program(UiProgram& program, const assets::ShaderSources& sources, bool flat);
    void upload_atlas(const ui::Atlas& atlas);
    void release_ui();
    base::Result<void> link_program(Program& program, const assets::ShaderSources& sources, std::string_view defines);
    base::Result<void> prepare_projected_shadows(const assets::ShaderSources& lit);
    void draw_shadow_map(const game::Scene& scene);
    void draw_blobs(const game::Scene& scene, const base::Mat4& view_projection);
    void bind_mesh(const GpuMesh& mesh);
    void replace_skins(const assets::AssetSet& content);
    void upload(GpuMesh& target, const assets::MeshData& mesh);
    void refresh_skirt(std::size_t index, const game::SkirtShape& shape);
    gl::GLuint upload(const assets::TextureData& texture);

    gl::Api gl_;
    Program flat_;
    Program skinned_;
    Program receiver_;
    Program caster_flat_;
    Program caster_skinned_;
    Program blob_;
    gl::GLuint blob_vertices_ = 0;
    gl::GLuint blob_indices_ = 0;
    gl::GLuint mask_texture_ = 0;
    gl::GLuint mask_framebuffer_ = 0;
    settings::Shadows shadows_ = settings::Shadows::Off;
    settings::Quality skin_quality_ = settings::Quality::High;
    settings::Quality model_quality_ = settings::Quality::High;
    bool occluded_ = true;
    bool soft_ = true;
    game::Court court_;
    std::array<GpuMesh, game::kModelCount> meshes_{};
    std::array<gl::GLuint, game::kSkins.size()> skins_{};
    gl::GLuint plain_ = 0;
    std::array<std::vector<assets::Vertex>, 2> skirt_vertices_;

    UiProgram ui_shapes_;
    UiProgram ui_flat_;
    gl::GLuint ui_vertices_ = 0;
    gl::GLuint ui_quads_ = 0;
    gl::GLuint atlas_ = 0;
    unsigned atlas_revision_ = 0;
};

}
