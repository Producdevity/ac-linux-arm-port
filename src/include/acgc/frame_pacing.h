#pragma once

#ifdef __cplusplus
extern "C" {
#endif

// Main thread only.
void acgc_pacing_game_start(void);
void acgc_pacing_tick_begin(void);
// After game_main: nonzero when this tick's display lists are drawn and presented.
int acgc_pacing_draw_this_tick(void);
// Waits for the next 60 Hz slot.
void acgc_pacing_tick_end(void);
// This tick's display lists copy the EFB.
void acgc_pacing_request_draw(void);
// ac_aurora_end_frame: a frame was presented.
void acgc_pacing_frame_presented(void);

#ifdef __cplusplus
}

#include <string>

namespace acgc::pacing {

struct LogWindow {
    int ticks = 0;
    int presented = 0;
    double logic_ms = 0.0;  // Per tick: tick start to the end of game_main.
    double draw_ms = 0.0;   // Per drawn tick: emu64, decode and present.
    double decode_ms = 0.0; // Per drawn tick: Starlet decode.
    double max_tick_ms = 0.0;
    std::string mode;
};

// The figures since the previous call.
LogWindow take_log_window();

} // namespace acgc::pacing
#endif
