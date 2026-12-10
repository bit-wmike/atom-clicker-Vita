// Realm scenes (see scene.h). Everything is drawn from the sprite atlas (the original's SVG icons, Kenney particles)
// and simple shapes; soft glows stand in for the web version's CSS shadows.
#include "scene.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "atlas.h"
#include "draw.h"

#define MAX_PART 420
#define MAX_FLOAT 28
#define NSTARS 110

typedef struct { float x, y, vx, vy, life, max, size, rot, spin; uint32_t c; int spr; } Part;
typedef struct { float x, y, life; uint32_t c; char s[40]; } Float;

static Part sP[MAX_PART];
static int sNP;
static Float sF[MAX_FLOAT];
static int sNF;
static float sStars[NSTARS][4]; // x, y, size, phase
static float sPulse;            // atom bounce 0..1
static float sReactorAcc;
static uint32_t sSeed = 12345;

static float frand(void) {
  sSeed = sSeed * 1664525u + 1013904223u;
  return (sSeed >> 8) / 16777216.0f;
}

void scene_init(void) {
  for (int i = 0; i < NSTARS; i++) {
    sStars[i][0] = SC_X + frand() * SC_W;
    sStars[i][1] = SC_Y + frand() * SC_H;
    sStars[i][2] = 0.6f + frand() * 1.6f;
    sStars[i][3] = frand() * 6.28f;
  }
}

static void part(float x, float y, float vx, float vy, float life, float size, uint32_t c, int spr) {
  if (sNP >= MAX_PART) return;
  sP[sNP++] = (Part){ x, y, vx, vy, 0, life, size, frand() * 6.28f, (frand() - 0.5f) * 4, c, spr };
}

void scene_burst(float x, float y, uint32_t c, int n, float speed) {
  static const int SPR[4] = { SPR_P_STAR_06, SPR_P_CIRCLE_05, SPR_P_STAR_07, SPR_P_FLARE_01 };
  for (int i = 0; i < n; i++) {
    float a = frand() * 6.2832f, v = speed * (0.35f + frand() * 0.65f);
    part(x, y, cosf(a) * v, sinf(a) * v, 0.5f + frand() * 0.6f, 10 + frand() * 18, c, SPR[(int)(frand() * 4) & 3]);
  }
}

void scene_float(float x, float y, uint32_t c, const char *text) {
  if (sNF >= MAX_FLOAT) { memmove(sF, sF + 1, sizeof(Float) * (MAX_FLOAT - 1)); sNF--; }
  Float *f = &sF[sNF++];
  f->x = x + (frand() - 0.5f) * 40;
  f->y = y;
  f->life = 0;
  f->c = c;
  snprintf(f->s, sizeof f->s, "%s", text);
}

float scene_atom_pulse(void) { return sPulse; }
void scene_atom_hit(void) { sPulse = 1; }

void scene_update(double dt) {
  float t = (float)dt;
  int k = 0;
  for (int i = 0; i < sNP; i++) {
    Part *p = &sP[i];
    p->life += t;
    if (p->life >= p->max) continue;
    p->x += p->vx * t;
    p->y += p->vy * t;
    p->vx *= 1 - 1.8f * t;
    p->vy *= 1 - 1.8f * t;
    p->rot += p->spin * t;
    sP[k++] = *p;
  }
  sNP = k;
  k = 0;
  for (int i = 0; i < sNF; i++) {
    sF[i].life += t;
    sF[i].y -= 46 * t;
    if (sF[i].life < 1.1f) sF[k++] = sF[i];
  }
  sNF = k;
  sPulse -= t * 5;
  if (sPulse < 0) sPulse = 0;
}

/* ------------------------------------------------------------------ backgrounds */
void scene_draw_bg(int realm, double t) {
  uint32_t top = realm == REALM_PHOTONS ? RGBA(40, 12, 58, 255) : realm == REALM_RADIATION ? RGBA(10, 26, 30, 255) : RGBA(22, 12, 44, 255);
  uint32_t bot = realm == REALM_PHOTONS ? RGBA(66, 20, 84, 255) : realm == REALM_RADIATION ? RGBA(18, 44, 40, 255) : RGBA(40, 18, 70, 255);
  d_grad(SC_X, SC_Y, SC_W, SC_H, top, bot);
  uint32_t neb = realm == REALM_PHOTONS ? RGBA(200, 90, 255, 40) : realm == REALM_RADIATION ? RGBA(90, 255, 160, 30) : RGBA(110, 90, 255, 38);
  d_glow(SC_X + SC_W * 0.25f, SC_Y + SC_H * 0.3f, 200, neb);
  d_glow(SC_X + SC_W * 0.8f, SC_Y + SC_H * 0.75f, 180, col_alpha(neb, 0.8f));
  for (int i = 0; i < NSTARS; i++) {
    float a = 0.35f + 0.35f * sinf((float)t * 1.3f + sStars[i][3]);
    d_rect(sStars[i][0], sStars[i][1], sStars[i][2], sStars[i][2], RGBA(220, 210, 255, (int)(a * 255)));
  }
}

/* ------------------------------------------------------------------ atom realm */
void scene_draw_atom(Game *g, double t) {
  float cx = ATOM_CX, cy = ATOM_CY, p = sPulse;
  float s = 1.0f + 0.035f * sinf((float)t * 2.0f) - 0.07f * p * p;
  float r = ATOM_R * s;
  // the Stability Field: a ring that fills while the player does not click
  if (has_feature(g, FT_STABILITY_FIELD)) {
    float pr = (float)g->d.stabProgress;
    d_arc(cx, cy, r + 26, r + 26, 0, 6.2832f, 3, RGBA(120, 200, 255, 50), 64);
    if (pr > 0.002f) d_arc(cx, cy, r + 26, r + 26, -1.5708f, -1.5708f + pr * 6.2832f, 4, RGBA(140, 220, 255, 220), 64);
    if (pr >= 1) d_glow(cx, cy, r * 1.8f, RGBA(120, 200, 255, 50));
  }
  d_glow(cx, cy, r * 1.7f, RGBA(80, 130, 255, 70 + (int)(60 * p)));
  d_glow(cx, cy, r * 0.9f, RGBA(120, 170, 255, 60));
  d_sprite(SPR_ATOM_BIG, cx, cy, r * 2.05f, r * 2.05f, (float)t * 0.08f, RGBA(255, 255, 255, 255));
  // electrons running along the three orbits of the icon
  for (int k = 0; k < 3; k++) {
    float rot = (float)t * 0.08f + k * 1.0472f, a = (float)t * (1.6f + k * 0.35f) + k * 2.1f;
    float ex = cosf(a) * r * 0.93f, ey = sinf(a) * r * 0.36f;
    float x = cx + ex * cosf(rot) - ey * sinf(rot), y = cy + ex * sinf(rot) + ey * cosf(rot);
    d_glow(x, y, 16, RGBA(150, 200, 255, 150));
    d_disc(x, y, 4.5f, RGBA(255, 255, 255, 255), RGBA(170, 210, 255, 200));
  }
}

/* ------------------------------------------------------------------ photon realm */
void scene_draw_photons(Game *g, double t, int sel) {
  (void)t;
  d_rrect_line(PF_X + 4, PF_Y, PF_W - 8, PF_H - 6, 14, 1.5f, RGBA(210, 150, 255, 60));
  for (int i = 0; i < g->ncircles; i++) {
    const Circle *c = &g->circles[i];
    float x = PF_X + c->x * PF_W / (g->fieldW > 0 ? g->fieldW : PF_W), y = PF_Y + c->y * PF_H / (g->fieldH > 0 ? g->fieldH : PF_H);
    float lf = (float)(c->life / c->maxLife);
    float fade = lf < 0.1f ? lf / 0.1f : lf > 0.8f ? (1 - lf) / 0.2f : 1;
    if (fade < 0) fade = 0;
    float sz = c->size * (0.85f + 0.15f * fade) * (1 + 0.05f * sinf((float)t * 3 + c->phase));
    uint32_t tint = c->excited ? RGBA(255, 225, 120, (int)(255 * fade)) : RGBA(255, 255, 255, (int)(255 * fade));
    d_glow(x, y, sz * 0.95f, c->excited ? RGBA(255, 210, 80, (int)(90 * fade)) : RGBA(190, 120, 255, (int)(40 * fade)));
    d_sprite(c->excited ? SPR_C_EXCITED_PHOTON : SPR_PHOTON_BIG, x, y, sz, sz, c->rot, tint);
    if (c->excited) d_sprite(SPR_P_STAR_06, x, y, sz * 1.4f, sz * 1.4f, (float)t, RGBA(255, 240, 180, (int)(160 * fade)));
    if (i == sel) {
      float rr = sz * 0.62f + 4 + 2 * sinf((float)t * 8);
      d_arc(x, y, rr, rr, 0, 6.2832f, 2.5f, RGBA(255, 255, 255, 220), 40);
    }
  }
}

/* ------------------------------------------------------------------ radiation realm: the reactor */
void scene_draw_reactor(Game *g, double t) {
  float cx = SC_X + SC_W / 2, cy = SC_Y + 250;
  double maxc = g->d.radMaxCpm > 0 ? g->d.radMaxCpm : 1;
  float heat = (float)(g->d.radCpm / maxc);
  if (heat > 1) heat = 1;
  // vessel
  d_rrect(cx - 130, cy - 150, 260, 300, 30, RGBA(20, 40, 44, 255));
  d_rrect_line(cx - 130, cy - 150, 260, 300, 30, 3, RGBA(120, 200, 180, 140));
  // core glow, pulses with the power
  float pul = 0.85f + 0.15f * sinf((float)t * (2 + 6 * heat));
  d_glow(cx, cy, 90 + 90 * heat, RGBA(80, 255, 190, (int)(40 + 120 * heat * pul)));
  d_disc(cx, cy, 62, RGBA((int)(120 + 135 * heat), 255, (int)(200 + 40 * heat), 255), RGBA(30, (int)(90 + 120 * heat), 90, 255));
  // fuel mass fills the core from below
  double mass = g->s.radMass;
  float fill = mass > 0 ? (float)(log10(1 + mass) / 6.0) : 0;
  if (fill > 1) fill = 1;
  if (fill > 0) d_arc(cx, cy, 70, 70, 1.5708f - fill * 3.1416f, 1.5708f + fill * 3.1416f, 6, RGBA(200, 255, 120, 230), 48);
  // control rods: pulled out as the rod level rises (more power)
  float rod = (float)g->s.radRod;
  for (int k = 0; k < 5; k++) {
    float x = cx - 64 + k * 32, depth = (1 - rod) * 110;
    d_rect(x - 6, cy - 150, 12, 30 + depth, RGBA(150, 170, 180, 255));
    d_rect(x - 6, cy - 150 + 30 + depth - 6, 12, 6, RGBA(230, 120, 90, 255));
  }
  // decay particles
  sReactorAcc += (float)(heat * 0.6f);
  while (sReactorAcc >= 1) {
    sReactorAcc -= 1;
    float a = frand() * 6.2832f;
    part(cx + cosf(a) * 60, cy + sinf(a) * 60, cosf(a) * 120, sinf(a) * 120, 0.9f, 10, RGBA(170, 255, 130, 230), SPR_P_CIRCLE_05);
  }
}

/* ------------------------------------------------------------------ Higgs boson */
void scene_draw_higgs(Game *g, double t, float *hx, float *hy) {
  *hx = *hy = -1000;
  if (g->higgsShownAt < 0) return;
  double age = g->now - g->higgsShownAt;
  float x = SC_X + 50 + g->higgsX * (SC_W - 100) + 14 * sinf((float)t * 1.3f);
  float y = SC_Y + 90 + g->higgsY * (SC_H - 170) + 10 * cosf((float)t * 1.7f);
  float in = age < 0.4 ? (float)(age / 0.4) : 1, left = (float)(1 - age / 30.0);
  float a = left < 0.15f ? left / 0.15f : 1;
  if (a < 0) a = 0;
  d_glow(x, y, 70 * in, RGBA(255, 200, 60, (int)(120 * a)));
  d_sprite(SPR_P_STAR_08, x, y, 110 * in, 110 * in, (float)t * 0.7f, RGBA(255, 230, 150, (int)(150 * a)));
  d_sprite(SPR_HIGGS_BIG, x, y, 58 * in, 58 * in, (float)t * 0.4f, RGBA(255, 255, 255, (int)(255 * a)));
  d_arc(x, y, 38, 38, -1.5708f, -1.5708f + left * 6.2832f, 2.5f, RGBA(255, 220, 120, (int)(200 * a)), 40);
  *hx = x;
  *hy = y;
}

void scene_draw_fx(void) {
  for (int i = 0; i < sNP; i++) {
    const Part *p = &sP[i];
    float f = 1 - p->life / p->max;
    d_sprite(p->spr, p->x, p->y, p->size * (0.6f + 0.4f * f), p->size * (0.6f + 0.4f * f), p->rot, col_alpha(p->c, f));
  }
  for (int i = 0; i < sNF; i++) {
    float f = 1 - sF[i].life / 1.1f;
    d_text(F_NUM, sF[i].x + 1, sF[i].y + 1, AL_CENTER, RGBA(0, 0, 0, (int)(160 * f)), sF[i].s);
    d_text(F_NUM, sF[i].x, sF[i].y, AL_CENTER, col_alpha(sF[i].c, f), sF[i].s);
  }
}
