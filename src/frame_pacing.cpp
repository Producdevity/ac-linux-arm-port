#include "acgc/frame_pacing.h"

#include "acgc/overlay_settings.hpp"
#include "borealis/log.hpp"

#include <algorithm>
#include <chrono>
#include <cstdint>

extern "C" {
extern int g_pc_nes_active;
void ac_aurora_frame_limit(void);
}

#ifdef ACGC_STARLET
namespace aurora::starlet_backend {
std::uint64_t feed_microseconds();
}
#endif

namespace {

using Clock = std::chrono::steady_clock;

constexpr borealis::Log PacingLog{"acgc::pacing"};
constexpr double kTickMs = 1000.0 / 60.0;
constexpr double kWindowSeconds = 1.0;
constexpr double kSlowTicksPerSecond = 57.0;
constexpr int kSlowWindows = 2;
constexpr int kMinFitWindows = 5;
constexpr int kMaxFitWindows = 60;
// GL thread and GPU time is invisible at 30, so a failed return to 60 doubles the next wait.
constexpr double kProbationSeconds = 10.0;
constexpr double kSettledSeconds = 30.0;

double ms(Clock::duration d)
{
    return std::chrono::duration<double, std::milli>(d).count();
}

double seconds(Clock::duration d)
{
    return std::chrono::duration<double>(d).count();
}

std::uint64_t decode_us()
{
#ifdef ACGC_STARLET
    return aurora::starlet_backend::feed_microseconds();
#else
    return 0;
#endif
}

struct AutoWindow {
    Clock::time_point start{};
    int ticks = 0;
    int drawn = 0;
    double drawn_work_ms = 0.0;
};

struct LogSums {
    int ticks = 0, presented = 0, logic_ticks = 0, drawn = 0;
    double logic_ms = 0.0, draw_ms = 0.0, decode_ms = 0.0, max_tick_ms = 0.0;
};

struct State {
    bool started = false;
    Clock::time_point tick_start{}, logic_end{};
    bool logic_done = false;
    bool drew = false;
    bool last_drawn = true;
    bool force_draw = false;
    std::uint64_t decode_start = 0;

    int setting = -1;
    int auto_rate = 60;
    AutoWindow window;
    int slow_windows = 0;
    int fit_windows = 0;
    int needed_fit_windows = kMinFitWindows;
    Clock::time_point last_switch{};

    LogSums log;
};

State s;

const char* setting_name(int setting)
{
    switch (setting) {
    case acgc::kFrameRate60:
        return "60";
    case acgc::kFrameRate30:
        return "30";
    default:
        return "Auto";
    }
}

int current_rate()
{
    switch (s.setting) {
    case acgc::kFrameRate60:
        return 60;
    case acgc::kFrameRate30:
        return 30;
    default:
        return s.auto_rate;
    }
}

void reset_window(Clock::time_point now)
{
    s.window = AutoWindow{};
    s.window.start = now;
    s.slow_windows = 0;
    s.fit_windows = 0;
}

void switch_auto(int rate, Clock::time_point now)
{
    s.auto_rate = rate;
    s.last_switch = now;
    reset_window(now);
}

void update_setting(Clock::time_point now)
{
    const int setting = acgc::frame_rate_setting();
    if (setting == s.setting) {
        return;
    }
    PacingLog.info("Frame rate setting: {}", setting_name(setting));
    s.setting = setting;
    s.needed_fit_windows = kMinFitWindows;
    switch_auto(60, now);
}

void judge_window(Clock::time_point now)
{
    const double span = seconds(now - s.window.start);
    if (span < kWindowSeconds) {
        return;
    }
    const double ticks_per_second = s.window.ticks / span;
    const double drawn_ms = s.window.drawn > 0 ? s.window.drawn_work_ms / s.window.drawn : 0.0;
    const int drawn = s.window.drawn;
    s.window = AutoWindow{};
    s.window.start = now;

    if (s.auto_rate == 60) {
        if (seconds(now - s.last_switch) >= kSettledSeconds) {
            s.needed_fit_windows = kMinFitWindows;
        }
        s.slow_windows = ticks_per_second < kSlowTicksPerSecond ? s.slow_windows + 1 : 0;
        if (s.slow_windows < kSlowWindows) {
            return;
        }
        if (seconds(now - s.last_switch) < kProbationSeconds) {
            s.needed_fit_windows = std::min(s.needed_fit_windows * 2, kMaxFitWindows);
        }
        PacingLog.info("Auto frame rate 30: {:.1f} ticks/s for {} s, drawn tick {:.1f} ms; next try at 60 "
                       "after {} s that fit",
                       ticks_per_second, kSlowWindows, drawn_ms, s.needed_fit_windows);
        switch_auto(30, now);
        return;
    }

    // CPU clocks fall at 30, so a drawn tick that fits one 60 Hz slot here fits at 60.
    const bool fits = drawn >= 10 && drawn_ms <= kTickMs;
    s.fit_windows = fits ? s.fit_windows + 1 : 0;
    if (s.fit_windows < s.needed_fit_windows) {
        return;
    }
    PacingLog.info("Auto frame rate 60: drawn tick {:.1f} ms for {} s", drawn_ms, s.fit_windows);
    switch_auto(60, now);
}

} // namespace

extern "C" void acgc_pacing_game_start(void)
{
    // Scene loads say nothing about the device.
    s.window = AutoWindow{};
    s.window.start = Clock::now();
    s.slow_windows = 0;
    s.fit_windows = 0;
}

extern "C" void acgc_pacing_tick_begin(void)
{
    const auto now = Clock::now();
    if (!s.started) {
        s.started = true;
        s.window.start = now;
        s.last_switch = now;
    }
    update_setting(now);
    s.tick_start = now;
    s.logic_done = false;
    s.drew = false;
    s.decode_start = decode_us();
}

extern "C" int acgc_pacing_draw_this_tick(void)
{
    s.logic_end = Clock::now();
    s.logic_done = true;
    const bool draw = g_pc_nes_active != 0 || current_rate() == 60 || s.force_draw || !s.last_drawn;
    s.force_draw = false;
    s.last_drawn = draw;
    s.drew = draw;
    return draw ? 1 : 0;
}

extern "C" void acgc_pacing_request_draw(void)
{
    s.force_draw = true;
}

extern "C" void acgc_pacing_frame_presented(void)
{
    s.log.presented++;
}

extern "C" void acgc_pacing_tick_end(void)
{
    const auto now = Clock::now();
    const double work = ms(now - s.tick_start);
    s.log.ticks++;
    s.log.max_tick_ms = std::max(s.log.max_tick_ms, work);
    if (s.logic_done) {
        s.log.logic_ticks++;
        s.log.logic_ms += ms(s.logic_end - s.tick_start);
        if (s.drew) {
            s.log.drawn++;
            s.log.draw_ms += ms(now - s.logic_end);
            s.log.decode_ms += (decode_us() - s.decode_start) / 1000.0;
        }
    }

    if (s.setting != acgc::kFrameRateAuto || g_pc_nes_active != 0) {
        s.window = AutoWindow{};
        s.window.start = now;
    } else {
        s.window.ticks++;
        if (s.drew && s.logic_done) {
            s.window.drawn++;
            s.window.drawn_work_ms += work;
        }
        judge_window(now);
    }

    ac_aurora_frame_limit();
}

namespace acgc::pacing {

LogWindow take_log_window()
{
    LogWindow w;
    w.ticks = s.log.ticks;
    w.presented = s.log.presented;
    w.logic_ms = s.log.logic_ticks > 0 ? s.log.logic_ms / s.log.logic_ticks : 0.0;
    w.draw_ms = s.log.drawn > 0 ? s.log.draw_ms / s.log.drawn : 0.0;
    w.decode_ms = s.log.drawn > 0 ? s.log.decode_ms / s.log.drawn : 0.0;
    w.max_tick_ms = s.log.max_tick_ms;
    w.mode = s.setting == kFrameRateAuto ? std::string("Auto ") + (s.auto_rate == 60 ? "60" : "30")
                                         : std::string(setting_name(s.setting));
    s.log = LogSums{};
    return w;
}

} // namespace acgc::pacing
