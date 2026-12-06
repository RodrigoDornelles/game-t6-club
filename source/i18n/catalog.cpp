#include "t6club/i18n/catalog.hpp"

namespace T6::i18n {

namespace {

const Catalog* active = nullptr;

std::string_view trimmed(std::string_view text) {
    constexpr std::string_view kBlank = " \t\r";
    const std::size_t first = text.find_first_not_of(kBlank);
    if (first == std::string_view::npos) return {};
    return text.substr(first, text.find_last_not_of(kBlank) - first + 1);
}

// The text between the quotes of a line like `"Back\n"`, unescaped, added to `out`. Anything outside the quotes is ignored.
void append_quoted(std::string_view line, std::string& out) {
    const std::size_t open = line.find('"');
    const std::size_t close = line.rfind('"');
    if (open == std::string_view::npos || close <= open) return;
    for (std::size_t i = open + 1; i < close; ++i) {
        char c = line[i];
        if (c == '\\' && i + 1 < close) {
            switch (line[++i]) {
                case 'n': c = '\n'; break;
                case 't': c = '\t'; break;
                default: c = line[i]; break;
            }
        }
        out += c;
    }
}

bool starts_with(std::string_view text, std::string_view prefix) { return text.substr(0, prefix.size()) == prefix; }

}

void Catalog::parse(std::string_view text) {
    enum class Field { None, Id, Str };
    Field field = Field::None;
    std::string id;
    std::string str;
    bool fuzzy = false;
    bool pending = false;

    const auto commit = [&] {
        if (pending && id.empty()) {
            std::string_view lines = str;
            while (!lines.empty()) {
                const std::size_t end = lines.find('\n');
                const std::string_view line = lines.substr(0, end);
                lines = end == std::string_view::npos ? std::string_view{} : lines.substr(end + 1);
                const std::size_t colon = line.find(':');
                if (colon != std::string_view::npos) headers_[std::string{trimmed(line.substr(0, colon))}] = std::string{trimmed(line.substr(colon + 1))};
            }
        } else if (pending && !str.empty() && !fuzzy) {
            entries_[id] = str;
        }
        id.clear();
        str.clear();
        fuzzy = false;
        pending = false;
        field = Field::None;
    };

    while (!text.empty()) {
        const std::size_t end = text.find('\n');
        const std::string_view line = trimmed(text.substr(0, end));
        text = end == std::string_view::npos ? std::string_view{} : text.substr(end + 1);
        if (line.empty()) {
            commit();
        } else if (line.front() == '#') {
            if (starts_with(line, "#,") && line.find("fuzzy") != std::string_view::npos) fuzzy = true;
        } else if (starts_with(line, "msgid")) {
            if (field == Field::Str) commit();
            field = Field::Id;
            pending = true;
            append_quoted(line, id);
        } else if (starts_with(line, "msgstr")) {
            field = Field::Str;
            append_quoted(line, str);
        } else if (line.front() == '"') {
            append_quoted(line, field == Field::Str ? str : id);
        }
    }
    commit();
}

std::string_view Catalog::translate(std::string_view msgid) const {
    const auto found = entries_.find(msgid);
    return found == entries_.end() ? msgid : std::string_view{found->second};
}

std::string_view Catalog::header(std::string_view key) const {
    const auto found = headers_.find(key);
    return found == headers_.end() ? std::string_view{} : std::string_view{found->second};
}

void use(const Catalog* catalog) { active = catalog; }

std::string_view tr(std::string_view msgid) { return active ? active->translate(msgid) : msgid; }

std::string format(std::string_view msgid, std::initializer_list<std::string_view> args) {
    const std::string_view text = tr(msgid);
    std::string out;
    for (std::size_t i = 0; i < text.size(); ++i) {
        const bool token = text[i] == '{' && i + 2 < text.size() && text[i + 1] >= '0' && text[i + 1] <= '9' && text[i + 2] == '}';
        const std::size_t which = token ? static_cast<std::size_t>(text[i + 1] - '0') : 0;
        if (token && which < args.size()) {
            out += *(args.begin() + which);
            i += 2;
        } else {
            out += text[i];
        }
    }
    return out;
}

}
