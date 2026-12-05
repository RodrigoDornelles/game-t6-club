#pragma once

namespace pingping::base {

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

}
