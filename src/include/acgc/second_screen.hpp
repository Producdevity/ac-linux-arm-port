#pragma once

namespace acgc::second_screen {

// Whether this device looks like it has a second internal panel, as sbc-port-overlay detects it.
// The overlay makes the final decision when the screen opens.
bool detected();
// The overlay option's handler: opens (1) or closes (0) the town map. The overlay calls it on its
// GL thread when the option registers, which is where the screen must be opened.
int set_enabled(int value, void* user);
// Main thread, once per frame: hands the town map's state to the screen when it changed.
void update();

} // namespace acgc::second_screen
