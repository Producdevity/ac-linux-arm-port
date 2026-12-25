#pragma once

namespace acgc::second_screen {

// Whether this device looks like it has a second internal panel. The overlay decides when the
// screen opens.
bool detected();
// The overlay option's handler. The overlay calls it on its GL thread when the option registers,
// which is where the screen must be opened.
int set_enabled(int value, void* user);
// Main thread, once per frame.
void update();

} // namespace acgc::second_screen
