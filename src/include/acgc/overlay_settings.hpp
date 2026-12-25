#pragma once

namespace acgc {

// Main thread, after the settings are loaded and before the first frame; the overlay refuses later
// options.
void register_overlay_settings();
// Main thread, once per frame: applies values the menu changed.
void apply_overlay_settings();
enum FrameRateSetting { kFrameRateAuto = 0, kFrameRate60 = 1, kFrameRate30 = 2 };
// Any thread.
int frame_rate_setting();

} // namespace acgc
