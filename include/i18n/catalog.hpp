#pragma once

#include <functional>
#include <initializer_list>
#include <string>
#include <string_view>
#include <unordered_map>

namespace pingping::i18n {

struct TextHash {
    using is_transparent = void;
    std::size_t operator()(std::string_view text) const { return std::hash<std::string_view>{}(text); }
};

// The translations of one language, read from the text of a gettext .po file: msgid / msgstr pairs, strings split over several lines,
// the escapes \n \t \" \\, # comments, and the header entry (msgid "") whose "Key: value" lines are kept. Entries marked fuzzy or left
// without a msgstr are skipped, so the msgid itself stands in for them. Plurals and contexts are not supported.
class Catalog {
public:
    void parse(std::string_view text);

    // The translation of `msgid`, or `msgid` itself when there is none.
    std::string_view translate(std::string_view msgid) const;
    // A header value ("Language-Name"), or empty.
    std::string_view header(std::string_view key) const;
    std::size_t size() const { return entries_.size(); }

private:
    std::unordered_map<std::string, std::string, TextHash, std::equal_to<>> entries_;
    std::unordered_map<std::string, std::string, TextHash, std::equal_to<>> headers_;
};

// The catalog every screen reads through tr(). One is active at a time; none means the msgids are shown as written.
void use(const Catalog* catalog);
std::string_view tr(std::string_view msgid);
// The translation of `msgid` with {0}, {1}... replaced by the arguments, so a translation may put them in any order.
std::string format(std::string_view msgid, std::initializer_list<std::string_view> args);

}
