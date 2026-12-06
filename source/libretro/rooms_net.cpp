#include "t6club/libretro/rooms_net.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstring>

#include "dopo/netplay.h"
#include "libretro.h"
#include "t6club/app/lobby_json.hpp"
#include "t6club/game/proportions.hpp"

namespace T6::libretro {

namespace {

constexpr std::uint8_t kProtocol = 2;
constexpr std::size_t kNameBytes = 24;
constexpr std::size_t kLookBytes = 3 + 2 * game::kTraits.size();

enum Packet : std::uint8_t { kHello = 1, kRoster, kConfig, kReady, kStart, kSwing, kHit, kPoint, kPing, kPong };

RoomsNet* instance = nullptr;

class Writer {
public:
    explicit Writer(Packet type) { u8(type); }
    void u8(unsigned value) { bytes_[size_++] = static_cast<std::uint8_t>(value); }
    void u16(unsigned value) {
        u8(value & 0xFFu);
        u8((value >> 8) & 0xFFu);
    }
    void u32(std::uint32_t value) {
        u16(value & 0xFFFFu);
        u16(value >> 16);
    }
    void i16(int value) { u16(static_cast<unsigned>(std::clamp(value, -32767, 32767)) & 0xFFFFu); }
    // A length in metres as whole millimetres; a speed of spin in tenths of a radian a second.
    void milli(float value) { i16(static_cast<int>(std::lround(value * 1000.0f))); }
    void tenth(float value) { i16(static_cast<int>(std::lround(value * 10.0f))); }
    void share(float value) { u8(static_cast<unsigned>(std::lround(std::clamp(value, 0.0f, 1.0f) * 255.0f))); }
    void text(const app::Name& name) {
        for (std::size_t i = 0; i < kNameBytes; ++i) u8(i < name.size() ? static_cast<std::uint8_t>(name[i]) : 0);
    }
    void look(const game::Appearance& look) {
        u8(static_cast<unsigned>(look.skin));
        u8(look.skirt ? 1 : 0);
        u8(static_cast<unsigned>(look.number + 1));
        for (game::Trait trait : game::kTraits) milli(game::value_of(look.shape, trait));
    }
    const std::uint8_t* data() const { return bytes_.data(); }
    std::size_t size() const { return size_; }

private:
    std::array<std::uint8_t, 96> bytes_{};
    std::size_t size_ = 0;
};

class Reader {
public:
    Reader(const std::uint8_t* data, std::size_t size) : data_{data}, size_{size} {}
    bool has(std::size_t count) const { return pos_ + count <= size_; }
    unsigned u8() { return has(1) ? data_[pos_++] : 0u; }
    unsigned u16() {
        const unsigned low = u8();
        return low | (u8() << 8);
    }
    std::uint32_t u32() {
        const std::uint32_t low = u16();
        return low | (static_cast<std::uint32_t>(u16()) << 16);
    }
    int i16() { return static_cast<std::int16_t>(u16()); }
    float milli() { return static_cast<float>(i16()) / 1000.0f; }
    float tenth() { return static_cast<float>(i16()) / 10.0f; }
    float share() { return static_cast<float>(u8()) / 255.0f; }
    app::Name text() {
        app::Name name{};
        for (std::size_t i = 0; i < kNameBytes; ++i) {
            const char c = static_cast<char>(u8());
            if (i < name.size()) name[i] = c;
        }
        name.back() = '\0';
        return name;
    }
    game::Appearance look() {
        game::Appearance look = game::appearance_for(game::Body::Masculine);
        const unsigned skin = u8();
        look.skin = skin < game::kSkins.size() ? game::kSkins[skin] : look.skin;
        look.skirt = u8() != 0;
        look.number = std::clamp(static_cast<int>(u8()) - 1, game::kNoNumber, game::kMaxNumber);
        for (game::Trait trait : game::kTraits) game::value_of(look.shape, trait) = std::clamp(milli(), -game::kMenuTraitLimit, game::kMenuTraitLimit);
        return look;
    }

private:
    const std::uint8_t* data_;
    std::size_t size_;
    std::size_t pos_ = 0;
};

app::Name name_of(const std::string& text) {
    app::Name name{};
    std::copy_n(text.data(), std::min(text.size(), name.size() - 1), name.data());
    return name;
}

bool same_text(const std::string& a, const std::string& b) {
    return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(), [](char x, char y) { return std::tolower(static_cast<unsigned char>(x)) == std::tolower(static_cast<unsigned char>(y)); });
}

void packet_start(std::uint16_t client, retro_netpacket_send_t send, retro_netpacket_poll_receive_t poll) {
    if (instance) instance->on_start(client, send, poll);
}
void packet_receive(const void* data, size_t size, std::uint16_t client) {
    if (instance) instance->on_receive(static_cast<const std::uint8_t*>(data), size, client);
}
void packet_stop() {
    if (instance) instance->on_stop();
}
bool packet_connected(std::uint16_t client) { return instance ? instance->on_connected(client) : false; }
void packet_disconnected(std::uint16_t client) {
    if (instance) instance->on_disconnected(client);
}

}

bool RoomsNet::offered(Environment environment) { return environment(DOPO_ENVIRONMENT_NETPLAY_GET_LOBBY, nullptr); }

void RoomsNet::register_packets(Environment environment) {
    static const retro_netpacket_callback callbacks{packet_start, packet_receive, packet_stop, nullptr, packet_connected, packet_disconnected, "t6club-2"};
    environment(RETRO_ENVIRONMENT_SET_NETPACKET_INTERFACE, const_cast<retro_netpacket_callback*>(&callbacks));
}

RoomsNet::RoomsNet(Environment environment, std::string core_name, std::string core_version, bool stock)
    : environment_{environment}, core_name_{std::move(core_name)}, core_version_{std::move(core_version)}, stock_{stock} {
    const char* username = nullptr;
    if (environment_(RETRO_ENVIRONMENT_GET_USERNAME, &username) && username && *username) own_name_ = username;
    else own_name_ = "Player";
    retro_log_callback logging{};
    if (environment_(RETRO_ENVIRONMENT_GET_LOG_INTERFACE, &logging)) log_ = logging.log;
    instance = this;
}

void RoomsNet::note(const std::string& text) const {
    if (log_) log_(RETRO_LOG_INFO, "[t6club] net: %s\n", text.c_str());
}

RoomsNet::~RoomsNet() {
    close();
    if (instance == this) instance = nullptr;
}

void RoomsNet::transmit(const std::uint8_t* data, std::size_t size) {
    if (!send_ || !linked_) return;
    if (room_.host && !room_.seats[1].present) return;
    send_(RETRO_NETPACKET_RELIABLE | RETRO_NETPACKET_FLUSH_HINT, data, size, room_.host ? guest_id_ : RETRO_NETPACKET_BROADCAST);
}

void RoomsNet::send_roster() {
    Writer packet{kRoster};
    packet.text(room_.seats[0].name);
    packet.look(room_.seats[0].look);
    transmit(packet.data(), packet.size());
}

void RoomsNet::send_config() {
    Writer packet{kConfig};
    packet.u8(static_cast<unsigned>(room_.config.style));
    packet.u8(static_cast<unsigned>(room_.config.best_of));
    transmit(packet.data(), packet.size());
}

void RoomsNet::refresh() {
    dopo_netplay_lobby lobby{};
    lobby.refresh = true;
    listing_ = environment_(DOPO_ENVIRONMENT_NETPLAY_GET_LOBBY, &lobby) ? app::Listing::Loading : app::Listing::Failed;
}

void RoomsNet::update(float dt) {
    if (listing_ == app::Listing::Loading) {
        dopo_netplay_lobby lobby{};
        if (!environment_(DOPO_ENVIRONMENT_NETPLAY_GET_LOBBY, &lobby) || lobby.state == DOPO_NETPLAY_LOBBY_FAILED) {
            listing_ = app::Listing::Failed;
        } else if (lobby.state == DOPO_NETPLAY_LOBBY_READY) {
            entries_.clear();
            addresses_.clear();
            const std::string json = lobby.json ? std::string{lobby.json, lobby.size} : std::string{};
            for (const app::LobbyRoom& found : app::parse_lobby(json)) {
                if (!same_text(found.core_name, core_name_) || !found.connectable) continue;
                app::RoomEntry entry;
                entry.host = name_of(found.username.empty() ? "?" : found.username);
                entry.server = name_of(app::server_of(found));
                entry.players = std::clamp(found.players, 1u, 2u);
                entry.limit = 2;
                entry.block = found.password ? app::Block::Password : found.core_version != core_version_ ? app::Block::Version : found.players >= 2 ? app::Block::Full : app::Block::Open;
                entries_.push_back(entry);
                addresses_.push_back(found.relayed() ? Address{found.relay_host, found.relay_port, found.mitm_session} : Address{found.host, found.port, {}});
            }
            listing_ = app::Listing::Ready;
        }
    }

    if (room_.connecting) {
        connect_age_ += dt;
        if (connect_age_ >= kConnectTimeout) {
            note("join: no answer after " + std::to_string(static_cast<int>(kConnectTimeout)) + " s, giving up");
            leave();
            failed_ = true;
        }
    }
    if (linked_ && poll_) poll_();
    if (greet_guest_ && guest_confirmed_ && linked_ && room_.seats[1].present) {
        greet_guest_ = false;
        send_roster();
        send_config();
    }
    if (room_.host && room_.seats[1].present && !guest_confirmed_ && !playing_) {
        guest_unconfirmed_ += dt;
        if (guest_unconfirmed_ >= kGuestConfirmTimeout) {
            note("guest: said hello but the frontend never let them in, freeing the seat");
            room_.seats[1] = {};
        }
    }

    clock_ += dt;
    if (linked_ && playing_) {
        since_ping_ += dt;
        silence_ += dt;
        if (since_ping_ >= kPingEvery) {
            since_ping_ = 0.0f;
            Writer ping{kPing};
            ping.u32(static_cast<std::uint32_t>(clock_ * 1000.0f));
            transmit(ping.data(), ping.size());
        }
        if (silence_ >= kSilenceTimeout) {
            lost_ = true;
            playing_ = false;
        }
    }
}

unsigned RoomsNet::relays() const {
#ifdef __EMSCRIPTEN__
    return 0;
#else
    return static_cast<unsigned>(app::kRelayNames.size());
#endif
}

void RoomsNet::host(const app::RoomConfig& config, const game::Appearance& look, unsigned relay) {
    close();
    own_look_ = look;
    dopo_netplay_room request{};
    request.game_name = core_name_.c_str();
    request.port = 0;
    request.listed = true;
    constexpr std::array<const char*, 5> kHandles{nullptr, "saopaulo", "nyc", "madrid", "singapore"};
    request.relay = relay < relays() ? kHandles[relay] : nullptr;
    request.max_players = 2;
    const bool posted = environment_(DOPO_ENVIRONMENT_NETPLAY_POST_LOBBY, &request);
    note(std::string{"host: room posted "} + (posted ? "ok" : "refused") + ", relay " + (request.relay ? request.relay : "none"));
    if (!posted) return;
    room_ = {};
    room_.open = true;
    room_.host = true;
    room_.config = config;
    room_.seats[0] = {name_of(own_name_), true, true, look};
}

void RoomsNet::join(std::size_t room, const game::Appearance& look) {
    if (room >= addresses_.size() || entries_[room].block != app::Block::Open) {
        note("join: the room " + std::to_string(room) + " is gone or not open (" + std::to_string(addresses_.size()) + " known)");
        return;
    }
    failed_ = false;
    close();
    own_look_ = look;
    const Address& address = addresses_[room];
    dopo_netplay_join request{};
    request.host = address.host.c_str();
    request.port = static_cast<std::uint16_t>(address.port);
    request.mitm_session = address.session.c_str();
    const bool asked = environment_(DOPO_ENVIRONMENT_NETPLAY_CONNECT, &request);
    note("join: dialing " + address.host + ":" + std::to_string(address.port) + (address.session.empty() ? "" : " through relay session " + address.session) + (asked ? "" : ", refused by the frontend"));
    if (!asked) return;
    room_ = {};
    room_.open = true;
    room_.connecting = true;
    room_.seats[1] = {name_of(own_name_), true, false, look};
    connect_age_ = 0.0f;
}

void RoomsNet::close() {
    const bool was_open = room_.open;
    room_ = {};
    guest_confirmed_ = false;
    greet_guest_ = false;
    playing_ = false;
    starting_ = false;
    linked_ = false;
    send_ = nullptr;
    poll_ = nullptr;
    incoming_.clear();
    if (was_open) environment_(DOPO_ENVIRONMENT_NETPLAY_DISCONNECT, nullptr);
}

void RoomsNet::leave() { close(); }

void RoomsNet::adopt(const app::RoomConfig& config, const game::Appearance& look) {
    if (!room_.open) return;
    own_look_ = look;
    room_.seats[room_.host ? 0 : 1].look = look;
    if (room_.host) {
        room_.config = config;
    } else if (greet_) {
        greet_ = false;
        Writer hello{kHello};
        hello.u8(kProtocol);
        hello.text(room_.seats[1].name);
        hello.look(own_look_);
        transmit(hello.data(), hello.size());
    }
}

void RoomsNet::configure(const app::RoomConfig& config) {
    if (!room_.open || !room_.host) return;
    room_.config = config;
    send_config();
}

void RoomsNet::ready(bool on) {
    if (!room_.open || room_.host) return;
    room_.seats[1].ready = on;
    Writer packet{kReady};
    packet.u8(on ? 1 : 0);
    transmit(packet.data(), packet.size());
}

void RoomsNet::begin() {
    playing_ = true;
    starting_ = true;
    lost_ = false;
    silence_ = 0.0f;
    since_ping_ = 0.0f;
    incoming_.clear();
}

void RoomsNet::start() {
    if (!can_start()) return;
    Writer packet{kStart};
    transmit(packet.data(), packet.size());
    begin();
}

bool RoomsNet::started() {
    const bool now = starting_;
    starting_ = false;
    return now;
}

void RoomsNet::send(const game::SwingReport& report) {
    if (!playing_) return;
    Writer packet{kSwing};
    packet.u8(report.move);
    packet.u16(static_cast<unsigned>(std::lround(std::clamp(report.duration, 0.0f, 60.0f) * 1000.0f)));
    packet.share(report.charge);
    transmit(packet.data(), packet.size());
}

void RoomsNet::send(const game::HitReport& report) {
    if (!playing_) return;
    Writer packet{kHit};
    packet.u8(report.move);
    packet.u8(static_cast<unsigned>(report.quality));
    packet.share(report.charge);
    packet.milli(report.origin.x);
    packet.milli(report.origin.y);
    packet.milli(report.origin.z);
    packet.milli(report.landing_x);
    packet.milli(report.landing_z);
    packet.u16(static_cast<unsigned>(std::lround(std::clamp(report.flight, 0.0f, 60.0f) * 1000.0f)));
    packet.tenth(report.spin.x);
    packet.tenth(report.spin.y);
    packet.tenth(report.spin.z);
    packet.u8(report.sink ? 1 : 0);
    transmit(packet.data(), packet.size());
}

void RoomsNet::send_point(bool defender_won) {
    if (!playing_) return;
    Writer packet{kPoint};
    packet.u8(defender_won ? 1 : 0);
    transmit(packet.data(), packet.size());
}

std::span<const RoomsNet::Incoming> RoomsNet::take_incoming() {
    handed_.swap(incoming_);
    incoming_.clear();
    return handed_;
}

void RoomsNet::finish() {
    playing_ = false;
    starting_ = false;
    incoming_.clear();
    room_.seats[1].ready = false;
}

void RoomsNet::on_start(std::uint16_t client, void (*send_fn)(int, const void*, std::size_t, std::uint16_t), void (*poll_fn)()) {
    send_ = send_fn;
    poll_ = poll_fn;
    linked_ = true;
    note("start: client " + std::to_string(client) + (room_.open ? (room_.host ? ", hosting" : room_.connecting ? ", joining" : ", room open") : ", no room"));
    if (stock_ && !room_.open) {
        room_ = {};
        room_.open = true;
        room_.host = client == 0;
        room_.seats[room_.host ? 0 : 1] = {name_of(own_name_), true, room_.host, own_look_};
        greet_ = !room_.host;
        if (room_.host) guest_id_ = 0;
        return;
    }
    if (room_.connecting && client != 0) {
        room_.connecting = false;
        Writer hello{kHello};
        hello.u8(kProtocol);
        hello.text(room_.seats[1].name);
        hello.look(own_look_);
        transmit(hello.data(), hello.size());
    }
}

void RoomsNet::on_stop() {
    note(std::string{"stop: "} + (room_.open ? (room_.host ? "hosting" : room_.connecting ? "still connecting" : "joined") : "no room") + (playing_ ? ", in a match" : ""));
    linked_ = false;
    send_ = nullptr;
    poll_ = nullptr;
    const bool was_playing = playing_;
    if (playing_) lost_ = true;
    playing_ = false;
    if (!room_.host) {
        failed_ = failed_ || (room_.open && !was_playing);
        room_ = {};
    }
    else if (room_.open) {
        guest_confirmed_ = false;
        room_.seats[1] = {};
    }
}

bool RoomsNet::on_connected(std::uint16_t client) {
    const bool taken = room_.seats[1].present && guest_id_ != client;
    if (!room_.open || !room_.host || taken) {
        note("connected: client " + std::to_string(client) + " refused (" + (!room_.open ? "no room" : !room_.host ? "not the host" : "seat taken") + ")");
        return false;
    }
    note("connected: client " + std::to_string(client) + " accepted");
    guest_id_ = client;
    guest_confirmed_ = true;
    greet_guest_ = room_.seats[1].present;
    return true;
}

void RoomsNet::on_disconnected(std::uint16_t client) {
    note("disconnected: client " + std::to_string(client));
    if (!room_.host || client != guest_id_) return;
    if (playing_) lost_ = true;
    playing_ = false;
    guest_confirmed_ = false;
    room_.seats[1] = {};
}

void RoomsNet::on_receive(const std::uint8_t* data, std::size_t size, std::uint16_t client) {
    if (size == 0 || !room_.open) return;
    silence_ = 0.0f;
    Reader in{data + 1, size - 1};
    switch (data[0]) {
        case kHello:
            note(std::string{"hello received, protocol "} + (in.has(1) ? std::to_string(data[1]) : "?") + ", ours " + std::to_string(kProtocol));
            if (room_.host && in.has(1 + kNameBytes + kLookBytes) && in.u8() == kProtocol && !(room_.seats[1].present && guest_id_ != client)) {
                guest_id_ = client;
                guest_unconfirmed_ = 0.0f;
                const app::Name name = in.text();
                room_.seats[1] = {name, true, false, in.look()};
                greet_guest_ = true;
            }
            break;
        case kRoster:
            if (!room_.host && in.has(kNameBytes + kLookBytes)) {
                const app::Name name = in.text();
                room_.seats[0] = {name, true, true, in.look()};
            }
            break;
        case kConfig:
            if (!room_.host && in.has(2)) {
                const unsigned style = in.u8();
                const unsigned best_of = in.u8();
                if (style <= static_cast<unsigned>(settings::MatchStyle::Hardcore) && best_of <= static_cast<unsigned>(settings::BestOf::Infinite)) {
                    room_.config = {static_cast<settings::MatchStyle>(style), static_cast<settings::BestOf>(best_of)};
                }
            }
            break;
        case kReady:
            if (room_.host && in.has(1) && room_.seats[1].present) room_.seats[1].ready = in.u8() != 0;
            break;
        case kStart:
            if (!room_.host && !playing_) begin();
            break;
        case kSwing:
            if (playing_ && in.has(4)) {
                Incoming event;
                event.kind = Incoming::Kind::Swing;
                event.swing.move = static_cast<std::uint8_t>(in.u8());
                event.swing.duration = static_cast<float>(in.u16()) / 1000.0f;
                event.swing.charge = in.share();
                incoming_.push_back(event);
            }
            break;
        case kHit:
            if (playing_ && in.has(22)) {
                Incoming event;
                event.kind = Incoming::Kind::Hit;
                game::HitReport& hit = event.hit;
                hit.move = static_cast<std::uint8_t>(in.u8());
                const unsigned quality = in.u8();
                hit.quality = quality >= static_cast<unsigned>(game::Contact::Perfect) && quality <= static_cast<unsigned>(game::Contact::Poor) ? static_cast<game::Contact>(quality) : game::Contact::Good;
                hit.charge = in.share();
                hit.origin = {in.milli(), in.milli(), in.milli()};
                hit.landing_x = in.milli();
                hit.landing_z = in.milli();
                hit.flight = static_cast<float>(in.u16()) / 1000.0f;
                hit.spin = {in.tenth(), in.tenth(), in.tenth()};
                hit.sink = in.u8() != 0;
                incoming_.push_back(event);
            }
            break;
        case kPoint:
            if (playing_ && in.has(1)) {
                Incoming event;
                event.kind = Incoming::Kind::Point;
                event.defender_won = in.u8() != 0;
                incoming_.push_back(event);
            }
            break;
        case kPing:
            if (in.has(4)) {
                Writer pong{kPong};
                pong.u32(in.u32());
                transmit(pong.data(), pong.size());
            }
            break;
        case kPong:
            if (in.has(4)) {
                const float round_trip = clock_ - static_cast<float>(in.u32()) / 1000.0f;
                if (round_trip >= 0.0f && round_trip < 5.0f) latency_ = latency_ == 0.0f ? round_trip * 0.5f : latency_ * 0.8f + round_trip * 0.1f;
            }
            break;
        default: break;
    }
}

}
