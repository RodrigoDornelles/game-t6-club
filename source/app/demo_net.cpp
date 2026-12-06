#include "t6club/app/demo_net.hpp"

#include <algorithm>
#include <string_view>

namespace T6::app {

namespace {

constexpr float kListingTime = 0.8f;
constexpr float kGuestArrives = 1.5f;
constexpr float kGuestReady = 3.0f;
constexpr float kHostChanges = 3.5f;
constexpr float kHostStarts = 2.0f;

Name name_of(std::string_view text) {
    Name name{};
    std::copy_n(text.data(), std::min(text.size(), name.size() - 1), name.data());
    return name;
}

}

void DemoNet::update(float dt) {
    if (listing_ == Listing::Loading) {
        listing_age_ += dt;
        if (listing_age_ >= kListingTime) listing_ = Listing::Ready;
    }
    if (!room_.open) return;
    clock_ += dt;
    if (room_.host) {
        if (clock_ >= kGuestArrives && !room_.seats[1].present) room_.seats[1] = {name_of("Ana"), true, false, game::appearance_for(game::Body::Feminine)};
        if (clock_ >= kGuestReady && room_.seats[1].present) room_.seats[1].ready = true;
        return;
    }
    if (clock_ >= kHostChanges && room_.config.style != settings::MatchStyle::Realtime) {
        room_.config = {settings::MatchStyle::Realtime, settings::BestOf::Three};
    }
    if (guest_ready_ && clock_ >= kHostChanges + kHostStarts) starting_ = true;
}

void DemoNet::refresh() {
    if (!demo_) return;
    rooms_ = {RoomEntry{name_of("Rafa"), name_of("WEB"), 1, 2, Block::Open}, RoomEntry{name_of("Lia"), name_of("SAO PAULO"), 2, 2, Block::Full}, RoomEntry{name_of("Gui"), name_of("WEB"), 1, 2, Block::Password}};
    listing_ = Listing::Loading;
    listing_age_ = 0.0f;
}

void DemoNet::host(const RoomConfig& config, const game::Appearance& look, unsigned) {
    room_ = {};
    room_.open = true;
    room_.host = true;
    room_.config = config;
    room_.seats[0] = {name_of("You"), true, true, look};
    clock_ = 0.0f;
    starting_ = false;
}

void DemoNet::join(std::size_t room, const game::Appearance& look) {
    if (room >= rooms_.size() || rooms_[room].block != Block::Open) return;
    room_ = {};
    room_.open = true;
    room_.host = false;
    room_.config = {settings::MatchStyle::Hardcore, settings::BestOf::Five};
    room_.seats[0] = {rooms_[room].host, true, true, game::appearance_for(game::Body::Masculine)};
    room_.seats[1] = {name_of("You"), true, false, look};
    clock_ = 0.0f;
    starting_ = false;
    guest_ready_ = false;
}

void DemoNet::leave() {
    room_ = {};
    starting_ = false;
    guest_ready_ = false;
}

void DemoNet::configure(const RoomConfig& config) {
    if (room_.open && room_.host) room_.config = config;
}

void DemoNet::ready(bool on) {
    if (!room_.open || room_.host) return;
    guest_ready_ = on;
    room_.seats[1].ready = on;
}

bool DemoNet::started() {
    const bool now = starting_;
    starting_ = false;
    return now;
}

}
