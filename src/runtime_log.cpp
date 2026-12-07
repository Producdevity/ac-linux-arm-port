#include "acgc/runtime_log.h"

#include "acgc/frame_pacing.h"
#include "borealis/log.hpp"
#include "extern/aurora/lib/window.hpp"

#include <SDL3/SDL_audio.h>
#include <SDL3/SDL_timer.h>
#include <SDL3/SDL_video.h>

#include <atomic>
#include <cstdint>

namespace {

constexpr borealis::Log RuntimeLog{"acgc::runtime"};
constexpr Uint64 kInterval = 10 * SDL_NS_PER_SECOND;

std::atomic<uint64_t> s_audio_bytes{0};
bool s_started = false;
Uint64 s_window_start = 0;
uint64_t s_window_audio_bytes = 0;
int s_ticks = 0;
int s_audio_frames = 0;
double s_dt_sum = 0.0;

void log_video() {
    SDL_Window* window = aurora::window::get_sdl_window();
    SDL_DisplayID display = window != nullptr ? SDL_GetDisplayForWindow(window) : 0;
    if (display == 0) {
        display = SDL_GetPrimaryDisplay();
    }
    const SDL_DisplayMode* mode = SDL_GetCurrentDisplayMode(display);
    const char* driver = SDL_GetCurrentVideoDriver();
    if (mode != nullptr) {
        RuntimeLog.info("Video driver {}, display {}x{} at {:.2f} Hz", driver ? driver : "none", mode->w,
                        mode->h, mode->refresh_rate);
    } else {
        RuntimeLog.info("Video driver {}, display mode unknown: {}", driver ? driver : "none", SDL_GetError());
    }
}

} // namespace

extern "C" void acgc_runtime_log_audio_open(SDL_AudioStream* stream, const SDL_AudioSpec* requested) {
    const char* driver = SDL_GetCurrentAudioDriver();
    SDL_AudioSpec obtained{};
    int frames = 0;
    if (!SDL_GetAudioDeviceFormat(SDL_GetAudioStreamDevice(stream), &obtained, &frames)) {
        RuntimeLog.info("Audio driver {}, requested {} Hz {} ch {}, device format unknown: {}",
                        driver ? driver : "none", requested->freq, requested->channels,
                        SDL_GetAudioFormatName(requested->format), SDL_GetError());
        return;
    }
    RuntimeLog.info("Audio driver {}, requested {} Hz {} ch {}, device {} Hz {} ch {}, {} frames per buffer",
                    driver ? driver : "none", requested->freq, requested->channels,
                    SDL_GetAudioFormatName(requested->format), obtained.freq, obtained.channels,
                    SDL_GetAudioFormatName(obtained.format), frames);
}

extern "C" void acgc_runtime_log_audio_bytes(unsigned bytes) {
    s_audio_bytes.fetch_add(bytes, std::memory_order_relaxed);
}

extern "C" void acgc_runtime_log_audio_frames(int frames) {
    s_audio_frames += frames;
}

extern "C" void acgc_runtime_log_tick(double dt_frames) {
    const Uint64 now = SDL_GetTicksNS();
    if (!s_started) {
        s_started = true;
        log_video();
        s_window_start = now;
        s_window_audio_bytes = s_audio_bytes.load(std::memory_order_relaxed);
        return;
    }
    s_ticks++;
    s_dt_sum += dt_frames;
    const Uint64 elapsed = now - s_window_start;
    if (elapsed < kInterval) {
        return;
    }
    const double seconds = (double)elapsed / SDL_NS_PER_SECOND;
    const uint64_t audio_bytes = s_audio_bytes.load(std::memory_order_relaxed);
    // pc_audio writes 16-bit stereo: 4 bytes per sample frame.
    const double output_rate = (double)(audio_bytes - s_window_audio_bytes) / 4.0 / seconds;
    const auto pacing = acgc::pacing::take_log_window();
    RuntimeLog.info("{:.1f} ticks/s, game speed {:.2f}x, {:.1f} frames/s drawn, frame rate {}, logic {:.1f} ms, "
                    "draw {:.1f} ms (decode {:.1f}), longest tick {:.1f} ms, audio {:.1f} frames/s, output {:.0f} Hz",
                    s_ticks / seconds, s_dt_sum / (60.0 * seconds), pacing.presented / seconds, pacing.mode,
                    pacing.logic_ms, pacing.draw_ms, pacing.decode_ms, pacing.max_tick_ms, s_audio_frames / seconds,
                    output_rate);
    s_window_start = now;
    s_window_audio_bytes = audio_bytes;
    s_ticks = 0;
    s_audio_frames = 0;
    s_dt_sum = 0.0;
}
