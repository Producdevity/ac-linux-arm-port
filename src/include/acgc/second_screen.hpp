#pragma once

namespace acgc::second_screen {

bool detected();
// The overlay option's handler. The overlay calls it on its GL thread when the option registers,
// which is where the screen must be opened.
int set_enabled(int value, void* user);
// Main thread, once per frame.
void update();

} // namespace acgc::second_screen
