#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace pingping::app {

struct CreditSection {
    std::string_view title;
    std::string_view body;
};

// assets/Credits.txt: sections separated by a blank line, the first line of a section is its title and the rest its text. The sections
// are views into `text`, which is why a Credits is not copied.
struct Credits {
    std::string text;
    std::vector<CreditSection> sections;

    Credits() = default;
    Credits(const Credits&) = delete;
    Credits& operator=(const Credits&) = delete;

    void parse(std::string contents);
};

}
