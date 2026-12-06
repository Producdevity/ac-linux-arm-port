#pragma once

#ifdef __cplusplus
extern "C" {
#endif

struct SDL_AudioStream;
struct SDL_AudioSpec;

// Main thread, once per game tick, with the tick's dt in 60 Hz frames.
void acgc_runtime_log_tick(double dt_frames);
// Main thread: 60 Hz audio game frames run this tick.
void acgc_runtime_log_audio_frames(int frames);
// Audio thread: bytes of 16-bit stereo output handed to SDL.
void acgc_runtime_log_audio_bytes(unsigned bytes);
// After the output stream is opened.
void acgc_runtime_log_audio_open(struct SDL_AudioStream* stream, const struct SDL_AudioSpec* requested);

#ifdef __cplusplus
}
#endif
