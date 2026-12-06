#pragma once

#include <deque>
#include <span>
#include <string>
#include <string_view>

#include "t6club/i18n/catalog.hpp"

namespace T6::i18n {

// A language the game ships: the code settings keep, the name it is called in itself and its translations.
struct Language {
    std::string code;
    std::string name;
    Catalog catalog;
};

// The languages found in assets/i18n (the table in languages.cpp says which files are languages). Selecting one makes it the one tr()
// reads; the msgids are English, so the English template needs no translations of its own.
class Languages {
public:
    Languages() = default;
    Languages(const Languages&) = delete;
    Languages& operator=(const Languages&) = delete;
    ~Languages();

    // Reads the files under `directory`/i18n; one that is missing is left out of the list.
    void load(const std::string& directory);
    std::size_t size() const { return languages_.size(); }
    const Language& at(std::size_t index) const { return languages_[index]; }
    // Makes `code` the active language; false (and English) when there is no such language.
    bool select(std::string_view code);
    std::string_view current() const { return current_; }
    std::string_view name_of(std::string_view code) const;
    std::size_t index_of(std::string_view code) const;

private:
    std::deque<Language> languages_;
    std::string current_;
};

inline constexpr std::string_view kDefaultLanguage = "en-US";

}
