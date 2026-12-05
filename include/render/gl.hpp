#pragma once

#include <cstddef>

namespace pingping::render::gl {

using GLenum = unsigned int;
using GLuint = unsigned int;
using GLint = int;
using GLsizei = int;
using GLbitfield = unsigned int;
using GLboolean = unsigned char;
using GLfloat = float;
using GLchar = char;
using GLubyte = unsigned char;
using GLsizeiptr = std::ptrdiff_t;

inline constexpr GLenum kColorBufferBit = 0x4000;
inline constexpr GLenum kDepthBufferBit = 0x0100;
inline constexpr GLenum kTriangles = 0x0004;
inline constexpr GLenum kDepthTest = 0x0B71;
inline constexpr GLenum kCullFace = 0x0B44;
inline constexpr GLenum kBlend = 0x0BE2;
inline constexpr GLenum kScissorTest = 0x0C11;
inline constexpr GLenum kBack = 0x0405;
inline constexpr GLenum kCounterClockwise = 0x0901;
inline constexpr GLenum kLessOrEqual = 0x0203;
inline constexpr GLenum kTexture2d = 0x0DE1;
inline constexpr GLenum kTexture0 = 0x84C0;
inline constexpr GLenum kTexture1 = 0x84C1;
inline constexpr GLenum kTextureMagFilter = 0x2800;
inline constexpr GLenum kTextureMinFilter = 0x2801;
inline constexpr GLenum kTextureWrapS = 0x2802;
inline constexpr GLenum kTextureWrapT = 0x2803;
inline constexpr GLenum kLinear = 0x2601;
inline constexpr GLenum kLinearMipmapNearest = 0x2701;
inline constexpr GLenum kClampToEdge = 0x812F;
inline constexpr GLenum kRgba = 0x1908;
inline constexpr GLenum kAlpha = 0x1906;
inline constexpr GLenum kSrcAlpha = 0x0302;
inline constexpr GLenum kOneMinusSrcAlpha = 0x0303;
inline constexpr GLenum kUnsignedShort5551 = 0x8034;
inline constexpr GLenum kUnpackAlignment = 0x0CF5;
inline constexpr GLenum kByte = 0x1400;
inline constexpr GLenum kUnsignedByte = 0x1401;
inline constexpr GLenum kUnsignedShort = 0x1403;
inline constexpr GLenum kFloat = 0x1406;
inline constexpr GLenum kRenderer = 0x1F01;
inline constexpr GLenum kArrayBuffer = 0x8892;
inline constexpr GLenum kElementArrayBuffer = 0x8893;
inline constexpr GLenum kStaticDraw = 0x88E4;
inline constexpr GLenum kStreamDraw = 0x88E0;
inline constexpr GLenum kFragmentShader = 0x8B30;
inline constexpr GLenum kVertexShader = 0x8B31;
inline constexpr GLenum kCompileStatus = 0x8B81;
inline constexpr GLenum kLinkStatus = 0x8B82;
inline constexpr GLenum kFramebuffer = 0x8D40;
inline constexpr GLenum kColorAttachment0 = 0x8CE0;
inline constexpr GLenum kFramebufferComplete = 0x8CD5;
inline constexpr GLenum kOne = 1;

#define PINGPING_GL_FUNCTIONS(X)                                                  \
    X(ActiveTexture, void, (GLenum))                                              \
    X(AttachShader, void, (GLuint, GLuint))                                       \
    X(BindTexture, void, (GLenum, GLuint))                                        \
    X(BlendFunc, void, (GLenum, GLenum))                                          \
    X(DeleteTextures, void, (GLsizei, const GLuint*))                             \
    X(GenerateMipmap, void, (GLenum))                                             \
    X(GenTextures, void, (GLsizei, GLuint*))                                      \
    X(PixelStorei, void, (GLenum, GLint))                                         \
    X(TexImage2D, void, (GLenum, GLint, GLint, GLsizei, GLsizei, GLint, GLenum, GLenum, const void*)) \
    X(TexParameteri, void, (GLenum, GLenum, GLint))                               \
    X(Uniform1i, void, (GLint, GLint))                                            \
    X(BindAttribLocation, void, (GLuint, GLuint, const GLchar*))                  \
    X(BindBuffer, void, (GLenum, GLuint))                                         \
    X(BindFramebuffer, void, (GLenum, GLuint))                                    \
    X(BufferData, void, (GLenum, GLsizeiptr, const void*, GLenum))                \
    X(Clear, void, (GLbitfield))                                                  \
    X(ClearColor, void, (GLfloat, GLfloat, GLfloat, GLfloat))                     \
    X(CompileShader, void, (GLuint))                                              \
    X(CreateProgram, GLuint, ())                                                  \
    X(CreateShader, GLuint, (GLenum))                                             \
    X(CullFace, void, (GLenum))                                                   \
    X(DeleteBuffers, void, (GLsizei, const GLuint*))                              \
    X(DeleteProgram, void, (GLuint))                                              \
    X(DeleteShader, void, (GLuint))                                               \
    X(DepthFunc, void, (GLenum))                                                  \
    X(DepthMask, void, (GLboolean))                                               \
    X(CheckFramebufferStatus, GLenum, (GLenum))                                   \
    X(DeleteFramebuffers, void, (GLsizei, const GLuint*))                         \
    X(FramebufferTexture2D, void, (GLenum, GLenum, GLenum, GLuint, GLint))        \
    X(GenFramebuffers, void, (GLsizei, GLuint*))                                  \
    X(Disable, void, (GLenum))                                                    \
    X(DisableVertexAttribArray, void, (GLuint))                                   \
    X(DrawElements, void, (GLenum, GLsizei, GLenum, const void*))                 \
    X(Enable, void, (GLenum))                                                     \
    X(EnableVertexAttribArray, void, (GLuint))                                    \
    X(FrontFace, void, (GLenum))                                                  \
    X(GenBuffers, void, (GLsizei, GLuint*))                                       \
    X(GetProgramInfoLog, void, (GLuint, GLsizei, GLsizei*, GLchar*))              \
    X(GetProgramiv, void, (GLuint, GLenum, GLint*))                               \
    X(GetShaderInfoLog, void, (GLuint, GLsizei, GLsizei*, GLchar*))               \
    X(GetShaderiv, void, (GLuint, GLenum, GLint*))                                \
    X(GetString, const GLubyte*, (GLenum))                                        \
    X(GetUniformLocation, GLint, (GLuint, const GLchar*))                         \
    X(LinkProgram, void, (GLuint))                                                \
    X(Scissor, void, (GLint, GLint, GLsizei, GLsizei))                            \
    X(ShaderSource, void, (GLuint, GLsizei, const GLchar* const*, const GLint*))  \
    X(Uniform1f, void, (GLint, GLfloat))                                          \
    X(Uniform3f, void, (GLint, GLfloat, GLfloat, GLfloat))                        \
    X(Uniform4f, void, (GLint, GLfloat, GLfloat, GLfloat, GLfloat))               \
    X(Uniform4fv, void, (GLint, GLsizei, const GLfloat*))                         \
    X(UniformMatrix4fv, void, (GLint, GLsizei, GLboolean, const GLfloat*))        \
    X(UseProgram, void, (GLuint))                                                 \
    X(VertexAttribPointer, void, (GLuint, GLint, GLenum, GLboolean, GLsizei, const void*)) \
    X(Viewport, void, (GLint, GLint, GLsizei, GLsizei))

struct Api {
#define PINGPING_GL_MEMBER(name, ret, args) ret(*name) args = nullptr;
    PINGPING_GL_FUNCTIONS(PINGPING_GL_MEMBER)
#undef PINGPING_GL_MEMBER
    void (*ClearDepthf)(GLfloat) = nullptr;
};

using GenericProc = void (*)();
using Resolver = GenericProc (*)(const char*);

// Returns the name of the first required entry point nobody could resolve, or nullptr when complete.
const char* load(Api& api, Resolver resolver);

}
