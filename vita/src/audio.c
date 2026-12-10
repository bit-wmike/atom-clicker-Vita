#include "audio.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#define STB_VORBIS_HEADER_ONLY
#include "../third_party/stb/stb_vorbis.c"

static char sDir[512];
static void (*sLock)(void), (*sUnlock)(void);
static void lk(void) { if (sLock) sLock(); }
static void ul(void) { if (sUnlock) sUnlock(); }

/* --------------------------------------------------------------- music */
static stb_vorbis *sMus;
static int sMusChannels;
static int sTrack = -1, sMode = -1, sCount;
static int sMusVol = 70, sSfxVol = 80;

static int sSpecial;

static void open_path(const char *p) {
  if (sMus) { stb_vorbis_close(sMus); sMus = NULL; }
  int err;
  sMus = stb_vorbis_open_filename(p, &err, NULL);
  if (sMus) sMusChannels = stb_vorbis_get_info(sMus).channels;
}

static void open_track(int t) {
  if (sMus) { stb_vorbis_close(sMus); sMus = NULL; }
  sSpecial = 0;
  if (sCount <= 0) return;
  char p[600];
  snprintf(p, sizeof p, "%s/music/m%d.ogg", sDir, t);
  int err;
  sMus = stb_vorbis_open_filename(p, &err, NULL);
  if (!sMus) return;
  sMusChannels = stb_vorbis_get_info(sMus).channels;
  sTrack = t;
}

/* ----------------------------------------------------------------- sfx */
typedef struct { char name[32]; int16_t *pcm; int frames; } Clip; // stereo frames
typedef struct { const Clip *clip; int pos; } Voice;
#define MAX_CLIPS 32
#define MAX_VOICES 8
static Clip sClips[MAX_CLIPS];
static int sNClips;
static Voice sVoices[MAX_VOICES];

static const Clip *load_clip(const char *name) {
  for (int i = 0; i < sNClips; i++) if (!strcmp(sClips[i].name, name)) return &sClips[i];
  if (sNClips >= MAX_CLIPS) return NULL;
  char p[600];
  snprintf(p, sizeof p, "%s/sfx/%s.ogg", sDir, name);
  int ch, rate;
  short *d;
  int n = stb_vorbis_decode_filename(p, &ch, &rate, &d);
  Clip *c = &sClips[sNClips];
  snprintf(c->name, sizeof c->name, "%s", name);
  if (n <= 0) { c->pcm = NULL; c->frames = 0; sNClips++; return c; }
  // resample (nearest) to 48 kHz stereo
  int outN = (int)((long long)n * AUDIO_RATE / rate);
  c->pcm = malloc((size_t)outN * 2 * sizeof(int16_t));
  for (int i = 0; i < outN; i++) {
    int s = (int)((long long)i * rate / AUDIO_RATE);
    int16_t l = d[s * ch], r = ch > 1 ? d[s * ch + 1] : l;
    c->pcm[2 * i] = l; c->pcm[2 * i + 1] = r;
  }
  c->frames = outN;
  free(d);
  sNClips++;
  return c;
}

void audio_sfx(const char *name) {
  const Clip *c = load_clip(name); // decode outside the lock
  if (!c || !c->pcm) return;
  lk();
  int best = 0;
  for (int i = 0; i < MAX_VOICES; i++) {
    if (!sVoices[i].clip) { best = i; break; }
    if (sVoices[i].pos > sVoices[best].pos) best = i;
  }
  sVoices[best].clip = c;
  sVoices[best].pos = 0;
  ul();
}

/* --------------------------------------------------------------- tones */
typedef struct { float vol, pan, c, s, cw, sw, env, dk; int pos, len, delay; } Tone;
#define MAX_TONES 24
static Tone sTones[MAX_TONES];
static int sMusicOff;

void audio_tone(float freq, float dur, float vol, float delay, float pan) {
  if (dur <= 0.01f || freq <= 0) return;
  lk();
  int best = 0;
  for (int i = 0; i < MAX_TONES; i++) {
    if (sTones[i].len == 0) { best = i; break; }
    if (sTones[i].pos > sTones[best].pos) best = i;
  }
  Tone *t = &sTones[best];
  float w = 2 * (float)M_PI * freq / AUDIO_RATE;
  t->vol = vol; t->pan = pan; t->pos = 0;
  t->c = 1; t->s = 0; t->cw = cosf(w); t->sw = sinf(w);
  t->len = (int)(dur * AUDIO_RATE); t->delay = (int)(delay * AUDIO_RATE);
  t->env = 1; t->dk = expf(-5.0f / t->len);
  ul();
}

void audio_music_off(int off) { lk(); sMusicOff = off; ul(); }

// bell: fundamental plus two partials from the same rotor (no sin() per sample)
/* noise bursts (shots, puffs) and one ambient noise bed (wind, rain) */
typedef struct { float vol, pan, lp, z, env, dk; int pos, len, delay; } Noise;
#define MAX_NOISE 12
static Noise sNoise[MAX_NOISE];
static uint32_t sNoiseRng = 0x2545f491u;
static float sAmbVol, sAmbTarget, sAmbLp = 0.05f, sAmbZ, sAmbZ2;
static inline float nrand(void) {
  sNoiseRng ^= sNoiseRng << 13; sNoiseRng ^= sNoiseRng >> 17; sNoiseRng ^= sNoiseRng << 5;
  return (int32_t)sNoiseRng * (1.0f / 2147483648.0f);
}
void audio_noise(float dur, float vol, float lp, float delay, float pan) {
  if (dur <= 0.01f) return;
  lk();
  int best = 0;
  for (int i = 0; i < MAX_NOISE; i++) {
    if (sNoise[i].len == 0) { best = i; break; }
    if (sNoise[i].pos > sNoise[best].pos) best = i;
  }
  Noise *n = &sNoise[best];
  n->vol = vol; n->pan = pan; n->lp = lp; n->z = 0; n->pos = 0;
  n->len = (int)(dur * AUDIO_RATE); n->delay = (int)(delay * AUDIO_RATE);
  n->env = 1; n->dk = expf(-6.0f / n->len);
  ul();
}
void audio_ambience(float vol, float lp) { lk(); sAmbTarget = vol; sAmbLp = lp; ul(); }
static void mix_noise(float *buf, int frames, float sv) {
  for (int k = 0; k < MAX_NOISE; k++) {
    Noise *n = &sNoise[k];
    if (!n->len) continue;
    float gl = sv * n->vol * (n->pan > 0 ? 1 - n->pan : 1) * 0.5f, gr = sv * n->vol * (n->pan < 0 ? 1 + n->pan : 1) * 0.5f;
    for (int i = 0; i < frames; i++) {
      if (n->delay > 0) { n->delay--; continue; }
      if (n->pos >= n->len) { n->len = 0; break; }
      n->z += (nrand() - n->z) * n->lp;
      float v = n->z * n->env;
      if (n->pos < 48) v *= n->pos / 48.0f;
      buf[2 * i] += v * gl;
      buf[2 * i + 1] += v * gr;
      n->env *= n->dk;
      n->pos++;
    }
  }
  // ambient bed: doubly low-passed noise with a slowly following volume
  for (int i = 0; i < frames; i++) {
    sAmbVol += (sAmbTarget - sAmbVol) * 0.00002f;
    if (sAmbVol < 0.0005f && sAmbTarget <= 0) continue;
    sAmbZ += (nrand() - sAmbZ) * sAmbLp;
    sAmbZ2 += (sAmbZ - sAmbZ2) * sAmbLp;
    float v = sAmbZ2 * sAmbVol * sv * 2.5f;
    buf[2 * i] += v;
    buf[2 * i + 1] += v;
  }
}

static void mix_tones(float *buf, int frames, float sv) {
  for (int k = 0; k < MAX_TONES; k++) {
    Tone *t = &sTones[k];
    if (!t->len) continue;
    float gl = sv * t->vol * (t->pan > 0 ? 1 - t->pan : 1) * 0.25f, gr = sv * t->vol * (t->pan < 0 ? 1 + t->pan : 1) * 0.25f;
    for (int i = 0; i < frames; i++) {
      if (t->delay > 0) { t->delay--; continue; }
      if (t->pos >= t->len) { t->len = 0; break; }
      float sn = t->s, cs = t->c;
      float s2 = 2 * sn * cs, s3 = sn * (3 - 4 * sn * sn);
      float e = t->env;
      if (t->pos < 240) e *= t->pos / 240.0f;
      float v = (sn + 0.28f * s2 + 0.1f * s3) * e;
      buf[2 * i] += v * gl;
      buf[2 * i + 1] += v * gr;
      float nc = cs * t->cw - sn * t->sw, ns = sn * t->cw + cs * t->sw;
      if ((t->pos & 1023) == 0) { float m = 1.0f / sqrtf(nc * nc + ns * ns); nc *= m; ns *= m; }
      t->c = nc; t->s = ns;
      t->env *= t->dk;
      t->pos++;
    }
  }
}

/* ------------------------------------------------------------ control */
void audio_init(const char *dataDir, void (*lock)(void), void (*unlock)(void)) {
  snprintf(sDir, sizeof sDir, "%s", dataDir);
  sLock = lock; sUnlock = unlock;
  sCount = 0;
  for (int i = 0; i < 16; i++) {
    char p[600];
    snprintf(p, sizeof p, "%s/music/m%d.ogg", sDir, i);
    FILE *f = fopen(p, "rb");
    if (!f) break;
    fclose(f);
    sCount++;
  }
  lk();
  open_track(0);
  ul();
}

int audio_music_count(void) { return sCount; }
int audio_music_current(void) { return sTrack; }

void audio_music_mode(int track) {
  lk();
  sMode = track;
  if (track >= 0 && track < sCount && track != sTrack) open_track(track);
  ul();
}

void audio_music_file(const char *name) {
  char p[600];
  if (name) snprintf(p, sizeof p, "%s/sfx/%s.ogg", sDir, name);
  lk();
  if (name) { open_path(p); sSpecial = 1; }
  else open_track(sMode >= 0 ? sMode : (sTrack < 0 ? 0 : sTrack));
  ul();
}

void audio_volume(int music, int sfx) {
  lk();
  sMusVol = music < 0 ? 0 : music > 100 ? 100 : music;
  sSfxVol = sfx < 0 ? 0 : sfx > 100 ? 100 : sfx;
  ul();
}

void audio_mix(int16_t *out, int frames) {
  static float buf[4096 * 2];
  if (frames > 4096) frames = 4096;
  memset(buf, 0, sizeof(float) * 2 * (size_t)frames);
  lk();
  if (sMus && sMusVol > 0 && !sMusicOff) {
    float vol = sMusVol / 100.0f * 0.8f;
    int done = 0;
    while (done < frames && sMus) {
      float tmp[1024 * 2];
      int want = frames - done > 1024 ? 1024 : frames - done;
      int got = stb_vorbis_get_samples_float_interleaved(sMus, 2, tmp, want * 2);
      if (got <= 0) {
        // end of track: loop it, or go on to the next one in cycle mode
        int next = sMode >= 0 ? sMode : (sTrack + 1) % (sCount ? sCount : 1);
        if (sSpecial || next == sTrack) stb_vorbis_seek_start(sMus); else open_track(next);
        continue;
      }
      for (int i = 0; i < got * 2; i++) buf[2 * done + i] += tmp[i] * vol;
      done += got;
    }
  }
  float sv = sSfxVol / 100.0f;
  mix_tones(buf, frames, sv);
  mix_noise(buf, frames, sv);
  for (int v = 0; v < MAX_VOICES; v++) {
    Voice *vo = &sVoices[v];
    if (!vo->clip) continue;
    int n = vo->clip->frames - vo->pos;
    if (n > frames) n = frames;
    const int16_t *src = vo->clip->pcm + 2 * vo->pos;
    for (int i = 0; i < 2 * n; i++) buf[i] += src[i] / 32768.0f * sv;
    vo->pos += n;
    if (vo->pos >= vo->clip->frames) vo->clip = NULL;
  }
  ul();
  for (int i = 0; i < 2 * frames; i++) {
    float x = buf[i];
    if (x > 1) x = 1; else if (x < -1) x = -1;
    out[i] = (int16_t)(x * 32767.0f);
  }
}
