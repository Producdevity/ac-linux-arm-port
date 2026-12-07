#pragma once

namespace acgc {

// Under the Starlet renderer: adds the "Game" page to the overlay menu. Main thread, once,
// after the settings are loaded and before the first frame; the overlay refuses later options.
void register_overlay_settings();
// Main thread, once per frame: applies values the menu changed.
void apply_overlay_settings();
enum FrameRateSetting { kFrameRateAuto = 0, kFrameRate60 = 1, kFrameRate30 = 2 };
// Any thread: the menu's Frame rate choice.
int frame_rate_setting();

} // namespace acgc
