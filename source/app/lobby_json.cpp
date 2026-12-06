#include "t6club/app/lobby_json.hpp"

#include <array>
#include <cctype>
#include <charconv>
#include <optional>
#include <utility>

namespace T6::app {

namespace {

// Reads the lobby's JSON by hand: it is a flat list of flat objects, and a parser for all of JSON would be most of what is here.
class Reader {
public:
    explicit Reader(std::string_view text) : text_{text} {}

    bool consume(char c) {
        skip();
        if (pos_ >= text_.size() || text_[pos_] != c) return false;
        ++pos_;
        return true;
    }

    bool peek(char c) {
        skip();
        return pos_ < text_.size() && text_[pos_] == c;
    }

    bool done() {
        skip();
        return pos_ >= text_.size();
    }

    std::optional<std::string> string() {
        if (!consume('"')) return std::nullopt;
        std::string out;
        while (pos_ < text_.size() && text_[pos_] != '"') {
            char c = text_[pos_++];
            if (c == '\\' && pos_ < text_.size()) {
                const char escaped = text_[pos_++];
                c = escaped == 'n' ? '\n' : escaped == 't' ? '\t' : escaped;
                if (escaped == 'u') {
                    pos_ = std::min(pos_ + 4, text_.size());
                    c = '?';
                }
            }
            out.push_back(c);
        }
        if (pos_ >= text_.size()) return std::nullopt;
        ++pos_;
        return out;
    }

    // A value that is not a string, up to the next comma or closing brace: numbers, true, false, null.
    std::optional<std::string_view> bare() {
        skip();
        const std::size_t start = pos_;
        while (pos_ < text_.size() && text_[pos_] != ',' && text_[pos_] != '}' && text_[pos_] != ']' && text_[pos_] != ' ' && text_[pos_] != '\n') ++pos_;
        if (pos_ == start) return std::nullopt;
        return text_.substr(start, pos_ - start);
    }

    // Steps over any value, nested ones included.
    bool skip_value() {
        skip();
        if (pos_ >= text_.size()) return false;
        if (text_[pos_] == '"') return string().has_value();
        if (text_[pos_] != '{' && text_[pos_] != '[') return bare().has_value();
        int depth = 0;
        while (pos_ < text_.size()) {
            const char c = text_[pos_];
            if (c == '"') {
                if (!string()) return false;
                continue;
            }
            ++pos_;
            depth += c == '{' || c == '[';
            depth -= c == '}' || c == ']';
            if (depth == 0) return true;
        }
        return false;
    }

private:
    void skip() {
        while (pos_ < text_.size() && (text_[pos_] == ' ' || text_[pos_] == '\n' || text_[pos_] == '\t' || text_[pos_] == '\r')) ++pos_;
    }

    std::string_view text_;
    std::size_t pos_ = 0;
};

unsigned number_of(std::string_view text) {
    unsigned value = 0;
    std::from_chars(text.data(), text.data() + text.size(), value);
    return value;
}

void assign(LobbyRoom& room, const std::string& key, const std::string& value) {
    if (key == "username") room.username = value;
    else if (key == "core_name") room.core_name = value;
    else if (key == "core_version") room.core_version = value;
    else if (key == "ip") room.host = value;
    else if (key == "country") room.country = value;
    else if (key == "host_method") room.host_method = number_of(value);
    else if (key == "mitm_ip") room.relay_host = value;
    else if (key == "mitm_port") room.relay_port = number_of(value);
    else if (key == "mitm_session") room.mitm_session = value;
    else if (key == "port") room.port = number_of(value);
    else if (key == "player_count") room.players = number_of(value);
    else if (key == "has_password") room.password = value == "true" || value == "1";
    else if (key == "connectable") room.connectable = value != "false" && value != "0";
}

bool read_fields(Reader& in, LobbyRoom& room) {
    if (!in.consume('{')) return false;
    while (!in.consume('}')) {
        const auto key = in.string();
        if (!key || !in.consume(':')) return false;
        if (in.peek('"')) {
            const auto value = in.string();
            if (!value) return false;
            assign(room, *key, *value);
        } else if (in.peek('{') || in.peek('[')) {
            if (!in.skip_value()) return false;
        } else {
            const auto value = in.bare();
            if (!value) return false;
            assign(room, *key, std::string{*value});
        }
        in.consume(',');
    }
    return true;
}

bool read_entry(Reader& in, LobbyRoom& room) {
    if (!in.consume('{')) return false;
    while (!in.consume('}')) {
        const auto key = in.string();
        if (!key || !in.consume(':')) return false;
        if (*key == "fields") {
            if (!read_fields(in, room)) return false;
        } else if (!in.skip_value()) {
            return false;
        }
        in.consume(',');
    }
    return true;
}

}

std::string server_of(const LobbyRoom& room) {
    const auto upper = [](std::string text) {
        for (char& c : text) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
        return text;
    };
    if (!room.relayed()) return room.country.empty() ? "WEB" : upper(room.country);
    constexpr std::array<std::pair<std::string_view, std::string_view>, 4> kRegions{{
        {"southamerica-east1.", "SAO PAULO"}, {"us-east1.", "NEW YORK"}, {"europe-west1.", "MADRID"}, {"asia-southeast1.", "SINGAPORE"}}};
    const std::string address = upper(room.relay_host);
    for (const auto& [prefix, name] : kRegions) {
        if (address.starts_with(upper(std::string{prefix}))) return std::string{name};
    }
    return upper(room.relay_host.substr(0, room.relay_host.find('.')));
}

std::vector<LobbyRoom> parse_lobby(std::string_view json) {
    std::vector<LobbyRoom> rooms;
    Reader in{json};
    if (!in.consume('[')) return rooms;
    while (!in.consume(']')) {
        LobbyRoom room;
        if (!read_entry(in, room)) return {};
        rooms.push_back(std::move(room));
        in.consume(',');
        if (in.done()) return {};
    }
    return rooms;
}

}
