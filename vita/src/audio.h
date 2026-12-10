// Small mixer: one streamed music track (Ogg Vorbis) + short sound effects, 48 kHz stereo.
#pragma once
#include <stdint.h>

#define AUDIO_RATE 48000

void audio_init(const char *dataDir, void (*lock)(void), void (*unlock)(void));
// Fill `frames` stereo frames (interleaved int16). Called from the audio thread.
void audio_mix(int16_t *out, int frames);
// Sound effect by name: <dataDir>/sfx/<name>.ogg (decoded once, then cached).
void audio_sfx(const char *name);
// Music: track >= 0 plays that track on a loop, -1 cycles through all tracks.
void audio_music_mode(int track);
int audio_music_count(void);
int audio_music_current(void);
void audio_volume(int music, int sfx); // 0..100
// Synthesized bell tone (no file): frequency in Hz, length in s, volume 0..1, start delay in s, pan -1..1.
void audio_tone(float freq, float dur, float vol, float delay, float pan);
// Music off (-2) / cycle all (-1) / single track (>= 0).
void audio_music_off(int off);
// filtered noise burst (lp 0..1: lower = darker), and an ambient noise bed (wind/rain), vol 0..1
void audio_noise(float dur, float vol, float lp, float delay, float pan);
void audio_ambience(float vol, float lp);
// Play a one-off music file (e.g. the game's credits theme) instead of the playlist; NULL returns to it.
void audio_music_file(const char *name);
