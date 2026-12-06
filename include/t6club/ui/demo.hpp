#pragma once

#include "t6club/ui/draw_list.hpp"

namespace T6::ui {

// A main-menu composition that uses every widget and depends only on `time` (focus walks the items, tabs switch, a toast comes and
// goes), so a frontend or an offline harness can show it with no input. Also a worked example of how a screen is written.
void demo_screen(DrawList& list, float time);

// What a match shows: the score pill and, now and then, a toast. Everything else is the 3D scene.
void demo_hud(DrawList& list, float time);

}
