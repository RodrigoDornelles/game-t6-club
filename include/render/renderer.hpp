#pragma once

#include <array>
#include <string>
#include <vector>

#include "game/scene.hpp"
#include "assets/asset_set.hpp"
#include "render/gl.hpp"
#include "ui/draw_list.hpp"
#include "base/result.hpp"

namespace pingping::render {

struct RenderTarget {
    unsigned int framebuffer;
    int width;
    int height;
};

class Renderer {
public:
    explicit Renderer(const gl::Api& api) : gl_{api} {}
    Renderer(const Renderer&) = delete;
    Renderer& operator=(const Renderer&) = delete;

    base::Result<void> initialize(const assets::AssetSet& content);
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
    };

    struct UiProgram {
        gl::GLuint id = 0;
        gl::GLint target = -1;
        gl::GLint texture = -1;
        gl::GLint alpha_only = -1;
    };

    base::Result<gl::GLuint> compile(gl::GLenum type, const std::string& source);
    base::Result<void> link_ui_program(UiProgram& program, const assets::ShaderSources& sources, bool flat);
    void upload_atlas(const ui::Atlas& atlas);
    void release_ui();
    base::Result<void> link_program(Program& program, const assets::ShaderSources& sources, bool skinned);
    void upload(GpuMesh& target, const assets::MeshData& mesh);
    void refresh_skirt(std::size_t index, const game::SkirtShape& shape);
    gl::GLuint upload(const assets::TextureData& texture);

    gl::Api gl_;
    Program flat_;
    Program skinned_;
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
