#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace T6::assets {

// One `key = value` of a TOML file, with the table it sits in: "core.options" for [core.options], "person#0", "person#1"... for the
// successive [[person]] tables, and "" before any table. A dotted key stays as written ("outfit.pants").
struct TomlEntry {
    std::string table;
    std::string key;
    std::string value;
    bool quoted = false;
};

// The small part of TOML the content file uses: tables, arrays of tables, `key = value` with a string, number or word on one line, and
// # comments. A key without a value is left out, so a file can be sketched before it is filled in. Nothing else is understood.
std::vector<TomlEntry> parse_toml(std::string_view text);

}
