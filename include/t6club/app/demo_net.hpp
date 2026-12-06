#pragma once

#include <array>
#include <string_view>

#include "t6club/app/net.hpp"

namespace T6::app {

// A Net that goes nowhere: a few made-up rooms and a made-up other player who joins, changes the options and gets ready on a timer. It
// stands in for the real transport so the screens can be seen and tried; with a link of Stock or None it offers nothing.
class DemoNet final : public Net {
public:
    DemoNet(Link link, bool demo) : link_{link}, demo_{demo} {}

    Link link() const override { return link_; }
    void update(float dt) override;
    void refresh() override;
    Listing listing() const override { return listing_; }
    std::span<const RoomEntry> rooms() const override { return {rooms_.data(), demo_ ? rooms_.size() : 0}; }
    unsigned relays() const override { return static_cast<unsigned>(kRelayNames.size()); }
    void host(const RoomConfig& config, const game::Appearance& look, unsigned relay) override;
    void join(std::size_t room, const game::Appearance& look) override;
    void leave() override;
    const RoomView& room() const override { return room_; }
    void configure(const RoomConfig& config) override;
    void ready(bool on) override;
    bool can_start() const override { return room_.open && room_.seats[1].present && room_.seats[1].ready; }
    void start() override { starting_ = room_.open && room_.host && can_start(); }
    bool started() override;

private:
    Link link_;
    bool demo_;
    Listing listing_ = Listing::Idle;
    std::array<RoomEntry, 3> rooms_;
    RoomView room_;
    float clock_ = 0.0f;
    float listing_age_ = 0.0f;
    bool starting_ = false;
    bool guest_ready_ = false;
};

}
