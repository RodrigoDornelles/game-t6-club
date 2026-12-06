#include "t6club/app/credits.hpp"

#include <utility>

namespace T6::app {

namespace {

constexpr std::string_view kBlank = " \t\r\n";

std::string_view trimmed(std::string_view text) {
    const std::size_t begin = text.find_first_not_of(kBlank);
    if (begin == std::string_view::npos) return {};
    return text.substr(begin, text.find_last_not_of(kBlank) - begin + 1);
}

}

void Credits::parse(std::string contents) {
    text = std::move(contents);
    sections.clear();
    std::erase(text, '\r');

    std::string_view rest = text;
    while (!rest.empty()) {
        const std::size_t gap = rest.find("\n\n");
        const std::string_view block = trimmed(rest.substr(0, gap));
        rest = gap == std::string_view::npos ? std::string_view{} : rest.substr(gap + 2);
        if (block.empty()) continue;
        const std::size_t line = block.find('\n');
        sections.push_back({trimmed(block.substr(0, line)), line == std::string_view::npos ? std::string_view{} : trimmed(block.substr(line + 1))});
    }
}

}
