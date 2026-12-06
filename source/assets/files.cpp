#include "t6club/assets/files.hpp"

#include <cstdio>
#include <memory>

namespace T6::assets {

base::Result<std::string> read_file(const std::string& path) {
    std::unique_ptr<std::FILE, int (*)(std::FILE*)> file{std::fopen(path.c_str(), "rb"), &std::fclose};
    if (!file) return base::fail("cannot open " + path);

    std::string text;
    char chunk[1024];
    while (const std::size_t n = std::fread(chunk, 1, sizeof chunk, file.get())) text.append(chunk, n);
    return text;
}

std::string directory_of(std::string_view path) {
    const std::size_t slash = path.find_last_of("/\\");
    return slash == std::string_view::npos ? std::string{"."} : std::string{path.substr(0, slash)};
}

std::string join_path(std::string_view directory, std::string_view name) {
    std::string joined{directory};
    joined += '/';
    joined += name;
    return joined;
}

}
