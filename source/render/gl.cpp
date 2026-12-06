#include "t6club/render/gl.hpp"

#include <dlfcn.h>

#include <initializer_list>

namespace T6::render::gl {

namespace {

// Some frontends only hand out extension entry points through their resolver;
// the GL 1.x/ES 2.0 core ones then have to come from the system library.
void* system_library() {
    static void* handle = [] {
        for (const char* name : {"libGLESv2.so.2", "libGLESv2.so", "libGL.so.1"}) {
            if (void* h = dlopen(name, RTLD_LAZY | RTLD_LOCAL)) return h;
        }
        return static_cast<void*>(nullptr);
    }();
    return handle;
}

GenericProc resolve(Resolver resolver, const char* name) {
    if (GenericProc proc = resolver(name)) return proc;
    void* handle = system_library();
    return handle ? reinterpret_cast<GenericProc>(dlsym(handle, name)) : nullptr;
}

}

const char* load(Api& api, Resolver resolver) {
    api.ClearDepthf = reinterpret_cast<decltype(api.ClearDepthf)>(resolve(resolver, "glClearDepthf"));

#define PINGPING_GL_LOAD(name, ret, args)                                         \
    api.name = reinterpret_cast<decltype(api.name)>(resolve(resolver, "gl" #name)); \
    if (!api.name) return "gl" #name;
    PINGPING_GL_FUNCTIONS(PINGPING_GL_LOAD)
#undef PINGPING_GL_LOAD
    return nullptr;
}

}
