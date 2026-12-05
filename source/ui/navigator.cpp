#include "ui/navigator.hpp"

#include <limits>

namespace pingping::ui {

namespace {

constexpr std::array<Dir, 4> kArrows{Dir::Up, Dir::Down, Dir::Left, Dir::Right};
constexpr std::array<Vec2, 5> kAxis{{{0.0f, 0.0f}, {0.0f, -1.0f}, {0.0f, 1.0f}, {-1.0f, 0.0f}, {1.0f, 0.0f}}};

// Distance between two intervals, 0 when they overlap.
float interval_gap(float a0, float a1, float b0, float b1) { return std::max({0.0f, b0 - a1, a0 - b1}); }

}

NavInput Navigator::update(const Nav& held, float dt) {
    const std::array<bool, 4> arrows{held.up, held.down, held.left, held.right};
    const std::array<bool, 4> buttons{held.ok, held.back, held.previous, held.next};
    if (latched_) {
        const bool any = held.up || held.down || held.left || held.right || held.ok || held.back || held.previous || held.next;
        if (any) return {};
        latched_ = false;
    }

    NavInput input;
    for (std::size_t i = 0; i < arrows.size(); ++i) {
        if (!arrows[i]) {
            held_for_[i] = -1.0f;
            continue;
        }
        bool fire = false;
        if (held_for_[i] < 0.0f) {
            held_for_[i] = 0.0f;
            next_fire_[i] = kRepeatDelay;
            fire = true;
        } else {
            held_for_[i] += dt;
            if (held_for_[i] >= next_fire_[i]) {
                next_fire_[i] += kRepeatInterval;
                fire = true;
            }
        }
        if (fire && input.move == Dir::None) input.move = kArrows[i];
    }

    const std::array<bool*, 4> pressed{&input.ok, &input.back, &input.previous, &input.next};
    for (std::size_t i = 0; i < buttons.size(); ++i) {
        *pressed[i] = buttons[i] && !buttons_[i];
        buttons_[i] = buttons[i];
    }
    return input;
}

int nearest_in_direction(std::span<const Rect> items, int from, Dir dir) {
    if (dir == Dir::None || from < 0 || static_cast<std::size_t>(from) >= items.size()) return -1;
    const Vec2 axis = kAxis[static_cast<std::size_t>(dir)];
    const bool vertical = axis.x == 0.0f;
    const Rect& origin = items[static_cast<std::size_t>(from)];
    const float lead = axis.dot(origin.center()) + 0.5f * (vertical ? origin.h : origin.w);

    int best = -1;
    float best_score = std::numeric_limits<float>::max();
    for (std::size_t i = 0; i < items.size(); ++i) {
        if (static_cast<int>(i) == from) continue;
        const Rect& item = items[i];
        if (axis.dot(item.center() - origin.center()) <= 0.5f) continue;
        const float trail = axis.dot(item.center()) - 0.5f * (vertical ? item.h : item.w);
        const float along = std::max(0.0f, trail - lead);
        const float across = vertical ? interval_gap(origin.x, origin.right(), item.x, item.right()) : interval_gap(origin.y, origin.bottom(), item.y, item.bottom());
        const float centre_offset = std::abs(vertical ? item.center().x - origin.center().x : item.center().y - origin.center().y);
        // Overlap on the cross axis matters most, then distance; the centre offset only breaks ties between overlapping items.
        const float score = across * 4.0f + along + centre_offset * 0.1f;
        if (score < best_score) {
            best_score = score;
            best = static_cast<int>(i);
        }
    }
    return best;
}

bool Focus::move(std::span<const Rect> items, Dir dir) {
    const int next = nearest_in_direction(items, current_, dir);
    if (next < 0) return false;
    current_ = next;
    return true;
}

void Focus::update(std::size_t count, float dt, float duration) {
    for (std::size_t i = 0; i < std::min(count, progress_.size()); ++i) {
        progress_[i] = approach(progress_[i], static_cast<int>(i) == current_ ? 1.0f : 0.0f, dt, duration);
    }
}

float Focus::emphasis(int index) const {
    if (index < 0 || static_cast<std::size_t>(index) >= progress_.size()) return 0.0f;
    return smooth(progress_[static_cast<std::size_t>(index)]);
}

}
