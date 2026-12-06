#pragma once

namespace T6::base {

// Where a mouse or a finger points, over the whole framebuffer: x and y from 0 (left, top) to 1 (right, bottom). `relative` is a mouse
// the frontend only reports the motion of: x and y are that motion added up, so they say where it moved, not where the cursor is (good
// enough for gestures that measure distances, wrong to hover or click on).
struct Pointer {
    float x = 0.0f;
    float y = 0.0f;
    bool present = false;
    bool down = false;
    bool relative = false;
    // Notches the mouse wheel turned this frame, positive towards the user (scrolling down).
    int wheel = 0;
};

// A finger lifted from a touch screen is not a mouse button released: some frontends (RetroArch on the web) answer the frame after the
// last touch with the mouse, which never moved, so the pointer jumps to the middle of the screen with its button up. A release that is
// read there is no click on what was touched, and the middle of the screen lights up as if hovered.
//
// This puts the release where the finger was and then hides the pointer for as long as the frontend keeps reporting the place it jumped
// to, so a touch ends as a tap and leaves nothing hovered. A mouse never jumps, so it passes untouched.
class PointerSettler {
public:
    Pointer settle(Pointer now) {
        if (now.down) {
            held_ = now;
            holding_ = true;
            parked_ = false;
            return now;
        }
        if (holding_) {
            holding_ = false;
            if (far(now, held_)) {
                parked_ = true;
                parked_at_ = now;
                now.x = held_.x;
                now.y = held_.y;
                now.present = true;
            }
            return now;
        }
        if (parked_) {
            if (!far(now, parked_at_)) {
                now.present = false;
                return now;
            }
            parked_ = false;
        }
        return now;
    }

private:
    static constexpr float kJump = 0.1f;

    static bool far(const Pointer& a, const Pointer& b) {
        const float dx = a.x - b.x;
        const float dy = a.y - b.y;
        return dx * dx + dy * dy > kJump * kJump;
    }

    Pointer held_;
    Pointer parked_at_;
    bool holding_ = false;
    bool parked_ = false;
};

}
