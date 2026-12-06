#pragma once

#include <string>
#include <string_view>

#include "t6club/base/result.hpp"

namespace T6::assets {

base::Result<std::string> read_file(const std::string& path);

std::string directory_of(std::string_view path);

std::string join_path(std::string_view directory, std::string_view name);

}
