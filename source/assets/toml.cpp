#include "t6club/assets/toml.hpp"

#include <map>

namespace T6::assets {

namespace {

std::string_view trimmed(std::string_view text) {
    constexpr std::string_view kBlank = " \t\r";
    const std::size_t first = text.find_first_not_of(kBlank);
    if (first == std::string_view::npos) return {};
    return text.substr(first, text.find_last_not_of(kBlank) - first + 1);
}

// The text of a "quoted" value with its escapes, and what follows the closing quote.
std::string unquote(std::string_view text) {
    std::string out;
    for (std::size_t i = 1; i < text.size(); ++i) {
        if (text[i] == '"') break;
        if (text[i] == '\\' && i + 1 < text.size()) {
            ++i;
            out += text[i] == 'n' ? '\n' : text[i] == 't' ? '\t' : text[i];
        } else {
            out += text[i];
        }
    }
    return out;
}

}

std::vector<TomlEntry> parse_toml(std::string_view text) {
    std::vector<TomlEntry> entries;
    std::string table;
    std::map<std::string, int, std::less<>> counts;

    while (!text.empty()) {
        const std::size_t end = text.find('\n');
        std::string_view line = trimmed(text.substr(0, end));
        text = end == std::string_view::npos ? std::string_view{} : text.substr(end + 1);
        if (line.empty() || line.front() == '#') continue;

        if (line.front() == '[') {
            const bool array = line.starts_with("[[");
            const std::size_t open = array ? 2 : 1;
            const std::size_t close = line.find(']');
            const std::string name{trimmed(line.substr(open, close == std::string_view::npos ? std::string_view::npos : close - open))};
            table = array ? name + "#" + std::to_string(counts[name]++) : name;
            continue;
        }

        const std::size_t equals = line.find('=');
        if (equals == std::string_view::npos) continue;
        TomlEntry entry{table, std::string{trimmed(line.substr(0, equals))}, {}, false};
        const std::string_view value = trimmed(line.substr(equals + 1));
        if (value.starts_with('"')) {
            entry.value = unquote(value);
            entry.quoted = true;
        } else {
            const std::size_t comment = value.find('#');
            entry.value = std::string{trimmed(value.substr(0, comment))};
            if (entry.value.empty()) continue;
        }
        entries.push_back(std::move(entry));
    }
    return entries;
}

}
