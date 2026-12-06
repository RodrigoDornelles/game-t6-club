#include "t6club/i18n/languages.hpp"

#include <array>

#include "t6club/assets/files.hpp"
#include "t6club/assets/layout.hpp"

namespace T6::i18n {

namespace {

struct LanguageFile {
    std::string_view code;
    std::string_view file;
};

// A language is added here and by its file in assets/i18n. The .pot is the template and the English language at once.
constexpr std::array<LanguageFile, 2> kFiles{{{"en-US", "en-US.pot"}, {"pt-BR", "pt-BR.po"}}};
constexpr std::string_view kNameHeader = "Language-Name";

}

Languages::~Languages() { use(nullptr); }

void Languages::load(const std::string& directory) {
    use(nullptr);
    languages_.clear();
    current_.clear();
    const std::string base = assets::join_path(directory, assets::kLanguagesDirectory);
    for (const LanguageFile& file : kFiles) {
        auto text = assets::read_file(assets::join_path(base, file.file));
        if (!text) continue;
        Language& language = languages_.emplace_back();
        language.code = std::string{file.code};
        language.catalog.parse(*text);
        const std::string_view name = language.catalog.header(kNameHeader);
        language.name = name.empty() ? language.code : std::string{name};
    }
}

bool Languages::select(std::string_view code) {
    const std::size_t at = index_of(code);
    const bool found = at < languages_.size();
    if (!found) {
        use(nullptr);
        current_ = std::string{kDefaultLanguage};
        return false;
    }
    use(&languages_[at].catalog);
    current_ = languages_[at].code;
    return true;
}

std::size_t Languages::index_of(std::string_view code) const {
    for (std::size_t i = 0; i < languages_.size(); ++i) {
        if (languages_[i].code == code) return i;
    }
    return languages_.size();
}

std::string_view Languages::name_of(std::string_view code) const {
    const std::size_t at = index_of(code);
    return at < languages_.size() ? std::string_view{languages_[at].name} : code;
}

}
