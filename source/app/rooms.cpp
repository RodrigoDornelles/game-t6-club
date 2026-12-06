#include <algorithm>
#include <array>
#include <string>
#include <string_view>

#include "t6club/app/layout.hpp"
#include "t6club/app/match_rules.hpp"
#include "t6club/app/screens.hpp"
#include "t6club/i18n/catalog.hpp"

namespace T6::app {

namespace {

using ui::Rect;

constexpr float kWindowWidth = 620.0f;
constexpr float kGap = 14.0f;
constexpr float kHeader = 76.0f;
constexpr float kNoteHeight = 70.0f;
constexpr float kRowGap = 8.0f;
constexpr float kRefreshWidth = 130.0f;
constexpr float kRefreshHeight = 40.0f;
constexpr std::size_t kVisibleRooms = 6;
constexpr std::string_view kCouldNotJoin = "Could not join the room";
constexpr std::string_view kStockMessage = "Host or join a match from the Netplay menu of RetroArch.";
constexpr std::string_view kStockNote = "Matches over the network are made outside the game.";

Rect window_of(const ui::DrawList& list, float content) {
    const Rect area = window_area(list);
    const float width = std::min(kWindowWidth, area.w);
    const float height = std::min(area.h, 2.0f * list.theme().padding + kHeader + content);
    return {area.center().x - width * 0.5f, area.center().y - height * 0.5f, width, height};
}

std::string_view view_of(const Name& name) { return {name.data()}; }

RoomConfig config_of(const settings::Settings& settings) { return {settings.match_style, settings.best_of}; }

}

enum MultiplayerItem : int { kCreate, kFind, kMultiplayerItems };

void run_multiplayer(App& app, const ui::NavInput& in, ui::DrawList& list) {
    const ui::Theme& theme = list.theme();
    const bool stock = app.net->link() == Link::Stock;
    if (in.back || (stock && in.ok)) {
        pop(app);
        return;
    }
    if (stock && app.net->room().open) {
        app.net->adopt(config_of(app.session.settings), app.game.appearance(game::Side::Home));
        push(app, Screen::Room);
        return;
    }

    const float content = stock ? kNoteHeight + 40.0f : 2.0f * ui::kButtonHeight + kGap;
    const Rect window = window_of(list, content);
    list.scrim(theme.veil.faded(0.8f));
    const Rect area = ui::draw(list, ui::Panel{"Multiplayer", stock ? kStockNote : "Make a room or join one."}, window);

    if (stock) {
        list.paragraph({area.x, area.y + 8.0f, area.w, kNoteHeight}, ui::TextStyle::Body, kStockMessage, theme.ink);
        constexpr std::array<ui::Hint, 2> hints{{kSelectHint, kBackHint}};
        if (hint_bar(list, hints, in.pointer, window.x) == kBackHint.key) pop(app);
        return;
    }

    const std::array<Rect, kMultiplayerItems> items{Rect{area.x, area.y, area.w, ui::kButtonHeight}, Rect{area.x, area.y + ui::kButtonHeight + kGap, area.w, ui::kButtonHeight}};
    const int chosen = navigate(app, items, in.move, in);
    if (chosen == kCreate) {
        push(app, Screen::Create);
        return;
    }
    if (chosen == kFind) {
        push(app, Screen::Browse);
        return;
    }
    ui::draw(list, ui::Button{"Create room", true}, items[kCreate], app.focus.emphasis(kCreate));
    ui::draw(list, ui::Button{"Find room"}, items[kFind], app.focus.emphasis(kFind));
    constexpr std::array<ui::Hint, 3> hints{{kMoveHint, kSelectHint, kBackHint}};
    if (hint_bar(list, hints, in.pointer, window.x) == kBackHint.key) pop(app);
}

enum CreateItem : int { kServer, kGo, kCreateItems };

void enter_create(App& app) { app.focus.set(kGo); }

void run_create(App& app, const ui::NavInput& in, ui::DrawList& list) {
    const ui::Theme& theme = list.theme();
    if (in.back) {
        pop(app);
        return;
    }
    const float content = 2.0f * ui::kButtonHeight + kGap;
    const Rect window = window_of(list, content);
    list.scrim(theme.veil.faded(0.8f));
    const Rect area = ui::draw(list, ui::Panel{"Create room", "The server keeps the two of you in touch."}, window);

    const unsigned relays = app.net->relays();
    const bool choosable = relays > 1;
    const std::string_view server = !choosable ? "WEB" : app.relay == 0 ? i18n::tr(kRelayNames[0]) : kRelayNames[app.relay];
    const ui::Choice server_row{"Server", server, "", choosable};
    const std::array<Rect, kCreateItems> items{Rect{area.x, area.y, area.w, ui::kButtonHeight}, Rect{area.x, area.y + ui::kButtonHeight + kGap, area.w, ui::kButtonHeight}};

    int step = choosable && app.focus.current() == kServer ? in.horizontal() : 0;
    if (choosable && in.pointer.tapped() && ui::hit(items, in.pointer.at) == kServer) {
        const ui::ChoiceButtons buttons = ui::choice_buttons(list, server_row, items[kServer]);
        if (buttons.previous.contains(in.pointer.at)) step = -1;
        else if (buttons.next.contains(in.pointer.at)) step = 1;
        if (step != 0) app.focus.set(kServer);
    }
    const int chosen = navigate(app, items, step != 0 ? ui::Dir::None : in.move, in, choosable ? ui::kEveryItem : ui::without(ui::kEveryItem, kServer));
    if (chosen == kServer && step == 0) step = 1;
    if (step != 0) app.relay = (app.relay + (step > 0 ? 1 : relays - 1)) % relays;
    if (chosen == kGo) {
        app.net->host(config_of(app.session.settings), app.game.appearance(game::Side::Home), choosable ? app.relay : 0);
        pop(app);
        push(app, Screen::Room);
        return;
    }

    ui::draw(list, server_row, items[kServer], choosable ? app.focus.emphasis(kServer) : 0.0f);
    ui::draw(list, ui::Button{"Create room", true}, items[kGo], app.focus.emphasis(kGo));
    const std::array<ui::Hint, 3> hints{{kMoveHint, choosable ? ui::Hint{"← →", "Change"} : kSelectHint, kBackHint}};
    if (hint_bar(list, hints, in.pointer, window.x) == kBackHint.key) pop(app);
}

void enter_browse(App& app) { app.net->refresh(); }

void run_browse(App& app, const ui::NavInput& in, ui::DrawList& list) {
    const ui::Theme& theme = list.theme();
    if (in.back) {
        pop(app);
        return;
    }
    const std::span<const RoomEntry> rooms = app.net->rooms();
    const std::size_t shown = std::min(rooms.size(), kVisibleRooms);
    const Listing listing = app.net->listing();
    const float rows = static_cast<float>(std::max<std::size_t>(shown, 1)) * (ui::kTableRowHeight + kRowGap);
    const Rect window = window_of(list, kRefreshHeight + kGap + rows);
    list.scrim(theme.veil.faded(0.8f));
    const Rect area = ui::draw(list, ui::Panel{"Find a room", "Pick one to join."}, window);

    std::array<Rect, kVisibleRooms + 1> items;
    items[0] = {area.right() - kRefreshWidth, area.y, kRefreshWidth, kRefreshHeight};
    const float rows_top = area.y + kRefreshHeight + kGap;
    for (std::size_t i = 0; i < shown; ++i) items[i + 1] = {area.x, rows_top + (ui::kTableRowHeight + kRowGap) * static_cast<float>(i), area.w, ui::kTableRowHeight};

    ui::ItemMask enabled = ui::kEveryItem;
    for (std::size_t i = 0; i < shown; ++i) {
        if (listing != Listing::Ready || rooms[i].block != Block::Open) enabled = ui::without(enabled, static_cast<int>(i) + 1);
    }
    const int chosen = navigate(app, std::span<const Rect>{items.data(), shown + 1}, in.move, in, enabled);
    bool refresh = chosen == 0;
    if (chosen > 0) {
        app.net->join(static_cast<std::size_t>(chosen - 1), app.game.appearance(game::Side::Home));
        if (app.net->room().open) {
            pop(app);
            push(app, Screen::Room);
            return;
        }
        refresh = true;
    }
    if (refresh) app.net->refresh();

    ui::draw(list, ui::Button{"Refresh"}, items[0], app.focus.emphasis(0));
    static constexpr std::array<std::string_view, 5> kReasons{"", "Password", "Another version", "Another game", "Full"};
    std::array<std::string, kVisibleRooms> names;
    std::array<std::string, kVisibleRooms> counts;
    for (std::size_t i = 0; i < shown && listing == Listing::Ready; ++i) {
        const RoomEntry& room = rooms[i];
        names[i] = std::string{view_of(room.host)};
        if (room.block != Block::Open && room.block != Block::Full) names[i] += " · " + std::string{i18n::tr(kReasons[static_cast<std::size_t>(room.block)])};
        counts[i] = std::to_string(room.players) + "/" + std::to_string(room.limit);
        ui::draw(list, ui::Entry{names[i], view_of(room.server), counts[i], room.block != Block::Open}, items[i + 1], app.focus.emphasis(static_cast<int>(i) + 1));
    }
    const std::string_view note = listing == Listing::Loading && rooms.empty() ? "Loading…" : listing == Listing::Failed ? "Could not read the list" : listing == Listing::Ready && rooms.empty() ? "No rooms yet" : "";
    if (!note.empty()) list.text({area.x, rows_top + 28.0f}, ui::TextStyle::Body, note, theme.muted);
    constexpr std::array<ui::Hint, 3> hints{{kMoveHint, kSelectHint, kBackHint}};
    if (hint_bar(list, hints, in.pointer, window.x) == kBackHint.key) pop(app);
}

enum RoomItem : int { kRoomStyle, kRoomLength, kRoomStart, kRoomItems };

void enter_room(App& app) { app.focus.set(app.net->room().host ? kRoomStart : 0); }

void run_room(App& app, const ui::NavInput& in, ui::DrawList& list) {
    const ui::Theme& theme = list.theme();
    Net& net = *app.net;
    const RoomView& room = net.room();
    if (in.back || !room.open) {
        const bool failed = !room.open && net.failed();
        net.leave();
        pop(app);
        if (failed) show_notice(app, kCouldNotJoin);
        return;
    }
    if (net.started()) {
        const settings::Settings saved = app.session.settings;
        app.session.settings.match_style = room.config.style;
        app.session.settings.best_of = room.config.best_of;
        if (net.playing()) start_versus(app);
        else start_match(app, game::Lineup::one_vs_two());
        app.session.settings = saved;
        return;
    }

    const bool host = room.host;
    const std::size_t style = index_in(kStyleValues, room.config.style);
    const std::size_t length = index_in(kLengthValues, room.config.best_of);
    const std::array<ui::Choice, 2> choices{{{"Style", kStyles[style], kStyleCaptions[style], host}, {"Length", kLengths[length], kLengthCaptions[length], host}}};

    constexpr float kSeatRows = 2.0f * ui::kTableRowHeight;
    constexpr float kChoiceRow = 78.0f;
    const float content = kSeatRows + kGap + 2.0f * (kChoiceRow + kGap) + ui::kButtonHeight;
    const Rect window = window_of(list, content);
    list.scrim(theme.veil.faded(0.8f));
    const Rect area = ui::draw(list, ui::Panel{"Match room", host ? "You are the host." : "The host decides the match."}, window);

    std::array<std::string_view, 2> statuses;
    std::array<std::string_view, 2> names;
    for (std::size_t i = 0; i < 2; ++i) {
        const Seat& seat = room.seats[i];
        names[i] = seat.present ? view_of(seat.name) : room.connecting ? "Connecting…" : "Waiting for a player…";
        statuses[i] = !seat.present ? "" : i == 0 ? "Host" : seat.ready ? "Ready" : "Not ready";
    }
    const std::array<ui::KeyValue, 2> seats{{{names[0], statuses[0]}, {names[1], statuses[1]}}};
    ui::draw(list, ui::Table{seats, false}, {area.x, area.y, area.w, kSeatRows});

    const float rows_top = area.y + kSeatRows + kGap;
    std::array<Rect, kRoomItems> items;
    items[kRoomStyle] = {area.x, rows_top, area.w, kChoiceRow};
    items[kRoomLength] = {area.x, rows_top + kChoiceRow + kGap, area.w, kChoiceRow};
    items[kRoomStart] = {area.x, rows_top + 2.0f * (kChoiceRow + kGap), area.w, ui::kButtonHeight};

    const std::array<Rect, kRoomItems> guest_items{items[kRoomStart]};
    const std::span<const Rect> spots = host ? std::span<const Rect>{items} : std::span<const Rect>{guest_items.data(), 1};
    const ui::ItemMask enabled = host && !net.can_start() ? ui::without(ui::kEveryItem, kRoomStart) : ui::kEveryItem;

    const int focus = app.focus.current();
    int step = host && focus <= kRoomLength ? in.horizontal() : 0;
    const int tapped = host && in.pointer.tapped() ? ui::hit(spots, in.pointer.at) : -1;
    if (tapped >= 0 && tapped <= kRoomLength) {
        const ui::ChoiceButtons buttons = ui::choice_buttons(list, choices[static_cast<std::size_t>(tapped)], items[static_cast<std::size_t>(tapped)]);
        if (buttons.previous.contains(in.pointer.at)) step = -1;
        else if (buttons.next.contains(in.pointer.at)) step = 1;
        if (step != 0) app.focus.set(tapped);
    }
    const int chosen = navigate(app, spots, step != 0 ? ui::Dir::None : in.move, in, enabled);
    const int row = tapped >= 0 ? tapped : focus;
    if (host && chosen >= kRoomStyle && chosen <= kRoomLength && step == 0) step = 1;
    if (host && step != 0 && row <= kRoomLength) {
        RoomConfig config = room.config;
        if (row == kRoomStyle) step_through(kStyleValues, config.style, step);
        else step_through(kLengthValues, config.best_of, step);
        net.configure(config);
    }
    if (host && chosen == kRoomStart) {
        if (room.config.style == settings::MatchStyle::Turn) show_notice(app, kTurnSoon);
        else net.start();
    }
    if (!host && chosen == 0) net.ready(!room.seats[1].ready);

    for (std::size_t i = 0; i < choices.size(); ++i) ui::draw(list, choices[i], items[i], host ? app.focus.emphasis(static_cast<int>(i)) : 0.0f);
    const std::string_view label = host ? "Start" : room.seats[1].ready ? "I am not ready" : "I am ready";
    ui::draw(list, ui::Button{label, true, host && !net.can_start()}, items[kRoomStart], app.focus.emphasis(host ? kRoomStart : 0));

    const std::array<ui::Hint, 3> host_hints{{kMoveHint, {"← →", "Change"}, kBackHint}};
    const std::array<ui::Hint, 2> guest_hints{{kSelectHint, kBackHint}};
    const std::span<const ui::Hint> hints = host ? std::span<const ui::Hint>{host_hints} : std::span<const ui::Hint>{guest_hints};
    if (hint_bar(list, hints, in.pointer, window.x) == kBackHint.key) {
        net.leave();
        pop(app);
        return;
    }
    draw_notice(app, list);
}

}
