#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "libretro.h"
#include "t6club/app/net.hpp"

namespace T6::libretro {

using Environment = bool (*)(unsigned, void*);

// A Net over a frontend that has rooms (dopo's netplay calls, dopo/netplay.h): the lobby's list, hosting and joining go through the
// environment, and what the two sides tell each other goes through the core's netpacket interface: who is there and how they look, the
// options, ready and start, then the match as swing, hit and point reports.
//
// Everything on the wire is integers, little-endian and in fixed point (millimetres, milliseconds, a byte for a share), so no float of
// one machine's format ever has to be read by another's.
class RoomsNet final : public app::Net {
public:
    // True when the frontend answers the lobby call at all.
    static bool offered(Environment environment);
    // Gives the frontend the netpacket callbacks; call it from retro_set_environment.
    static void register_packets(Environment environment);

    // `stock` is a frontend without rooms of its own to offer (RetroArch): its Netplay menu makes the session and the game takes it over.
    RoomsNet(Environment environment, std::string core_name, std::string core_version, bool stock = false);
    ~RoomsNet() override;
    RoomsNet(const RoomsNet&) = delete;
    RoomsNet& operator=(const RoomsNet&) = delete;

    app::Link link() const override { return stock_ ? app::Link::Stock : app::Link::Rooms; }
    void update(float dt) override;
    void refresh() override;
    app::Listing listing() const override { return listing_; }
    std::span<const app::RoomEntry> rooms() const override { return entries_; }
    unsigned relays() const override;
    void host(const app::RoomConfig& config, const game::Appearance& look, unsigned relay) override;
    void join(std::size_t room, const game::Appearance& look) override;
    void leave() override;
    void adopt(const app::RoomConfig& config, const game::Appearance& look) override;
    const app::RoomView& room() const override { return room_; }
    void configure(const app::RoomConfig& config) override;
    void ready(bool on) override;
    bool can_start() const override { return room_.open && room_.host && linked_ && !playing_ && room_.seats[1].present && room_.seats[1].ready; }
    void start() override;
    bool started() override;
    bool playing() const override { return playing_; }
    void send(const game::SwingReport& report) override;
    void send(const game::HitReport& report) override;
    void send_point(bool defender_won) override;
    std::span<const Incoming> take_incoming() override;
    float latency() const override { return latency_; }
    bool lost() const override { return lost_; }
    bool failed() const override { return failed_; }
    void finish() override;

    // The netpacket callbacks, called through the plain functions the frontend holds.
    void on_start(std::uint16_t client, void (*send)(int, const void*, std::size_t, std::uint16_t), void (*poll)());
    void on_stop();
    bool on_connected(std::uint16_t client);
    void on_disconnected(std::uint16_t client);
    void on_receive(const std::uint8_t* data, std::size_t size, std::uint16_t client);

private:
    struct Address {
        std::string host;
        unsigned port = 0;
        std::string session;
    };

    static constexpr float kConnectTimeout = 15.0f;
    static constexpr float kGuestConfirmTimeout = 10.0f;
    static constexpr float kSilenceTimeout = 8.0f;
    static constexpr float kPingEvery = 0.5f;

    void transmit(const std::uint8_t* data, std::size_t size);
    void send_roster();
    void send_config();
    void begin();
    void close();

    Environment environment_;
    std::string core_name_;
    std::string core_version_;
    void note(const std::string& text) const;

    retro_log_printf_t log_ = nullptr;
    bool stock_ = false;
    bool greet_ = false;
    std::string own_name_;
    game::Appearance own_look_{};

    app::Listing listing_ = app::Listing::Idle;
    std::vector<app::RoomEntry> entries_;
    std::vector<Address> addresses_;

    app::RoomView room_;
    bool linked_ = false;
    std::uint16_t guest_id_ = 0;
    // The frontend let the guest in (`connected`); a hello comes first or after it, depending on the frontend's pace.
    bool guest_confirmed_ = false;
    float guest_unconfirmed_ = 0.0f;
    // The roster and the options wait for the frontend to let the guest in: anything sent before that is dropped.
    bool greet_guest_ = false;
    void (*send_)(int, const void*, std::size_t, std::uint16_t) = nullptr;
    void (*poll_)() = nullptr;
    float connect_age_ = 0.0f;

    bool starting_ = false;
    bool playing_ = false;
    bool lost_ = false;
    bool failed_ = false;
    std::vector<Incoming> incoming_;
    std::vector<Incoming> handed_;
    float clock_ = 0.0f;
    float since_ping_ = 0.0f;
    float silence_ = 0.0f;
    float latency_ = 0.0f;
};

}
