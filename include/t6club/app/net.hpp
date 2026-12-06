#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

#include "t6club/game/match.hpp"
#include "t6club/game/rally.hpp"
#include "t6club/settings/settings.hpp"

namespace T6::app {

// What the frontend lets the game do about a match over the network: None (nothing yet), Stock (RetroArch: matches are made in its own
// Netplay menu, so the game only says so) or Rooms (a frontend with rooms: the game creates and searches them itself).
enum class Link : std::uint8_t { None, Stock, Rooms };

enum class Listing : std::uint8_t { Idle, Loading, Ready, Failed };

// Why a listed room cannot be joined.
enum class Block : std::uint8_t { Open, Password, Version, Game, Full };

using Name = std::array<char, 24>;

inline constexpr std::array<std::string_view, 5> kRelayNames{"Off", "SAO PAULO", "NEW YORK", "MADRID", "SINGAPORE"};

struct RoomEntry {
    Name host{};
    // Where it is played from, in capitals: the relay's city (SAO PAULO), the host's country, or WEB for a room of the browser.
    Name server{};
    unsigned players = 1;
    unsigned limit = 2;
    Block block = Block::Open;
};

// Seat 0 is the host's, seat 1 the guest's.
struct Seat {
    Name name{};
    bool present = false;
    bool ready = false;
    // How the person looks, as they sent it: their skin, shape and shirt.
    game::Appearance look{};
};

// What the host decides for the match; the guest only sees it.
struct RoomConfig {
    settings::MatchStyle style = settings::MatchStyle::Realtime;
    settings::BestOf best_of = settings::BestOf::Three;
    bool operator==(const RoomConfig&) const = default;
};

struct RoomView {
    bool open = false;
    bool connecting = false;
    bool host = false;
    std::array<Seat, 2> seats;
    RoomConfig config;
};

// The network side of a match room, whoever carries it. The screens read it and ask; `update` runs once a frame.
class Net {
public:
    virtual ~Net() = default;
    virtual Link link() const = 0;
    virtual void update(float dt) = 0;

    virtual void refresh() = 0;
    virtual Listing listing() const = 0;
    virtual std::span<const RoomEntry> rooms() const = 0;

    // The relays a room can be hosted through, as kRelayNames lists them: the first is none, so a frontend that has no relays (the browser
    // meets its players over WebRTC) says 0 and hosts without one.
    virtual unsigned relays() const { return 0; }
    // `look` is how this player appears to the other one; `relay` an index of kRelayNames, below relays().
    virtual void host(const RoomConfig& config, const game::Appearance& look, unsigned relay) = 0;
    virtual void join(std::size_t room, const game::Appearance& look) = 0;
    virtual void leave() = 0;
    virtual const RoomView& room() const = 0;
    // A frontend that makes the sessions itself (RetroArch's Netplay menu) leaves the room open when it connects: the game takes it over
    // with how this player looks and the match they chose, and the room's screen goes on from there.
    virtual void adopt(const RoomConfig&, const game::Appearance&) {}

    // The host changes the options; a guest marks themselves ready or not.
    virtual void configure(const RoomConfig& config) = 0;
    virtual void ready(bool on) = 0;
    // True when the guest is there and ready, so the host may start.
    virtual bool can_start() const = 0;
    virtual void start() = 0;
    // True once, on the frame the match begins for everybody.
    virtual bool started() = 0;

    // The match: each side plays its own player on its own machine and the ball belongs to whoever is defending. What a side does goes
    // out as reports (see game::HitReport) and what the other side did comes back through take_incoming(), in order.
    struct Incoming {
        enum class Kind : std::uint8_t { Swing, Hit, Point };
        Kind kind = Kind::Swing;
        game::SwingReport swing;
        game::HitReport hit;
        bool defender_won = false;
    };
    virtual bool playing() const { return false; }
    virtual void send(const game::SwingReport&) {}
    virtual void send(const game::HitReport&) {}
    virtual void send_point(bool /*defender_won*/) {}
    virtual std::span<const Incoming> take_incoming() { return {}; }
    // Seconds a message takes to arrive, which a ball that was hit is flown on for.
    virtual float latency() const { return 0.0f; }
    // The other side stopped answering or left.
    virtual bool lost() const { return false; }
    // A room that was joined could not be reached, or closed before the match: true until the next join.
    virtual bool failed() const { return false; }
    // The match is over: back to the room, with everybody not ready.
    virtual void finish() {}
};

}
