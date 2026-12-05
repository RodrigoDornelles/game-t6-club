#pragma once

namespace pingping::game {

// A held key fires once when pressed, then again at a steady pace after a short wait.
class KeyRepeat {
public:
    bool fire(bool held, float dt) {
        if (!held) {
            down_ = false;
            return false;
        }
        if (!down_) {
            down_ = true;
            held_for_ = 0.0f;
            next_ = kDelay;
            return true;
        }
        held_for_ += dt;
        if (held_for_ < next_) return false;
        next_ += kInterval;
        return true;
    }

private:
    static constexpr float kDelay = 0.35f;
    static constexpr float kInterval = 0.06f;

    bool down_ = false;
    float held_for_ = 0.0f;
    float next_ = 0.0f;
};

}
