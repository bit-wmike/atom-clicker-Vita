// App: input, tabs, overlays, sounds, settings and save. Left: the realm scene (atom, Photon field, reactor),
// right: a panel with tabs (generators, upgrades, skill tree, photon and reactor upgrades, prestige, boosts,
// automation, achievements, Quarks). Every row works with the buttons and by touch.
#include "app.h"
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "atlas.h"
#include "audio.h"
#include "draw.h"
#include "game.h"
#include "num.h"
#include "scene.h"

#ifndef VERSION_STR
#define VERSION_STR "0.0.0"
#endif
const char *app_version(void) { return VERSION_STR; }

static AppConfig C;
static Game G;
static char sSavePath[600], sIniPath[600];

typedef struct { int music, musicVol, sfxVol, fps30, seenIntro, buyMode, showStats; } Settings;
static Settings S = { -1, 55, 75, 0, 0, 0, 0 };
static AppStats sStats = { 0, 0, -1, 0 };
int app_target_fps(void) { return S.fps30 ? 30 : 60; }
void app_stats(const AppStats *st) { sStats = *st; }

/* ------------------------------------------------------------------ colours */
#define C_BG RGBA(18, 10, 34, 255)
#define C_CARD RGBA(44, 26, 78, 235)
#define C_CARD2 RGBA(58, 36, 100, 240)
#define C_LINE RGBA(160, 120, 255, 90)
#define C_TEXT RGBA(240, 234, 255, 255)
#define C_DIM RGBA(176, 160, 214, 255)
#define C_FAINT RGBA(120, 104, 160, 255)
#define C_ACC RGBA(190, 140, 255, 255)
#define C_GOOD RGBA(120, 235, 150, 255)
#define C_BAD RGBA(255, 120, 130, 255)
#define C_GOLD RGBA(255, 210, 90, 255)
#define RGBAC(r, g, b, a) ((uint32_t)(a) << 24 | (uint32_t)(b) << 16 | (uint32_t)(g) << 8 | (uint32_t)(r))
static const uint32_t CUR_COL[CUR_COUNT] = {
  RGBAC(74, 144, 226, 255), RGBAC(255, 215, 0, 255), RGBAC(69, 217, 69, 255),
  RGBAC(170, 120, 230, 255), RGBAC(255, 224, 110, 255), RGBAC(251, 191, 36, 255),
};
static const char *const CUR_NAME[CUR_COUNT] = { "Atome", "Protonen", "Elektronen", "Photonen", "Angeregte Photonen", "Higgs-Bosonen" };
static const int CUR_SPR[CUR_COUNT] = { SPR_C_ATOM, SPR_C_PROTON, SPR_C_ELECTRON, SPR_C_PHOTON, SPR_C_EXCITED_PHOTON, SPR_C_HIGGS_BOSON };
static const int GEN_SPR[NGEN] = { SPR_G_MOLECULE, SPR_G_CRYSTAL, SPR_G_NANOSTRUCTURE, SPR_G_MICROORGANISM, SPR_G_ROCK,
                                   SPR_G_PLANET, SPR_G_STAR, SPR_G_NEUTRONSTAR, SPR_G_BLACKHOLE };

/* ------------------------------------------------------------------ util */
static void logf_(const char *fmt, ...) {
  if (!C.log) return;
  char b[400];
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(b, sizeof b, fmt, ap);
  va_end(ap);
  C.log(b);
}
static const char *fn(double v) { // number with the original's suffixes, German decimal comma
  static char b[16][48];
  static int k;
  k = (k + 1) & 15;
  n_fmt(b[k], sizeof b[k], n_of(v));
  return b[k];
}
static const char *fint(double v) {
  static char b[8][48];
  static int k;
  k = (k + 1) & 7;
  n_fmt_int(b[k], sizeof b[k], n_of(v));
  return b[k];
}
static const char *ftime(double s) {
  static char b[4][40];
  static int k;
  k = (k + 1) & 3;
  if (s < 0) s = 0;
  if (s < 60) snprintf(b[k], 40, "%.0f s", s);
  else if (s < 3600) snprintf(b[k], 40, "%d min %02d s", (int)(s / 60), (int)fmod(s, 60));
  else if (s < 86400 * 2) snprintf(b[k], 40, "%d h %02d min", (int)(s / 3600), (int)fmod(s / 60, 60));
  else snprintf(b[k], 40, "%d Tage %d h", (int)(s / 86400), (int)fmod(s / 3600, 24));
  return b[k];
}
static double wall(void) { return C.wallclock ? C.wallclock() : 0; }

/* ------------------------------------------------------------------ toasts */
#define MAX_TOASTS 5
typedef struct { char s[120]; double t; uint32_t c; int spr; } Toast;
static Toast sToasts[MAX_TOASTS];
static void toast(uint32_t c, int spr, const char *fmt, ...) {
  for (int i = MAX_TOASTS - 1; i > 0; i--) sToasts[i] = sToasts[i - 1];
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(sToasts[0].s, sizeof sToasts[0].s, fmt, ap);
  va_end(ap);
  sToasts[0].t = 4.0;
  sToasts[0].c = c;
  sToasts[0].spr = spr;
}

/* ------------------------------------------------------------------ settings and save */
static void settings_apply(void) {
  audio_volume(S.musicVol, S.sfxVol);
  audio_music_off(S.music == -2);
  if (S.music >= -1) audio_music_mode(S.music);
}
static void settings_save(void) {
  FILE *f = fopen(sIniPath, "w");
  if (!f) return;
  fprintf(f, "music=%d\nmusic_volume=%d\nsfx_volume=%d\nfps30=%d\nseen_intro=%d\nbuy_mode=%d\nshow_stats=%d\n", S.music,
          S.musicVol, S.sfxVol, S.fps30, S.seenIntro, S.buyMode, S.showStats);
  fclose(f);
}
static int clampi(int v, int a, int b) { return v < a ? a : v > b ? b : v; }
static void settings_load(void) {
  FILE *f = fopen(sIniPath, "r");
  if (!f) return;
  char line[128], k[64];
  int v;
  while (fgets(line, sizeof line, f)) {
    if (sscanf(line, "%63[^=]=%d", k, &v) != 2) continue;
    if (!strcmp(k, "music")) S.music = clampi(v, -2, 2);
    else if (!strcmp(k, "music_volume")) S.musicVol = clampi(v, 0, 100);
    else if (!strcmp(k, "sfx_volume")) S.sfxVol = clampi(v, 0, 100);
    else if (!strcmp(k, "fps30")) S.fps30 = v != 0;
    else if (!strcmp(k, "seen_intro")) S.seenIntro = v != 0;
    else if (!strcmp(k, "buy_mode")) S.buyMode = clampi(v, 0, 3);
    else if (!strcmp(k, "show_stats")) S.showStats = v != 0;
  }
  fclose(f);
}

static double sSaveTimer;
void app_save(void) {
  G.s.lastSave = wall();
  char tmp[620];
  snprintf(tmp, sizeof tmp, "%s.tmp", sSavePath);
  FILE *f = fopen(tmp, "wb");
  int ok = f && fwrite(&G.s, sizeof G.s, 1, f) == 1;
  if (f) ok = (fclose(f) == 0) && ok;
  if (ok) {
    remove(sSavePath);
    ok = rename(tmp, sSavePath) == 0;
  }
  if (!ok) logf_("speichern fehlgeschlagen: %s", sSavePath);
  sSaveTimer = 0;
}
static int load_save(void) {
  FILE *f = fopen(sSavePath, "rb");
  if (!f) {
    char tmp[620];
    snprintf(tmp, sizeof tmp, "%s.tmp", sSavePath);
    if (rename(tmp, sSavePath) != 0 || !(f = fopen(sSavePath, "rb"))) return 0;
  }
  static Save s;
  int ok = fread(&s, sizeof s, 1, f) == 1 && !memcmp(s.magic, SAVE_MAGIC, 4) && s.version == SAVE_VERSION;
  fclose(f);
  if (!ok) {
    char bad[620];
    snprintf(bad, sizeof bad, "%s.bad", sSavePath);
    remove(bad);
    rename(sSavePath, bad);
    logf_("spielstand unlesbar, als save.bin.bad behalten");
    return 0;
  }
  double w = wall();
  game_new(&G, w);
  G.s = s;
  G.now = w;
  game_fix(&G);
  return 1;
}

/* ------------------------------------------------------------------ overlays, tabs */
enum { OV_NONE, OV_MENU, OV_STATS, OV_CHANGELOG, OV_CREDITS, OV_RESET, OV_OFFLINE, OV_INTRO };
static int sOverlay, sMenuFocus, sCreditFocus, sResetFocus;
static double sOvT;
static OfflineSummary sOff;

enum { T_GEN, T_UPG, T_SKILL, T_PHOTON, T_RAD, T_PRESTIGE, T_BOOST, T_AUTO, T_ACH, T_QUARK, TABS };
static const char *const TAB_NAME[TABS] = { "Generatoren", "Upgrades", "Fertigkeiten", "Photonen-Upgrades", "Reaktor",
                                            "Prestige", "Boosts", "Automatik", "Erfolge", "Quark-Laden" };
static const int TAB_SPR[TABS] = { SPR_G_MOLECULE, SPR_I_OVERDRIVE, SPR_P_MAGIC_03, SPR_C_PHOTON, SPR_C_DECAY_EVENTS,
                                   SPR_I_PROTONISE, SPR_C_RED_LIGHT, SPR_I_ATOM, SPR_P_STAR_08, SPR_I_QUARK };
static int sTab, sFocus[TABS];
static float sScroll[TABS];
static int sRealm;
static double sTime;

static int auto_tab_has(void);
static int boost_tab_has(void) { return G.d.genLevels > 0 || boost_points_used(&G) > 0; }
static int tab_visible(int t) {
  Save *s = &G.s;
  switch (t) {
  case T_SKILL: return s->protonisesAll > 0 || s->cur[CUR_PROTONS].earnedAll > 0 || G.d.level >= 1 || s->cur[CUR_ATOMS].amount >= 10000;
  case T_PHOTON: return s->realmPhotons;
  case T_RAD: return s->radUnlocked;
  case T_PRESTIGE: return s->cur[CUR_ATOMS].earnedAll >= 1e8 || s->protonisesAll > 0;
  case T_BOOST: return boost_tab_has();
  case T_AUTO: return auto_tab_has();
  case T_QUARK: return s->quarks > 0 || G.d.achCount > 0;
  default: return 1;
  }
}
static int realm_visible(int r) { return r == REALM_ATOMS || (r == REALM_PHOTONS && G.s.realmPhotons) || (r == REALM_RADIATION && G.s.realmRadiation); }

/* ------------------------------------------------------------------ hit areas (touch) */
#define MAX_HITS 400
typedef struct { int id; float x, y, w, h; } Hit;
static Hit sHits[MAX_HITS], sHitsDraw[MAX_HITS];
static int sNHits, sNHitsDraw;
enum {
  H_TAB = 100, H_ATOM = 200, H_HIGGS, H_MENU_BTN, H_BUYMODE, H_BUYALL, H_SPLIT, H_REALM = 210, H_ROW = 1000, H_ROWL = 2000,
  H_ROWR = 3000, H_PHOTON = 4000, H_SKILL = 5000, H_ACH = 6000, H_MENU = 7000, H_YES = 7100, H_NO, H_BG, H_OK,
  H_CREDIT = 7200, H_HIDDEN = 7300, H_PANEL = 7400,
};
static void hit(int id, float x, float y, float w, float h) {
  if (sNHitsDraw < MAX_HITS) sHitsDraw[sNHitsDraw++] = (Hit){ id, x, y, w, h };
}
static int hit_at(float x, float y) {
  for (int i = sNHits - 1; i >= 0; i--) {
    const Hit *h = &sHits[i];
    if (x >= h->x && x < h->x + h->w && y >= h->y && y < h->y + h->h) return h->id;
  }
  return -1;
}

/* ------------------------------------------------------------------ rows of the list tabs */
enum {
  R_GEN, R_UPG, R_GATED, R_PHOTON, R_ROD, R_INJECT, R_RAD, R_PRESTIGE, R_BOOST, R_SPLIT, R_OD, R_COLLIDER,
  R_TOG_CLICK, R_TOG_PHCLICK, R_TOG_UPG, R_TOG_OFFLINE, R_TOG_BUY, R_QUARK, R_INFO,
};
typedef struct { int kind, arg; } Row;
#define MAX_ROWS 128
static Row sRows[MAX_ROWS];
static int sNRows;
static int sInject = 1; // 0: 10 %, 1: 50 %, 2: all electrons
static const double INJECT_F[3] = { 0.1, 0.5, 1.0 };

static void add_row(int k, int a) { if (sNRows < MAX_ROWS) sRows[sNRows++] = (Row){ k, a }; }

static int upg_cmp(const void *a, const void *b) {
  const UpgDef *x = &UPGS[((const Row *)a)->arg], *y = &UPGS[((const Row *)b)->arg];
  int ga = ((const Row *)a)->kind == R_GATED, gb = ((const Row *)b)->kind == R_GATED;
  if (ga != gb) return ga - gb;
  if (x->cur != y->cur) return x->cur - y->cur;
  return x->cost < y->cost ? -1 : x->cost > y->cost;
}

static int auto_tab_has(void) {
  if (eff_has(&G, ST_AUTO_CLICK, 0) || eff_has(&G, ST_AUTO_UPGRADE, 0) || has_feature(&G, FT_OFFLINE_PROGRESS)) return 1;
  if (G.s.photon[PH_AUTO_CLICKER] > 0) return 1;
  for (int i = 0; i < NGEN; i++) if (eff_has(&G, ST_AUTO_BUY, i + 1)) return 1;
  return 0;
}

static int gen_shown(int i) { // owned/unlocked generators and the next one as a teaser
  if (G.s.genUnlocked[i] || G.s.genCount[i] > 0) return 1;
  for (int k = 0; k < i; k++) if (!G.s.genUnlocked[k] && G.s.genCount[k] == 0) return 0;
  return 1;
}

static void build_rows(int t) {
  sNRows = 0;
  Save *s = &G.s;
  switch (t) {
  case T_GEN:
    for (int i = 0; i < NGEN; i++) if (gen_shown(i)) add_row(R_GEN, i);
    break;
  case T_UPG:
    for (int f = 0; f < NFAM; f++) {
      int u = -1;
      for (int k = FAMS[f].first; k < FAMS[f].first + FAMS[f].count; k++) if (!s->upg[k]) { u = k; break; }
      if (u < 0) continue;
      char r[80];
      if (upg_visible(&G, u)) add_row(R_UPG, u);
      else if (upg_gated(&G, u, r, sizeof r)) add_row(R_GATED, u);
    }
    qsort(sRows, sNRows, sizeof(Row), upg_cmp);
    break;
  case T_PHOTON:
    for (int p = 0; p < NPHOTON; p++) if (photon_visible(&G, p)) add_row(R_PHOTON, p);
    break;
  case T_RAD:
    add_row(R_ROD, 0);
    add_row(R_INJECT, 0);
    for (int r = 0; r < NRAD; r++) if (rad_visible(&G, r)) add_row(R_RAD, r);
    break;
  case T_PRESTIGE:
    add_row(R_PRESTIGE, 0);
    if (s->protonisesAll > 0 || s->electronizesAll > 0) add_row(R_PRESTIGE, 1);
    if (s->radUnlocked) add_row(R_PRESTIGE, 2);
    break;
  case T_BOOST:
    for (int c = 0; c < CUR_COUNT; c++) if (c == CUR_ATOMS || s->cur[c].earnedAll > 0 || s->boosts[c] > 0) add_row(R_BOOST, c);
    if (has_feature(&G, FT_BOOST_EVEN_SPLIT)) add_row(R_SPLIT, 0);
    if (has_feature(&G, FT_COLLIDER)) add_row(R_COLLIDER, 0);
    if (has_feature(&G, FT_OVERDRIVE))
      for (int i = 0; i < NGEN; i++) if (s->genCount[i] > 0) add_row(R_OD, i);
    break;
  case T_AUTO:
    if (eff_has(&G, ST_AUTO_CLICK, 0)) add_row(R_TOG_CLICK, 0);
    if (eff_has(&G, ST_AUTO_UPGRADE, 0)) add_row(R_TOG_UPG, 0);
    if (s->photon[PH_AUTO_CLICKER] > 0) add_row(R_TOG_PHCLICK, 0);
    if (has_feature(&G, FT_OFFLINE_PROGRESS)) add_row(R_TOG_OFFLINE, 0);
    for (int i = 0; i < NGEN; i++) if (eff_has(&G, ST_AUTO_BUY, i + 1)) add_row(R_TOG_BUY, i);
    break;
  case T_QUARK:
    for (int q = 0; q < NQUARK; q++) add_row(R_QUARK, q);
    break;
  }
}

static float row_h(int kind) {
  switch (kind) {
  case R_GEN: return 45;
  case R_UPG: case R_GATED: case R_PHOTON: case R_RAD: case R_QUARK: return 58;
  case R_PRESTIGE: return 128;
  case R_ROD: case R_INJECT: return 50;
  default: return 46;
  }
}

/* ------------------------------------------------------------------ sounds */
static const float PENTA[] = { 523.25f, 587.33f, 659.26f, 783.99f, 880.0f, 1046.5f, 1174.7f };
static void snd_click(void) { audio_tone(PENTA[(int)(game_rand(&G) * 7) % 7] * 0.5f, 0.09f, 0.10f, 0, 0); }
static void snd_buy(void) { audio_sfx("select_001"); }
static void snd_no(void) { audio_sfx("error_002"); }
static void snd_big(void) { audio_sfx("confirmation_002"); }
static void chord(float base) {
  audio_tone(base, 0.5f, 0.12f, 0, -0.3f);
  audio_tone(base * 1.25f, 0.5f, 0.10f, 0.07f, 0);
  audio_tone(base * 1.5f, 0.6f, 0.10f, 0.14f, 0.3f);
}

/* ------------------------------------------------------------------ actions */
static double buy_amount(int i) {
  static const double AM[3] = { 1, 10, 100 };
  if (S.buyMode == 3) {
    double m = gen_max_affordable(&G, i);
    return m >= 1 ? m : 1;
  }
  return AM[S.buyMode];
}
static const char *buy_label(void) {
  static const char *L[4] = { "×1", "×10", "×100", "Max" };
  return L[S.buyMode];
}

static void act_click_atom(void) {
  double before = G.s.cur[CUR_ATOMS].amount;
  game_click_atom(&G);
  double got = G.s.cur[CUR_ATOMS].amount - before;
  scene_atom_hit();
  float a = (float)(game_rand(&G) * 6.2832);
  scene_burst(ATOM_CX + cosf(a) * 40, ATOM_CY + sinf(a) * 40, RGBA(140, 190, 255, 255), 5, 260);
  char b[48];
  snprintf(b, sizeof b, "+%s", fn(got));
  scene_float(ATOM_CX, ATOM_CY - ATOM_R - 10, RGBA(200, 225, 255, 255), b);
  snd_click();
}

static float circle_sx(const Circle *c) { return PF_X + c->x * PF_W / G.fieldW; }
static float circle_sy(const Circle *c) { return PF_Y + c->y * PF_H / G.fieldH; }

static void act_photon(int idx) {
  if (idx < 0 || idx >= G.ncircles) return;
  Circle c = G.circles[idx];
  int cur = c.excited ? CUR_EXCITED : CUR_PHOTONS;
  double before = G.s.cur[cur].amount;
  if (!photon_click(&G, idx, 0)) return;
  float x = circle_sx(&c), y = circle_sy(&c);
  scene_burst(x, y, c.excited ? RGBA(255, 220, 110, 255) : RGBA(200, 140, 255, 255), c.excited ? 18 : 9, 240);
  char b[48];
  snprintf(b, sizeof b, "+%s", fn(G.s.cur[cur].amount - before));
  scene_float(x, y - 20, c.excited ? C_GOLD : RGBA(220, 180, 255, 255), b);
  audio_tone(c.excited ? 1318.5f : PENTA[(int)(game_rand(&G) * 7) % 7], 0.12f, 0.10f, 0, (x - 222) / 300);
}

static int photon_target(void) { // controller target: the circle closest to fading away
  int best = -1;
  double bl = -1;
  for (int i = 0; i < G.ncircles; i++) {
    double l = G.circles[i].life / G.circles[i].maxLife;
    if (G.circles[i].excited) l += 0.5; // excited photons first
    if (l > bl) { bl = l; best = i; }
  }
  return best;
}

static float sHiggsX = -1000, sHiggsY = -1000;
static void act_higgs(void) {
  if (G.higgsShownAt < 0) return;
  int pu = G.higgsPu;
  if (!higgs_collect(&G)) return;
  scene_burst(sHiggsX, sHiggsY, C_GOLD, 26, 320);
  chord(523.25f);
  toast(C_GOLD, SPR_C_HIGGS_BOSON, "Higgs-Boson: %s ×%s für %s", POWERUPS[pu].name, fn(POWERUPS[pu].multiplier * G.d.puEffMul),
        ftime(POWERUPS[pu].duration * G.d.puDurMul));
}

static void do_prestige(int layer) {
  int ok = 0;
  double gain = 0;
  if (layer == 0) { gain = G.d.protonGain; ok = game_protonize(&G); }
  else if (layer == 1) { gain = G.d.electronGain; ok = game_electronize(&G); }
  else ok = game_ionize(&G);
  if (!ok) { snd_no(); return; }
  static const char *N[3] = { "Protonisiert", "Elektronisiert", "Ionisiert" };
  if (layer < 2) toast(CUR_COL[layer == 0 ? CUR_PROTONS : CUR_ELECTRONS], layer == 0 ? SPR_C_PROTON : SPR_C_ELECTRON, "%s: +%s %s", N[layer],
                       fn(gain), layer == 0 ? "Protonen" : "Elektronen");
  else toast(C_ACC, SPR_I_IONIZE, "Ionisiert! Der Reaktor beginnt von vorn.");
  logf_("[prestige] %s, gewinn %s, nun P %s E %s, ionisiert %d", N[layer], fn(gain), fn(G.s.cur[CUR_PROTONS].amount),
        fn(G.s.cur[CUR_ELECTRONS].amount), G.s.ionizesAll);
  scene_burst(ATOM_CX, ATOM_CY, layer == 0 ? CUR_COL[1] : layer == 1 ? CUR_COL[2] : C_ACC, 60, 420);
  chord(392.0f);
  snd_big();
  app_save();
}

// row activation: dir 0 = cross / tap, -1/+1 = left/right
static int row_act(const Row *r, int dir) {
  Save *s = &G.s;
  switch (r->kind) {
  case R_GEN:
    if (dir) return 0;
    if (gen_buy(&G, r->arg, buy_amount(r->arg))) { snd_buy(); return 1; }
    snd_no();
    return 0;
  case R_UPG:
    if (dir) return 0;
    if (upg_buy(&G, r->arg)) { snd_buy(); scene_burst(700, 300, C_ACC, 8, 200); return 1; }
    snd_no();
    return 0;
  case R_PHOTON:
    if (dir) return 0;
    if (photon_buy(&G, r->arg)) { snd_buy(); return 1; }
    snd_no();
    return 0;
  case R_RAD:
    if (dir) return 0;
    if (rad_buy(&G, r->arg)) { snd_buy(); return 1; }
    snd_no();
    return 0;
  case R_QUARK:
    if (dir) return 0;
    if (s->quark[r->arg]) { if (quark_refund(&G, r->arg)) { snd_buy(); toast(C_DIM, SPR_I_QUARK, "%s zurückgegeben", QUARKS[r->arg].name); return 1; } }
    else if (quark_buy(&G, r->arg)) { snd_big(); return 1; }
    snd_no();
    return 0;
  case R_ROD:
    if (!dir) return 0;
    rad_set_rod(&G, floor(s->radRod * 20 + 0.5 + dir) / 20.0);
    snd_click();
    return 1;
  case R_INJECT:
    if (dir) { sInject = clampi(sInject + dir, 0, 2); snd_click(); return 1; }
    {
      double e = floor(s->cur[CUR_ELECTRONS].amount * INJECT_F[sInject]);
      if (e >= 1 && rad_inject(&G, e)) { snd_buy(); scene_burst(SC_X + SC_W / 2, SC_Y + 250, CUR_COL[CUR_ELECTRONS], 20, 260); return 1; }
    }
    snd_no();
    return 0;
  case R_BOOST:
    if (dir > 0) { if (boost_add(&G, r->arg)) { snd_click(); return 1; } snd_no(); return 0; }
    if (dir < 0) { if (boost_remove(&G, r->arg)) { snd_click(); return 1; } snd_no(); return 0; }
    if (has_feature(&G, FT_BOOST_ASSIGN_ALL)) { boost_assign_all(&G, r->arg); snd_buy(); return 1; }
    if (boost_add(&G, r->arg)) { snd_click(); return 1; }
    snd_no();
    return 0;
  case R_SPLIT:
    if (dir) return 0;
    boost_split_even(&G);
    snd_buy();
    return 1;
  case R_COLLIDER:
    if (dir) return 0;
    if (collider_inject(&G)) { snd_buy(); return 1; }
    snd_no();
    return 0;
  case R_OD:
    if (dir) return 0;
    if (overdrive_toggle(&G, r->arg)) { snd_buy(); return 1; }
    snd_no();
    return 0;
  case R_TOG_CLICK: if (dir) return 0; s->autoClick = !s->autoClick; snd_click(); return 1;
  case R_TOG_PHCLICK: if (dir) return 0; s->autoClickPhotons = !s->autoClickPhotons; snd_click(); return 1;
  case R_TOG_UPG: if (dir) return 0; s->autoUpgrade = !s->autoUpgrade; snd_click(); return 1;
  case R_TOG_OFFLINE: if (dir) return 0; s->offlineEnabled = !s->offlineEnabled; snd_click(); return 1;
  case R_TOG_BUY: if (dir) return 0; s->autoBuy[r->arg] = !s->autoBuy[r->arg]; snd_click(); return 1;
  }
  return 0;
}

static void next_tab(int d) {
  for (int k = 0; k < TABS; k++) {
    sTab = (sTab + d + TABS) % TABS;
    if (tab_visible(sTab)) break;
  }
  audio_sfx("select_001");
}
static void next_realm(void) {
  for (int k = 0; k < REALM_COUNT; k++) {
    sRealm = (sRealm + 1) % REALM_COUNT;
    if (realm_visible(sRealm)) break;
  }
  static const char *RL[REALM_COUNT] = { "atome", "photonen", "strahlung" };
  logf_("[reich] %s", RL[sRealm]);
  if (sRealm == REALM_PHOTONS && tab_visible(T_PHOTON)) sTab = T_PHOTON;
  else if (sRealm == REALM_RADIATION && tab_visible(T_RAD)) sTab = T_RAD;
  else if (sRealm == REALM_ATOMS && (sTab == T_PHOTON || sTab == T_RAD)) sTab = T_GEN;
  chord(659.26f);
}

/* ------------------------------------------------------------------ skill tree geometry */
static float sSkMinX, sSkMaxX, sSkMinY, sSkMaxY;
#define PX 452.0f
#define PW 500.0f
#define CT 104.0f
#define CB 506.0f
static void skill_pos(int k, float *x, float *y) {
  float fx = (SKILLS[k].x - sSkMinX) / (sSkMaxX - sSkMinX > 0.01f ? sSkMaxX - sSkMinX : 1);
  float fy = (SKILLS[k].y - sSkMinY) / (sSkMaxY - sSkMinY > 0.01f ? sSkMaxY - sSkMinY : 1);
  *x = PX + 34 + fx * (PW - 68);
  *y = CT + 22 + fy * 262;
}
static int skill_shown(int k) { // owned, or all requirements owned (the next ring of the tree)
  if (G.s.skill[k]) return 1;
  for (int r = 0; r < SKILLS[k].nreq; r++) if (!G.s.skill[SKILLS[k].req[r]]) return 0;
  return 1;
}
static void skill_nav(uint32_t dirb) {
  float dx = dirb & B_LEFT ? -1 : dirb & B_RIGHT ? 1 : 0, dy = dirb & B_UP ? -1 : dirb & B_DOWN ? 1 : 0;
  float x0, y0, best = 1e9f;
  int bk = -1;
  skill_pos(sFocus[T_SKILL], &x0, &y0);
  for (int k = 0; k < NSKILL; k++) {
    if (k == sFocus[T_SKILL] || !skill_shown(k)) continue;
    float x, y;
    skill_pos(k, &x, &y);
    float vx = x - x0, vy = y - y0, along = vx * dx + vy * dy;
    if (along <= 2) continue;
    float across = fabsf(vx * dy - vy * dx);
    float score = along + across * 2.2f;
    if (score < best) { best = score; bk = k; }
  }
  if (bk >= 0) { sFocus[T_SKILL] = bk; audio_tone(880, 0.04f, 0.05f, 0, 0); }
}

/* ------------------------------------------------------------------ input */
static uint32_t sPrevHeld, sPressed, sRepeat;
static double sRepeatT, sXHoldT, sHoldPrestige;
static void read_input(const Input *in, double dt) {
  uint32_t held = in->held;
  sPressed = held & ~sPrevHeld;
  sRepeat = sPressed;
  uint32_t nav = held & (B_UP | B_DOWN | B_LEFT | B_RIGHT);
  if (nav && nav == (sPrevHeld & (B_UP | B_DOWN | B_LEFT | B_RIGHT))) {
    sRepeatT += dt;
    if (sRepeatT > 0.36) { sRepeat |= nav; sRepeatT -= 0.09; }
  } else sRepeatT = 0;
  if ((held & B_CROSS) && (sPrevHeld & B_CROSS)) {
    sXHoldT += dt;
    if (sXHoldT > 0.42) { sRepeat |= B_CROSS; sXHoldT -= 0.08; }
  } else sXHoldT = 0;
  sPrevHeld = held;
}

static const char *MENU_ITEMS[] = { "Weiterspielen", "Musik", "Musik-Lautstärke", "Effekt-Lautstärke", "Bildrate",
                                    "Anzeige FPS/CPU/Akku", "Statistik", "Änderungen", "Credits", "Jetzt speichern",
                                    "Spielstand löschen" };
#define MI_COUNT 11
static void menu_label(int i, char *b, size_t n) {
  switch (i) {
  case 1:
    if (S.music == -2) snprintf(b, n, "Aus");
    else if (S.music == -1) snprintf(b, n, "Alle Stücke");
    else snprintf(b, n, "Stück %d", S.music + 1);
    break;
  case 2: snprintf(b, n, "%d %%", S.musicVol); break;
  case 3: snprintf(b, n, "%d %%", S.sfxVol); break;
  case 4: snprintf(b, n, "%d FPS", S.fps30 ? 30 : 60); break;
  case 5: snprintf(b, n, "%s", S.showStats ? "an" : "aus"); break;
  default: b[0] = 0;
  }
}
static void menu_change(int i, int dir) {
  switch (i) {
  case 0: if (!dir) sOverlay = OV_NONE; break;
  case 1: S.music = S.music + (dir ? dir : 1); if (S.music > 2) S.music = -2; if (S.music < -2) S.music = 2; break;
  case 2: S.musicVol = clampi(S.musicVol + (dir ? dir : 1) * 5, 0, 100); break;
  case 3: S.sfxVol = clampi(S.sfxVol + (dir ? dir : 1) * 5, 0, 100); break;
  case 4: S.fps30 = !S.fps30; logf_("[settings] bildrate %d FPS", app_target_fps()); break;
  case 5: S.showStats = !S.showStats; break;
  case 6: if (!dir) { sOverlay = OV_STATS; sOvT = 0; } break;
  case 7: if (!dir) { sOverlay = OV_CHANGELOG; sOvT = 0; ach_unlock(&G, ACH_CHANGELOG_MODAL_OPENER); } break;
  case 8: if (!dir) { sOverlay = OV_CREDITS; sOvT = 0; sCreditFocus = 0; } break;
  case 9: if (!dir) { app_save(); toast(C_GOOD, SPR_C_ATOM, "Gespeichert"); sOverlay = OV_NONE; } break;
  case 10: if (!dir) { sOverlay = OV_RESET; sOvT = 0; sResetFocus = 1; ach_unlock(&G, ACH_RESET_MODAL_OPENER); } break;
  }
  if (i >= 1 && i <= 5) { settings_apply(); settings_save(); }
  snd_click();
}

// links of the original's credits: viewing one counts for its achievement (the Vita has no browser to open)
static const struct { const char *name, *url; int ach; } LINKS[4] = {
  { "Webseite von Ayfri", "ayfri.com", ACH_WEBSITE_CLICK },
  { "Buy Me a Coffee (Kaffee spendieren)", "buymeacoffee.com/ayfri", ACH_COFFEE_CLICK },
  { "Discord des Spiels", "discord.ayfri.com", ACH_DISCORD_CLICK },
  { "Quelltext auf GitHub", "github.com/Ayfri/Atom-Clicker", ACH_GITHUB_CLICK },
};
static int sLinkShown = -1;

static void do_reset(void) {
  remove(sSavePath);
  game_new(&G, wall());
  G.fieldW = PF_W;
  G.fieldH = PF_H;
  sRealm = REALM_ATOMS;
  sTab = T_GEN;
  memset(sFocus, 0, sizeof sFocus);
  memset(sScroll, 0, sizeof sScroll);
  app_save();
  logf_("spielstand geloescht, neues spiel");
  toast(C_DIM, SPR_C_ATOM, "Neues Spiel");
}

static void overlay_keys(void) {
  uint32_t p = sPressed, r = sRepeat;
  switch (sOverlay) {
  case OV_MENU:
    if (r & B_UP) { sMenuFocus = (sMenuFocus + MI_COUNT - 1) % MI_COUNT; snd_click(); }
    if (r & B_DOWN) { sMenuFocus = (sMenuFocus + 1) % MI_COUNT; snd_click(); }
    if (r & B_LEFT) menu_change(sMenuFocus, -1);
    if (r & B_RIGHT) menu_change(sMenuFocus, 1);
    if (p & B_CROSS) menu_change(sMenuFocus, 0);
    if (p & (B_CIRCLE | B_START)) sOverlay = OV_NONE;
    break;
  case OV_STATS: case OV_CHANGELOG:
    if (p & (B_CIRCLE | B_CROSS | B_START)) sOverlay = OV_MENU;
    break;
  case OV_CREDITS:
    if (r & B_UP) sCreditFocus = (sCreditFocus + 3) % 4;
    if (r & B_DOWN) sCreditFocus = (sCreditFocus + 1) % 4;
    if (p & B_CROSS) { sLinkShown = sCreditFocus; ach_unlock(&G, LINKS[sCreditFocus].ach); snd_click(); }
    if (p & B_SQUARE) { ach_unlock(&G, ACH_HIDDEN_ATOM_CLICKED); chord(784); }
    if (p & (B_CIRCLE | B_START)) { sOverlay = OV_MENU; sLinkShown = -1; }
    break;
  case OV_RESET:
    if (r & (B_LEFT | B_RIGHT | B_UP | B_DOWN)) sResetFocus = !sResetFocus;
    if (p & B_CROSS) {
      if (sResetFocus == 0 && sOvT > 1.0) { do_reset(); sOverlay = OV_NONE; }
      else if (sResetFocus) sOverlay = OV_MENU;
    }
    if (p & (B_CIRCLE | B_START)) sOverlay = OV_MENU;
    break;
  case OV_OFFLINE: case OV_INTRO:
    if ((p & (B_CROSS | B_CIRCLE | B_START)) && sOvT > 0.4) {
      if (sOverlay == OV_INTRO && !S.seenIntro) { S.seenIntro = 1; settings_save(); }
      sOverlay = OV_NONE;
    }
    break;
  }
}

static void ensure_visible(int t) {
  // keeps the focused row inside the list area
  float y = 0, top = 0, bottom = 0;
  for (int i = 0; i < sNRows; i++) {
    float h = row_h(sRows[i].kind) + 6;
    if (i == sFocus[t]) { top = y; bottom = y + h; }
    y += h;
  }
  float view = CB - CT - 30;
  if (top < sScroll[t]) sScroll[t] = top;
  if (bottom > sScroll[t] + view) sScroll[t] = bottom - view;
  float maxs = y - view;
  if (sScroll[t] > maxs) sScroll[t] = maxs > 0 ? maxs : 0;
  if (sScroll[t] < 0) sScroll[t] = 0;
}

static void handle_buttons(double dt) {
  uint32_t p = sPressed, r = sRepeat;
  if (sOverlay != OV_NONE) { overlay_keys(); return; }
  if (p & B_START) { sOverlay = OV_MENU; sMenuFocus = 0; snd_click(); return; }
  if (p & B_L) next_tab(-1);
  if (p & B_R) next_tab(1);
  if (p & B_TRIANGLE) {
    int n = 0;
    for (int k = 0; k < REALM_COUNT; k++) n += realm_visible(k);
    if (n > 1) next_realm();
  }
  if (p & B_CIRCLE) act_higgs();
  if (p & B_SQUARE) {
    if (sRealm == REALM_ATOMS) act_click_atom();
    else if (sRealm == REALM_PHOTONS) act_photon(photon_target());
    else act_click_atom(); // the reactor view keeps the atom button working
  }
  int t = sTab;
  if (t == T_SKILL) {
    if (r & (B_UP | B_DOWN | B_LEFT | B_RIGHT)) skill_nav(r);
    if (p & B_CROSS) {
      int k = sFocus[T_SKILL];
      if (skill_buy(&G, k)) { snd_big(); toast(C_ACC, SPR_P_MAGIC_03, "Fertigkeit: %s", SKILLS[k].name); }
      else snd_no();
    }
    return;
  }
  if (t == T_ACH) {
    int f = sFocus[T_ACH];
    if (r & B_LEFT) f--;
    if (r & B_RIGHT) f++;
    if (r & B_UP) f -= 17;
    if (r & B_DOWN) f += 17;
    sFocus[T_ACH] = clampi(f, 0, NACH - 1);
    return;
  }
  if (p & B_SELECT) {
    if (t == T_GEN) { S.buyMode = (S.buyMode + 1) % 4; settings_save(); snd_click(); }
    else if (t == T_UPG) { int n = upg_buy_all(&G, -1); if (n) { snd_buy(); toast(C_ACC, SPR_I_OVERDRIVE, "%d Upgrades gekauft", n); } else snd_no(); }
  }
  build_rows(t);
  if (!sNRows) return;
  int f = clampi(sFocus[t], 0, sNRows - 1);
  if (r & B_UP) f = (f + sNRows - 1) % sNRows;
  if (r & B_DOWN) f = (f + 1) % sNRows;
  sFocus[t] = f;
  Row row = sRows[f];
  if (r & B_LEFT) row_act(&row, -1);
  if (r & B_RIGHT) row_act(&row, 1);
  if (row.kind == R_PRESTIGE) {
    if (sPrevHeld & B_CROSS) {
      sHoldPrestige += dt;
      if (sHoldPrestige >= 1.2) { do_prestige(row.arg); sHoldPrestige = -10; }
    } else sHoldPrestige = 0;
  } else if (r & B_CROSS) row_act(&row, 0);
  if (r & (B_UP | B_DOWN)) ensure_visible(t);
}

/* ------------------------------------------------------------------ touch */
static int sTouchPrev, sTouchId = -1, sTouchDrag;
static float sTouchX0, sTouchY0, sTouchLastY, sTouchHoldT;
static void touch_tap(int id) {
  if (sOverlay != OV_NONE) {
    switch (sOverlay) {
    case OV_MENU:
      if (id >= H_MENU && id < H_MENU + MI_COUNT) { sMenuFocus = id - H_MENU; menu_change(sMenuFocus, 0); }
      else if (id == H_BG) sOverlay = OV_NONE;
      break;
    case OV_CREDITS:
      if (id >= H_CREDIT && id < H_CREDIT + 4) { sCreditFocus = id - H_CREDIT; sLinkShown = sCreditFocus; ach_unlock(&G, LINKS[sCreditFocus].ach); }
      else if (id == H_HIDDEN) { ach_unlock(&G, ACH_HIDDEN_ATOM_CLICKED); chord(784); }
      else if (id == H_BG || id == H_OK) { sOverlay = OV_MENU; sLinkShown = -1; }
      break;
    case OV_RESET:
      if (id == H_YES && sOvT > 1.0) { do_reset(); sOverlay = OV_NONE; }
      else if (id == H_NO || id == H_BG) sOverlay = OV_MENU;
      break;
    case OV_STATS: case OV_CHANGELOG: if (id == H_BG || id == H_OK) sOverlay = OV_MENU; break;
    case OV_OFFLINE: case OV_INTRO:
      if (sOvT > 0.4) {
        if (sOverlay == OV_INTRO && !S.seenIntro) { S.seenIntro = 1; settings_save(); }
        sOverlay = OV_NONE;
      }
      break;
    }
    return;
  }
  if (id >= H_TAB && id < H_TAB + TABS) { sTab = id - H_TAB; audio_sfx("select_001"); return; }
  if (id >= H_REALM && id < H_REALM + REALM_COUNT) { if (sRealm != id - H_REALM) { sRealm = (id - H_REALM + REALM_COUNT - 1) % REALM_COUNT; next_realm(); } return; }
  if (id == H_MENU_BTN) { sOverlay = OV_MENU; sMenuFocus = 0; return; }
  if (id == H_BUYMODE) { S.buyMode = (S.buyMode + 1) % 4; settings_save(); snd_click(); return; }
  if (id == H_BUYALL) { int n = upg_buy_all(&G, -1); if (n) { snd_buy(); toast(C_ACC, SPR_I_OVERDRIVE, "%d Upgrades gekauft", n); } else snd_no(); return; }
  if (id >= H_SKILL && id < H_SKILL + NSKILL) {
    int k = id - H_SKILL;
    if (sFocus[T_SKILL] == k) {
      if (skill_buy(&G, k)) { snd_big(); toast(C_ACC, SPR_P_MAGIC_03, "Fertigkeit: %s", SKILLS[k].name); }
      else snd_no();
    } else { sFocus[T_SKILL] = k; audio_tone(880, 0.04f, 0.05f, 0, 0); }
    return;
  }
  if (id >= H_ACH && id < H_ACH + NACH) { sFocus[T_ACH] = id - H_ACH; return; }
  build_rows(sTab);
  if (id >= H_ROW && id < H_ROW + sNRows) {
    sFocus[sTab] = id - H_ROW;
    if (sRows[id - H_ROW].kind != R_PRESTIGE) row_act(&sRows[id - H_ROW], 0);
    return;
  }
  if (id >= H_ROWL && id < H_ROWL + sNRows) { sFocus[sTab] = id - H_ROWL; row_act(&sRows[id - H_ROWL], -1); return; }
  if (id >= H_ROWR && id < H_ROWR + sNRows) { sFocus[sTab] = id - H_ROWR; row_act(&sRows[id - H_ROWR], 1); return; }
}

static void handle_touch(const Input *in, double dt) {
  int down = in->touch, pressed = down && !sTouchPrev, released = !down && sTouchPrev;
  sTouchPrev = down;
  if (pressed) {
    sTouchX0 = in->tx;
    sTouchY0 = sTouchLastY = in->ty;
    sTouchDrag = 0;
    sTouchHoldT = 0;
    sTouchId = hit_at(in->tx, in->ty);
    // the scene reacts at once (clicking must feel instant)
    if (sOverlay == OV_NONE) {
      if (sTouchId == H_HIGGS) { act_higgs(); sTouchId = -1; return; }
      if (sTouchId >= H_PHOTON && sTouchId < H_PHOTON + MAX_CIRCLES) { act_photon(sTouchId - H_PHOTON); sTouchId = -1; return; }
      if (sTouchId == H_ATOM) { act_click_atom(); sTouchId = -1; return; }
    }
    return;
  }
  if (down) {
    // hover collection: a finger dragged over the Photon field collects what it touches
    if (sOverlay == OV_NONE && sRealm == REALM_PHOTONS && has_feature(&G, FT_HOVER_COLLECTION)) {
      int id = hit_at(in->tx, in->ty);
      if (id >= H_PHOTON && id < H_PHOTON + MAX_CIRCLES) act_photon(id - H_PHOTON);
    }
    if (sTouchId < 0) return;
    float dy = in->ty - sTouchLastY;
    if (!sTouchDrag && (fabsf(in->ty - sTouchY0) > 14 || fabsf(in->tx - sTouchX0) > 18) && in->tx > PX) sTouchDrag = 1;
    if (sTouchDrag && sOverlay == OV_NONE && sTab != T_SKILL && sTab != T_ACH) {
      sScroll[sTab] -= dy;
      if (sScroll[sTab] < 0) sScroll[sTab] = 0;
    }
    sTouchLastY = in->ty;
    if (!sTouchDrag && sOverlay == OV_NONE) {
      // holding a prestige card performs it; holding a buy row repeats the purchase
      build_rows(sTab);
      if (sTouchId >= H_ROW && sTouchId < H_ROW + sNRows) {
        Row row = sRows[sTouchId - H_ROW];
        sTouchHoldT += (float)dt;
        if (row.kind == R_PRESTIGE) {
          sFocus[sTab] = sTouchId - H_ROW;
          sHoldPrestige = sTouchHoldT;
          if (sTouchHoldT >= 1.2f) { do_prestige(row.arg); sTouchId = -1; sHoldPrestige = 0; }
        } else if (sTouchHoldT > 0.5f && (row.kind == R_GEN || row.kind == R_UPG || row.kind == R_PHOTON || row.kind == R_RAD)) {
          sTouchHoldT -= 0.09f;
          row_act(&row, 0);
          sTouchDrag = 2; // no extra purchase on release
        }
      }
    }
    return;
  }
  if (released) {
    if (sTouchId >= 0 && !sTouchDrag) {
      int id = hit_at(sTouchX0, sTouchY0);
      if (id == sTouchId) touch_tap(id);
    }
    sTouchId = -1;
    if (sOverlay == OV_NONE) sHoldPrestige = 0;
  }
}

/* ------------------------------------------------------------------ drawing helpers */
static void card(float x, float y, float w, float h, uint32_t c) {
  d_rrect(x + 2, y + 4, w, h, 12, RGBA(0, 0, 0, 70));
  d_rrect(x, y, w, h, 12, c);
  d_rrect_line(x, y, w, h, 12, 1.2f, C_LINE);
}
static void bar(float x, float y, float w, float h, float f, uint32_t c) {
  d_rrect(x, y, w, h, h / 2, RGBA(20, 12, 40, 220));
  if (f > 1) f = 1;
  if (f > 0.004f) d_rrect(x, y, w * f < h ? h : w * f, h, h / 2, c);
}
// text with button glyphs: "[x]" "[o]" "[t]" "[s]" become drawn buttons
static float rich(int font, float x, float y, int align, uint32_t c, const char *str, int draw) {
  float w = 0, r = font_height(font) * 0.42f;
  const char *p = str;
  char seg[200];
  if (draw && align != AL_LEFT) { float tw = rich(font, 0, 0, AL_LEFT, c, str, 0); x -= align == AL_CENTER ? tw / 2 : tw; }
  while (*p) {
    const char *q = strchr(p, '[');
    if (q && q[1] && q[2] == ']') {
      size_t n = (size_t)(q - p) < sizeof seg - 1 ? (size_t)(q - p) : sizeof seg - 1;
      memcpy(seg, p, n);
      seg[n] = 0;
      if (n) w += draw ? d_text(font, x + w, y, AL_LEFT, c, seg) : text_width(font, seg);
      if (draw) d_button(q[1], x + w + r + 1, y + font_height(font) * 0.55f, r);
      w += 2 * r + 4;
      p = q + 3;
    } else {
      w += draw ? d_text(font, x + w, y, AL_LEFT, c, p) : text_width(font, p);
      break;
    }
  }
  return w;
}
// draws s in the largest font from the chain that fits into maxw
static float d_fit(int font, float x, float y, int al, uint32_t col, const char *s, float maxw) {
  static const int CHAIN[] = { F_TITLE, F_NUML, F_BIG, F_NUMM, F_HEAD, F_NUM, F_BODY, F_SMALL, F_TINY };
  int k = 0;
  while (k < 9 && CHAIN[k] != font) k++;
  int f = font;
  for (; k < 9; k++) {
    f = CHAIN[k];
    if (text_width(f, s) <= maxw) break;
  }
  return d_text(f, x, y + (font_height(font) - font_height(f)) * 0.5f, al, col, s);
}
// wraps text into up to maxLines lines of width w; returns the number of lines drawn
static int d_wrap(int font, float x, float y, float w, uint32_t c, const char *s, int maxLines) {
  char line[256];
  int lines = 0;
  const char *p = s;
  float lh = font_height(font) + 2;
  while (*p && lines < maxLines) {
    size_t best = 0, n = 0;
    while (p[n]) {
      size_t m = n;
      while (p[m] && p[m] != ' ') m++;
      if (m >= sizeof line) break;
      memcpy(line, p, m);
      line[m] = 0;
      if (text_width(font, line) > w && best) break;
      best = m;
      if (!p[m]) break;
      n = m + 1;
    }
    if (!best) best = strlen(p) < sizeof line - 1 ? strlen(p) : sizeof line - 1;
    memcpy(line, p, best);
    line[best] = 0;
    if (lines == maxLines - 1 && p[best]) { // last line: cut with an ellipsis
      while (best > 0 && text_width(font, line) + text_width(font, "…") > w) line[--best] = 0;
      strcat(line, "…");
    }
    d_text(font, x, y + lines * lh, AL_LEFT, c, line);
    lines++;
    p += best;
    while (*p == ' ') p++;
  }
  return lines;
}
static void cost_text(float x, float y, int al, int cur, double cost, int afford) {
  char b[64];
  snprintf(b, sizeof b, "%s", fn(cost));
  float w = text_width(F_NUM, b);
  float x0 = al == AL_RIGHT ? x - w - 24 : x;
  d_sprite(CUR_SPR[cur], x0 + 9, y + 11, 20, 20, 0, RGBA(255, 255, 255, 255));
  d_text(F_NUM, x0 + 22, y, AL_LEFT, afford ? C_GOOD : C_BAD, b);
}
static int upg_spr(const UpgDef *u) {
  if (u->icon >= IC_MOLECULE && u->icon <= IC_BLACKHOLE) return GEN_SPR[u->icon - IC_MOLECULE];
  switch (u->icon) {
  case IC_PROTON: return SPR_C_PROTON;
  case IC_ELECTRON: return SPR_C_ELECTRON;
  case IC_PHOTON: return SPR_C_PHOTON;
  case IC_EXCITEDPHOTON: return SPR_C_EXCITED_PHOTON;
  case IC_HIGGSBOSON: return SPR_C_HIGGS_BOSON;
  case IC_WHITELIGHT: return SPR_I_WHITELIGHT;
  case IC_OVERDRIVE: return SPR_I_OVERDRIVE;
  case IC_LEVEL: case IC_TRENDINGUP: case IC_UPGRADE: return SPR_I_OVERDRIVE;
  case IC_TROPHY: return SPR_P_STAR_08;
  case IC_STABILITYFIELD: return SPR_P_CIRCLE_02;
  case IC_CLICK: case IC_ATOM: return SPR_C_ATOM;
  case IC_RADIATION: return SPR_C_DECAY_EVENTS;
  case IC_COLLIDER: return SPR_P_TWIRL_01;
  case IC_GENERATOR: return SPR_G_MOLECULE;
  default: return CUR_SPR[u->cur];
  }
}
static uint32_t upg_tint(const UpgDef *u) {
  if (u->icon >= IC_MOLECULE && u->icon <= IC_BLACKHOLE) return RGBA(255, 255, 255, 255);
  switch (u->icon) {
  case IC_LEVEL: case IC_TRENDINGUP: case IC_UPGRADE: return RGBA(190, 255, 190, 255);
  case IC_STABILITYFIELD: return RGBA(140, 220, 255, 255);
  case IC_TROPHY: return C_GOLD;
  case IC_COLLIDER: return RGBA(150, 200, 255, 255);
  default: return RGBA(255, 255, 255, 255);
  }
}

/* ------------------------------------------------------------------ header */
static void draw_header(void) {
  d_grad(0, 0, SCREEN_W, 50, RGBA(34, 18, 62, 255), RGBA(26, 14, 48, 255));
  d_line(0, 50, SCREEN_W, 50, 1, C_LINE);
  float x = 12;
  if (G.d.level > 0 || has_feature(&G, FT_LEVELS)) {
    char b[48];
    snprintf(b, sizeof b, "Stufe %d", G.d.level);
    d_text(F_HEAD, x, 4, AL_LEFT, RGBA(190, 255, 190, 255), b);
    float f = G.d.nextLevelXP > 0 && isfinite(G.d.nextLevelXP) ? (float)(G.d.levelXP / G.d.nextLevelXP) : 1;
    bar(x, 34, 120, 8, f, RGBA(120, 235, 150, 255));
    x += 150;
  }
  for (int c = CUR_PROTONS; c < CUR_COUNT; c++) {
    if (G.s.cur[c].earnedAll <= 0 && G.s.cur[c].amount <= 0) continue;
    d_sprite(CUR_SPR[c], x + 13, 25, 26, 26, 0, RGBA(255, 255, 255, 255));
    float w = d_fit(F_NUMM, x + 30, 10, AL_LEFT, CUR_COL[c], fn(G.s.cur[c].amount), 110);
    x += 30 + w + 22;
  }
  if (G.s.quarks > 0 || G.d.achCount > 0) {
    d_sprite(SPR_I_QUARK, x + 13, 25, 24, 24, 0, RGBA(230, 200, 255, 255));
    float w = d_text(F_NUMM, x + 30, 10, AL_LEFT, RGBA(230, 200, 255, 255), fint(G.s.quarks));
    x += 30 + w + 22;
  }
  // power-ups
  float rx = SCREEN_W - 96;
  for (int i = 0; i < G.s.npu && i < 6; i++) {
    const ActivePowerUp *p = &G.s.pu[i];
    float left = (float)((p->start + p->dur - G.now) / p->dur);
    d_sprite(SPR_C_HIGGS_BOSON, rx - i * 34, 25, 24, 24, 0, RGBA(255, 255, 255, 255));
    d_arc(rx - i * 34, 25, 15, 15, -1.5708f, -1.5708f + left * 6.2832f, 2, C_GOLD, 24);
  }
  // menu button
  d_rrect(SCREEN_W - 70, 9, 60, 32, 10, C_CARD2);
  d_text(F_SMALL, SCREEN_W - 40, 14, AL_CENTER, C_DIM, "Menü");
  hit(H_MENU_BTN, SCREEN_W - 74, 0, 74, 50);
}

/* ------------------------------------------------------------------ scene (left) */
static void draw_scene(void) {
  scene_draw_bg(sRealm, sTime);
  char b[96];
  if (sRealm == REALM_ATOMS) {
    scene_draw_atom(&G, sTime);
    hit(H_ATOM, ATOM_CX - ATOM_R * 1.1f, ATOM_CY - ATOM_R * 1.1f, ATOM_R * 2.2f, ATOM_R * 2.2f);
    d_fit(F_NUML, ATOM_CX, SC_Y + 14, AL_CENTER, C_TEXT, fn(G.s.cur[CUR_ATOMS].amount), SC_W - 40);
    snprintf(b, sizeof b, "Atome  ·  %s pro Sekunde", fn(G.d.aps));
    d_text(F_BODY, ATOM_CX, SC_Y + 70, AL_CENTER, C_DIM, b);
    snprintf(b, sizeof b, "Klick: +%s", fn(G.d.clickPower));
    d_text(F_SMALL, ATOM_CX, SC_Y + 96, AL_CENTER, C_FAINT, b);
    if (has_feature(&G, FT_STABILITY_FIELD)) {
      snprintf(b, sizeof b, "Stabilitätsfeld ×%s", fn(G.d.stability));
      d_text(F_SMALL, ATOM_CX, ATOM_CY + ATOM_R + 34, AL_CENTER, RGBA(150, 220, 255, 255), b);
    }
    if (G.s.clicksAll < 300) rich(F_SMALL, ATOM_CX, SC_Y + SC_H - 62, AL_CENTER, C_FAINT, "[s] oder antippen: Atom klicken", 1);
  } else if (sRealm == REALM_PHOTONS) {
    int sel = photon_target();
    scene_draw_photons(&G, sTime, sel);
    for (int i = 0; i < G.ncircles; i++) {
      float x = circle_sx(&G.circles[i]), y = circle_sy(&G.circles[i]), r = G.circles[i].size * 0.6f + 6;
      hit(H_PHOTON + i, x - r, y - r, 2 * r, 2 * r);
    }
    d_sprite(SPR_C_PHOTON, SC_X + 60, SC_Y + 36, 30, 30, 0, RGBA(255, 255, 255, 255));
    d_fit(F_NUMM, SC_X + 80, SC_Y + 20, AL_LEFT, CUR_COL[CUR_PHOTONS], fn(G.s.cur[CUR_PHOTONS].amount), 130);
    d_sprite(SPR_C_EXCITED_PHOTON, SC_X + 250, SC_Y + 36, 30, 30, 0, RGBA(255, 255, 255, 255));
    d_fit(F_NUMM, SC_X + 270, SC_Y + 20, AL_LEFT, CUR_COL[CUR_EXCITED], fn(G.s.cur[CUR_EXCITED].amount), 130);
    d_text(F_SMALL, ATOM_CX, SC_Y + 62, AL_CENTER, C_DIM, "Photonenreich: Photonen einsammeln, bevor sie verblassen");
    rich(F_SMALL, ATOM_CX, SC_Y + SC_H - 62, AL_CENTER, C_FAINT, "[s] markiertes Photon  ·  antippen", 1);
  } else {
    scene_draw_reactor(&G, sTime);
    snprintf(b, sizeof b, "×%s Produktion", fn(G.d.radMult));
    d_fit(F_NUML, ATOM_CX, SC_Y + 10, AL_CENTER, RGBA(170, 255, 170, 255), b, SC_W - 30);
    snprintf(b, sizeof b, "%s / %s Zerfälle pro Minute", fint(G.d.radCpm), fint(G.d.radMaxCpm));
    d_text(F_BODY, ATOM_CX, SC_Y + 66, AL_CENTER, C_DIM, b);
    snprintf(b, sizeof b, "Masse %s  ·  Steuerstab %d %%  ·  Abbrand %s %%/s", fn(G.s.radMass), (int)(G.s.radRod * 100 + 0.5),
             fn(G.d.radDecayPct * 100));
    d_text(F_SMALL, ATOM_CX, SC_Y + 412, AL_CENTER, C_DIM, b);
  }
  scene_draw_higgs(&G, sTime, &sHiggsX, &sHiggsY);
  if (sHiggsX > -999) {
    hit(H_HIGGS, sHiggsX - 44, sHiggsY - 44, 88, 88);
    rich(F_SMALL, sHiggsX, sHiggsY + 40, AL_CENTER, C_GOLD, "[o]", 1);
  }
  // realm switch
  int n = 0;
  for (int k = 0; k < REALM_COUNT; k++) n += realm_visible(k);
  if (n > 1) {
    static const char *RN[REALM_COUNT] = { "Atome", "Photonen", "Strahlung" };
    float w = 118, x0 = ATOM_CX - (n * w + (n - 1) * 6) / 2 + 14, y = SC_Y + SC_H - 36;
    d_button('t', x0 - 18, y + 14, 11);
    for (int k = 0, i = 0; k < REALM_COUNT; k++) {
      if (!realm_visible(k)) continue;
      float x = x0 + i * (w + 6);
      d_rrect(x, y, w, 28, 10, k == sRealm ? RGBA(120, 80, 200, 255) : RGBA(40, 24, 70, 220));
      d_text(F_SMALL, x + w / 2, y + 4, AL_CENTER, k == sRealm ? C_TEXT : C_DIM, RN[k]);
      hit(H_REALM + k, x, y, w, 28);
      i++;
    }
  }
}

/* ------------------------------------------------------------------ rows */
static void draw_row(const Row *r, int idx, float x, float y, float w, float h, int focus) {
  Save *s = &G.s;
  char b[200];
  uint32_t bg = focus ? C_CARD2 : C_CARD;
  card(x, y, w, h, bg);
  if (focus) d_rrect_line(x - 2, y - 2, w + 4, h + 4, 13, 2.2f, C_ACC);
  hit(H_ROW + idx, x, y, w, h);
  switch (r->kind) {
  case R_GEN: {
    int i = r->arg;
    int known = s->genUnlocked[i] || s->genCount[i] > 0;
    double am = buy_amount(i), c = gen_cost(&G, i, am);
    int afford = s->cur[CUR_ATOMS].amount >= c;
    d_sprite(GEN_SPR[i], x + 24, y + h / 2, 34, 34, 0, known ? RGBA(255, 255, 255, 255) : RGBA(90, 80, 120, 255));
    if (!known) {
      d_text(F_HEAD, x + 50, y + 9, AL_LEFT, C_FAINT, "???");
      cost_text(x + w - 12, y + 12, AL_RIGHT, CUR_ATOMS, c, afford);
      break;
    }
    snprintf(b, sizeof b, "%s", GENS[i].name);
    d_text(F_BODY, x + 50, y + 3, AL_LEFT, C_TEXT, b);
    snprintf(b, sizeof b, "%d", s->genCount[i]);
    d_text(F_NUM, x + 50 + text_width(F_BODY, GENS[i].name) + 10, y + 3, AL_LEFT, C_ACC, b);
    snprintf(b, sizeof b, "+%s/s  ·  Stufe %d", fn(G.d.prod[i] * (s->boosts[CUR_ATOMS] * 0.1 + 1)), s->genCount[i] / 100);
    d_text(F_TINY, x + 50, y + 26, AL_LEFT, C_DIM, b);
    bar(x + 50 + text_width(F_TINY, b) + 8, y + 31, 60, 5, (s->genCount[i] % 100) / 100.0f, RGBA(140, 110, 230, 255));
    if (S.buyMode == 3) snprintf(b, sizeof b, "×%s", fint(am));
    else snprintf(b, sizeof b, "%s", buy_label());
    d_text(F_TINY, x + w - 12, y + 26, AL_RIGHT, C_FAINT, b);
    cost_text(x + w - 12, y + 3, AL_RIGHT, CUR_ATOMS, c, afford);
    if (G.d.autoBuyInterval[i] > 0) d_sprite(SPR_I_ATOM, x + 8, y + 8, 12, 12, 0, RGBA(150, 255, 150, 220));
    if (s->odActive[i]) d_sprite(SPR_I_OVERDRIVE, x + 40, y + 8, 14, 14, 0, RGBA(255, 255, 255, 255));
    break;
  }
  case R_UPG: case R_GATED: {
    const UpgDef *u = &UPGS[r->arg];
    int gated = r->kind == R_GATED, afford = !gated && s->cur[u->cur].amount >= u->cost;
    d_sprite(upg_spr(u), x + 25, y + h / 2, 32, 32, 0, gated ? RGBA(110, 100, 140, 255) : upg_tint(u));
    d_fit(F_BODY, x + 50, y + 4, AL_LEFT, gated ? C_FAINT : C_TEXT, u->name, w - 200);
    if (gated) {
      char reason[96];
      upg_gated(&G, r->arg, reason, sizeof reason);
      d_wrap(F_TINY, x + 50, y + 30, w - 66, C_FAINT, reason, 2);
      d_text(F_SMALL, x + w - 12, y + 6, AL_RIGHT, C_FAINT, "gesperrt");
    } else {
      d_wrap(F_TINY, x + 50, y + 28, w - 66, C_DIM, u->desc, 2);
      cost_text(x + w - 12, y + 4, AL_RIGHT, u->cur, u->cost, afford);
    }
    break;
  }
  case R_PHOTON: {
    const PhotonDef *p = &PHOTONS[r->arg];
    int l = s->photon[r->arg], maxed = l >= p->maxLevel, cur = p->excited ? CUR_EXCITED : CUR_PHOTONS;
    double c = photon_cost(r->arg, l);
    d_sprite(CUR_SPR[cur], x + 25, y + h / 2, 32, 32, 0, RGBA(255, 255, 255, 255));
    d_fit(F_BODY, x + 50, y + 4, AL_LEFT, C_TEXT, p->name, w - 260);
    snprintf(b, sizeof b, "%d/%d", l, p->maxLevel);
    d_text(F_SMALL, x + w - 150, y + 6, AL_RIGHT, C_ACC, b);
    d_wrap(F_TINY, x + 50, y + 28, w - 66, C_DIM, p->desc[maxed ? p->maxLevel - 1 : l], 2);
    if (maxed) d_text(F_SMALL, x + w - 12, y + 6, AL_RIGHT, C_GOOD, "max");
    else cost_text(x + w - 12, y + 4, AL_RIGHT, cur, c, s->cur[cur].amount >= c);
    break;
  }
  case R_RAD: {
    const RadDef *p = &RADS[r->arg];
    int l = s->rad[r->arg], maxed = l >= p->maxLevel;
    double c = rad_cost(r->arg, l);
    d_sprite(SPR_C_DECAY_EVENTS, x + 25, y + h / 2, 32, 32, 0, RGBA(255, 255, 255, 255));
    d_fit(F_BODY, x + 50, y + 4, AL_LEFT, C_TEXT, p->name, w - 260);
    snprintf(b, sizeof b, "%d/%d", l, p->maxLevel);
    d_text(F_SMALL, x + w - 150, y + 6, AL_RIGHT, C_ACC, b);
    d_wrap(F_TINY, x + 50, y + 28, w - 66, C_DIM, p->desc[maxed ? p->maxLevel - 1 : l], 2);
    if (maxed) d_text(F_SMALL, x + w - 12, y + 6, AL_RIGHT, C_GOOD, "max");
    else cost_text(x + w - 12, y + 4, AL_RIGHT, CUR_ELECTRONS, c, s->cur[CUR_ELECTRONS].amount >= c);
    break;
  }
  case R_ROD: {
    d_text(F_BODY, x + 14, y + 4, AL_LEFT, C_TEXT, "Steuerstab");
    d_text(F_TINY, x + 14, y + 28, AL_LEFT, C_DIM, "höher = mehr Leistung, aber mehr Abbrand");
    float bx = x + w - 230;
    d_text(F_BODY, bx - 6, y + 12, AL_RIGHT, C_ACC, "◀");
    bar(bx + 6, y + 20, 170, 10, (float)s->radRod, RGBA(150, 255, 170, 255));
    snprintf(b, sizeof b, "%d %%", (int)(s->radRod * 100 + 0.5));
    d_text(F_SMALL, bx + 91, y + 1, AL_CENTER, C_TEXT, b);
    d_text(F_BODY, bx + 184, y + 12, AL_LEFT, C_ACC, "▶");
    hit(H_ROWL + idx, bx - 30, y, 44, h);
    hit(H_ROWR + idx, bx + 176, y, 44, h);
    break;
  }
  case R_INJECT: {
    double e = floor(s->cur[CUR_ELECTRONS].amount * INJECT_F[sInject]);
    rich(F_BODY, x + 14, y + 4, AL_LEFT, C_TEXT, "[x] Elektronen einspeisen", 1);
    snprintf(b, sizeof b, "%s Elektronen → +%s Masse", fn(e), fn(e * G.d.radMassPerElectron));
    d_text(F_TINY, x + 14, y + 28, AL_LEFT, C_DIM, b);
    static const char *P[3] = { "10 %", "50 %", "alle" };
    float bx = x + w - 200;
    for (int k = 0; k < 3; k++) {
      d_rrect(bx + k * 62, y + 11, 56, 28, 8, k == sInject ? RGBA(90, 200, 120, 255) : RGBA(40, 24, 70, 255));
      d_text(F_SMALL, bx + k * 62 + 28, y + 14, AL_CENTER, C_TEXT, P[k]);
    }
    hit(H_ROWL + idx, bx - 4, y, 60, h);
    hit(H_ROWR + idx, bx + 120, y, 64, h);
    break;
  }
  case R_PRESTIGE: {
    int L = r->arg;
    static const char *T[3] = { "Protonisieren", "Elektronisieren", "Ionisieren" };
    static const int SP[3] = { SPR_I_PROTONISE, SPR_I_ELECTRONIZE, SPR_I_IONIZE };
    uint32_t col = L == 0 ? CUR_COL[CUR_PROTONS] : L == 1 ? CUR_COL[CUR_ELECTRONS] : C_ACC;
    d_sprite(SP[L], x + 30, y + 30, 38, 38, 0, col);
    d_text(F_HEAD, x + 60, y + 8, AL_LEFT, col, T[L]);
    int ready = 0;
    if (L == 0) {
      ready = G.d.protonGain >= 1;
      snprintf(b, sizeof b, ready ? "+%s Protonen" : "ab 1 Mrd. Atome", fn(G.d.protonGain));
      d_text(F_NUM, x + w - 14, y + 10, AL_RIGHT, ready ? C_GOOD : C_FAINT, b);
      d_wrap(F_TINY, x + 18, y + 56, w - 36, C_DIM, "Setzt Atome, Generatoren und Atom-Upgrades zurück. Protonen kaufen Fertigkeiten und Protonen-Upgrades.", 2);
    } else if (L == 1) {
      ready = G.d.electronGain >= 1;
      snprintf(b, sizeof b, ready ? "+%s Elektronen" : "ab 1 Mrd. Protonen", fn(G.d.electronGain));
      d_text(F_NUM, x + w - 14, y + 10, AL_RIGHT, ready ? C_GOOD : C_FAINT, b);
      d_wrap(F_TINY, x + 18, y + 56, w - 36, C_DIM, "Setzt zusätzlich Protonen und Protonen-Upgrades zurück. Elektronen kaufen Elektronen-Upgrades und speisen den Reaktor.", 2);
    } else {
      double need = game_ionize_cpm(&G), hold = game_ionize_hold(&G);
      ready = game_ionize_ready(&G);
      snprintf(b, sizeof b, "Reaktor %s / %s ZpM", fint(G.d.radCpm), fint(need));
      d_text(F_SMALL, x + w - 14, y + 12, AL_RIGHT, G.d.radCpm >= need ? C_GOOD : C_FAINT, b);
      bar(x + 18, y + 56, w - 36, 8, (float)(hold / 60.0), C_ACC);
      snprintf(b, sizeof b, "%s ZpM 60 s lang halten (%.0f s). Setzt alles bis zum Reaktor zurück, stärkt aber den nächsten.", fint(need), hold);
      d_wrap(F_TINY, x + 18, y + 70, w - 36, C_DIM, b, 2);
    }
    float hf = focus && sHoldPrestige > 0 ? (float)(sHoldPrestige / 1.2) : 0;
    if (ready) {
      rich(F_SMALL, x + w / 2, y + h - 26, AL_CENTER, C_TEXT, "[x] halten oder Finger halten", 1);
      if (hf > 0) bar(x + 18, y + h - 6, w - 36, 4, hf, col);
    } else d_text(F_SMALL, x + w / 2, y + h - 26, AL_CENTER, C_FAINT, "noch nicht bereit");
    break;
  }
  case R_BOOST: {
    int c = r->arg;
    d_sprite(CUR_SPR[c], x + 24, y + h / 2, 28, 28, 0, RGBA(255, 255, 255, 255));
    d_text(F_BODY, x + 48, y + 4, AL_LEFT, C_TEXT, CUR_NAME[c]);
    snprintf(b, sizeof b, "+%d %% Gewinn", s->boosts[c] * 10);
    d_text(F_TINY, x + 48, y + 27, AL_LEFT, C_DIM, b);
    float bx = x + w - 190;
    d_text(F_BODY, bx, y + 10, AL_CENTER, C_ACC, "◀");
    for (int k = 0; k < 20; k++) d_rect(bx + 16 + k * 7, y + 16, 5, 14, k < s->boosts[c] ? CUR_COL[c] : RGBA(40, 24, 70, 255));
    d_text(F_BODY, bx + 170, y + 10, AL_CENTER, C_ACC, "▶");
    hit(H_ROWL + idx, bx - 22, y, 44, h);
    hit(H_ROWR + idx, bx + 150, y, 44, h);
    break;
  }
  case R_SPLIT:
    rich(F_BODY, x + 14, y + 10, AL_LEFT, C_TEXT, "[x] Punkte gleichmäßig verteilen", 1);
    break;
  case R_COLLIDER: {
    double wait = s->colliderReadyAt - G.now;
    d_sprite(SPR_P_TWIRL_01, x + 24, y + h / 2, 30, 30, (float)sTime, RGBA(150, 200, 255, 255));
    snprintf(b, sizeof b, "Collider: %s Teilchen (+%s %%)", fint(s->colliderTotal), fn(collider_bonus(&G) * 100));
    d_text(F_BODY, x + 48, y + 4, AL_LEFT, C_TEXT, b);
    if (wait > 0) snprintf(b, sizeof b, "nächste Einspeisung in %s", ftime(wait));
    else snprintf(b, sizeof b, "bereit: [x] einspeisen");
    rich(F_TINY, x + 48, y + 27, AL_LEFT, wait > 0 ? C_DIM : C_GOOD, b, 1);
    break;
  }
  case R_OD: {
    int i = r->arg;
    d_sprite(GEN_SPR[i], x + 24, y + h / 2, 28, 28, 0, RGBA(255, 255, 255, 255));
    snprintf(b, sizeof b, "Overdrive: %s", GENS[i].name);
    d_text(F_BODY, x + 48, y + 4, AL_LEFT, C_TEXT, b);
    d_text(F_TINY, x + 48, y + 27, AL_LEFT, C_DIM, "×2 Produktion, kostet 1 Higgs-Boson je 5 min");
    d_rrect(x + w - 74, y + 10, 60, 26, 13, s->odActive[i] ? RGBA(90, 200, 120, 255) : RGBA(60, 40, 90, 255));
    d_text(F_SMALL, x + w - 44, y + 12, AL_CENTER, C_TEXT, s->odActive[i] ? "an" : "aus");
    break;
  }
  case R_TOG_CLICK: case R_TOG_PHCLICK: case R_TOG_UPG: case R_TOG_OFFLINE: case R_TOG_BUY: {
    int on = 0;
    const char *name = "", *sub = "";
    char sb[96] = "";
    if (r->kind == R_TOG_CLICK) { on = s->autoClick; name = "Autoklicker"; snprintf(sb, sizeof sb, "%s Klicks pro Sekunde", fn(eff_value(&G, ST_AUTO_CLICK, 0, 0))); sub = sb; }
    if (r->kind == R_TOG_PHCLICK) { on = s->autoClickPhotons; name = "Photonen-Autoklicker"; snprintf(sb, sizeof sb, "%s Photonen je 5 s", fn(eff_value(&G, ST_PHOTON_AUTO_CLICK, 0, 0))); sub = sb; }
    if (r->kind == R_TOG_UPG) { on = s->autoUpgrade; name = "Auto-Upgrade"; snprintf(sb, sizeof sb, "kauft alle %s Upgrades", ftime(fmax(1, eff_value(&G, ST_AUTO_UPGRADE, 30000, 0) / 1000))); sub = sb; }
    if (r->kind == R_TOG_OFFLINE) { on = s->offlineEnabled; name = "Offline-Fortschritt"; snprintf(sb, sizeof sb, "10 %% Einkommen, bis %s", ftime(offline_cap(&G))); sub = sb; }
    if (r->kind == R_TOG_BUY) {
      on = s->autoBuy[r->arg];
      snprintf(b, sizeof b, "Autokauf: %s", GENS[r->arg].name);
      name = b;
      double v = eff_value(&G, ST_AUTO_BUY, 30000, r->arg + 1);
      snprintf(sb, sizeof sb, "alle %s", ftime(fmax(v, 1000) / 1000 / eff_value(&G, ST_AUTO_SPEED, 1, 0)));
      sub = sb;
      d_sprite(GEN_SPR[r->arg], x + 24, y + h / 2, 26, 26, 0, RGBA(255, 255, 255, 255));
    } else d_sprite(SPR_I_ATOM, x + 24, y + h / 2, 26, 26, 0, on ? RGBA(150, 255, 170, 255) : RGBA(150, 140, 180, 255));
    d_text(F_BODY, x + 48, y + 4, AL_LEFT, C_TEXT, name);
    d_text(F_TINY, x + 48, y + 27, AL_LEFT, C_DIM, sub);
    d_rrect(x + w - 74, y + 10, 60, 26, 13, on ? RGBA(90, 200, 120, 255) : RGBA(60, 40, 90, 255));
    d_disc(on ? x + w - 28 : x + w - 60, y + 23, 10, RGBA(255, 255, 255, 255), RGBA(220, 220, 240, 255));
    break;
  }
  case R_QUARK: {
    const QuarkDef *q = &QUARKS[r->arg];
    int own = s->quark[r->arg];
    d_sprite(SPR_I_QUARK, x + 25, y + h / 2, 30, 30, 0, own ? RGBA(200, 255, 200, 255) : RGBA(230, 200, 255, 255));
    d_text(F_BODY, x + 50, y + 4, AL_LEFT, C_TEXT, q->name);
    d_wrap(F_TINY, x + 50, y + 30, w - 180, C_DIM, q->desc, 2);
    if (own) d_text(F_SMALL, x + w - 12, y + 6, AL_RIGHT, C_GOOD, "aktiv ([x] zurück)");
    else {
      snprintf(b, sizeof b, "%d Quarks", q->cost);
      d_text(F_NUM, x + w - 12, y + 4, AL_RIGHT, s->quarks >= q->cost ? C_GOOD : C_BAD, b);
    }
    break;
  }
  }
}

static void draw_list(int t) {
  build_rows(t);
  if (sFocus[t] >= sNRows) sFocus[t] = sNRows ? sNRows - 1 : 0;
  float view = CB - CT - 30;
  float total = 0;
  for (int i = 0; i < sNRows; i++) total += row_h(sRows[i].kind) + 6;
  float maxs = total - view;
  if (sScroll[t] > maxs) sScroll[t] = maxs > 0 ? maxs : 0;
  float y = CT + 30 - sScroll[t];
  for (int i = 0; i < sNRows; i++) {
    float h = row_h(sRows[i].kind);
    if (y + h > CT + 24 && y < CB) {
      if (y >= CT + 24 && y + h <= CB + 2) draw_row(&sRows[i], i, PX + 6, y, PW - 18, h, i == sFocus[t]);
      else if (y < CT + 24) { /* partly hidden at the top: skip (keeps the header clean) */ }
      else draw_row(&sRows[i], i, PX + 6, y, PW - 18, h, i == sFocus[t]);
    }
    y += h + 6;
  }
  if (maxs > 0) { // scroll bar
    float f = sScroll[t] / maxs, bh = view * view / total;
    d_rrect(PX + PW - 8, CT + 30 + f * (view - bh), 4, bh, 2, RGBA(180, 150, 255, 120));
  }
  if (!sNRows) d_text(F_BODY, PX + PW / 2, CT + 120, AL_CENTER, C_FAINT, t == T_UPG ? "Gerade keine Upgrades verfügbar" : "Noch nichts hier");
}

static void draw_skills(void) {
  int f = sFocus[T_SKILL];
  if (!skill_shown(f)) sFocus[T_SKILL] = f = 0;
  for (int k = 0; k < NSKILL; k++) {
    if (!skill_shown(k)) continue;
    float x, y;
    skill_pos(k, &x, &y);
    for (int r = 0; r < SKILLS[k].nreq; r++) {
      float x2, y2;
      skill_pos(SKILLS[k].req[r], &x2, &y2);
      d_line(x, y, x2, y2, 2, G.s.skill[k] ? RGBA(190, 150, 255, 200) : RGBA(120, 100, 170, 110));
    }
  }
  for (int k = 0; k < NSKILL; k++) {
    if (!skill_shown(k)) continue;
    float x, y;
    skill_pos(k, &x, &y);
    int own = G.s.skill[k], can = skill_can(&G, k);
    uint32_t c = CUR_COL[SKILLS[k].cur];
    if (own) d_glow(x, y, 30, col_alpha(c, 0.5f));
    float pul = can ? 1 + 0.08f * sinf((float)sTime * 5) : 1;
    d_disc(x, y, 17 * pul, own ? col_mix(c, 0xffffffffu, 0.3f) : can ? RGBA(70, 50, 110, 255) : RGBA(36, 24, 60, 255),
           own ? c : RGBA(30, 20, 50, 255));
    d_arc(x, y, 17 * pul, 17 * pul, 0, 6.2832f, 2, own ? RGBA(255, 255, 255, 220) : can ? C_GOOD : RGBA(110, 90, 150, 200), 28);
    d_sprite(CUR_SPR[SKILLS[k].cur], x, y, 18, 18, 0, own ? RGBA(255, 255, 255, 255) : RGBA(255, 255, 255, 140));
    if (k == f) d_arc(x, y, 23 + 2 * sinf((float)sTime * 6), 23 + 2 * sinf((float)sTime * 6), 0, 6.2832f, 2.5f, C_ACC, 32);
    hit(H_SKILL + k, x - 22, y - 22, 44, 44);
  }
  // info card of the focused skill
  const SkillDef *s = &SKILLS[f];
  float y = CT + 302;
  card(PX + 6, y, PW - 18, CB - y, C_CARD2);
  d_text(F_HEAD, PX + 20, y + 8, AL_LEFT, C_TEXT, s->name);
  d_wrap(F_SMALL, PX + 20, y + 40, PW - 50, C_DIM, s->desc, 2);
  if (G.s.skill[f]) d_text(F_BODY, PX + PW - 26, y + 10, AL_RIGHT, C_GOOD, "freigeschaltet");
  else {
    cost_text(PX + PW - 26, y + 10, AL_RIGHT, s->cur, s->cost, G.s.cur[s->cur].amount >= s->cost);
    if (f == SK_hoverCollection && !skill_can(&G, f) && G.s.cur[s->cur].amount >= s->cost)
      d_text(F_TINY, PX + 20, y + 80, AL_LEFT, C_BAD, "Braucht ein Photonen-Upgrade");
    else rich(F_SMALL, PX + 20, y + 78, AL_LEFT, C_FAINT, "[x] freischalten  ·  Steuerkreuz wählen", 1);
  }
}

static void draw_achievements(void) {
  float x0 = PX + 10, y0 = CT + 30, cw = 28, ch = 22;
  int f = sFocus[T_ACH];
  for (int a = 0; a < NACH; a++) {
    float x = x0 + (a % 17) * cw, y = y0 + (a / 17) * ch;
    int own = G.s.ach[a];
    d_rrect(x, y, cw - 3, ch - 3, 5, own ? RGBA(150, 110, 240, 255) : RGBA(40, 26, 70, 255));
    if (own) d_sprite(SPR_P_STAR_06, x + (cw - 3) / 2, y + (ch - 3) / 2, 18, 18, 0, RGBA(255, 240, 200, 220));
    if (a == f) d_rrect_line(x - 2, y - 2, cw + 1, ch + 1, 6, 2, C_GOLD);
    hit(H_ACH + a, x, y, cw, ch);
  }
  float y = y0 + 13 * ch + 6;
  card(PX + 6, y, PW - 18, CB - y, C_CARD2);
  d_text(F_HEAD, PX + 20, y + 6, AL_LEFT, G.s.ach[f] ? C_GOLD : C_TEXT, ACHS[f].name);
  d_wrap(F_SMALL, PX + 20, y + 36, PW - 50, C_DIM, ACHS[f].desc, 2);
  char b[64];
  snprintf(b, sizeof b, "%d / %d  ·  je Erfolg 1 Quark", G.d.achCount, NACH);
  d_text(F_SMALL, PX + PW - 26, y + 8, AL_RIGHT, C_FAINT, b);
}

static void draw_panel(void) {
  d_rect(PX - 8, 50, SCREEN_W - PX + 8, SCREEN_H - 50, C_BG);
  d_line(PX - 8, 50, PX - 8, SCREEN_H, 1, C_LINE);
  // tab icons
  int n = 0;
  for (int t = 0; t < TABS; t++) n += tab_visible(t);
  float w = 46, x = PX + (PW - n * w) / 2, y = 56;
  d_text(F_SMALL, x - 20, y + 9, AL_CENTER, C_FAINT, "L");
  for (int t = 0; t < TABS; t++) {
    if (!tab_visible(t)) continue;
    int on = t == sTab;
    d_rrect(x + 2, y, w - 4, 38, 10, on ? RGBA(110, 70, 190, 255) : RGBA(38, 22, 66, 255));
    d_sprite(TAB_SPR[t], x + w / 2, y + 19, 26, 26, 0, on ? RGBA(255, 255, 255, 255) : RGBA(190, 170, 230, 200));
    hit(H_TAB + t, x, y - 6, w, 50);
    x += w;
  }
  d_text(F_SMALL, x + 20, y + 9, AL_CENTER, C_FAINT, "R");
  d_text(F_HEAD, PX + 8, CT - 2, AL_LEFT, C_TEXT, TAB_NAME[sTab]);
  char b[96];
  // right side of the title: tab-specific buttons/info
  if (sTab == T_GEN) {
    snprintf(b, sizeof b, "Menge %s [Select]", buy_label());
    float bw = text_width(F_SMALL, b) + 10;
    d_rrect(PX + PW - 18 - bw - 10, CT - 4, bw + 14, 28, 9, C_CARD2);
    d_text(F_SMALL, PX + PW - 18, CT, AL_RIGHT, C_DIM, b);
    hit(H_BUYMODE, PX + PW - 18 - bw - 10, CT - 8, bw + 18, 34);
  } else if (sTab == T_UPG) {
    snprintf(b, sizeof b, "Alle kaufen [Select]");
    float bw = text_width(F_SMALL, b) + 10;
    d_rrect(PX + PW - 18 - bw - 10, CT - 4, bw + 14, 28, 9, C_CARD2);
    d_text(F_SMALL, PX + PW - 18, CT, AL_RIGHT, C_DIM, b);
    hit(H_BUYALL, PX + PW - 18 - bw - 10, CT - 8, bw + 18, 34);
  } else if (sTab == T_BOOST) {
    snprintf(b, sizeof b, "Punkte %d / %d (aus Generator-Stufen)", boost_points_used(&G), boost_points_total(&G));
    d_text(F_SMALL, PX + PW - 18, CT + 2, AL_RIGHT, C_DIM, b);
  } else if (sTab == T_QUARK) {
    snprintf(b, sizeof b, "%s Quarks", fint(G.s.quarks));
    d_text(F_NUM, PX + PW - 18, CT + 2, AL_RIGHT, RGBA(230, 200, 255, 255), b);
  } else if (sTab == T_SKILL) {
    int own = 0;
    for (int k = 0; k < NSKILL; k++) own += G.s.skill[k];
    snprintf(b, sizeof b, "%d / %d", own, NSKILL);
    d_text(F_SMALL, PX + PW - 18, CT + 2, AL_RIGHT, C_DIM, b);
  }
  if (sTab == T_SKILL) draw_skills();
  else if (sTab == T_ACH) draw_achievements();
  else draw_list(sTab);
  // footer hints
  d_rect(PX - 8, CB + 6, SCREEN_W - PX + 8, SCREEN_H - CB - 6, RGBA(26, 14, 48, 255));
  const char *h = sTab == T_PRESTIGE ? "[x] halten: ausführen   [s] Atom   [o] Higgs   START Menü"
                  : sTab == T_BOOST || sTab == T_RAD ? "[x] wählen   ◀▶ ändern   [s] Atom   [o] Higgs   START Menü"
                  : sTab == T_ACH ? "Steuerkreuz: Erfolg wählen   [s] Atom   [o] Higgs   START Menü"
                                  : "[x] kaufen (halten = mehrfach)   [s] Atom   [o] Higgs   START Menü";
  rich(F_TINY, PX + PW / 2 - 6, CB + 14, AL_CENTER, C_FAINT, h, 1);
}

/* ------------------------------------------------------------------ toasts and stats */
static void draw_corner_stats(void) {
  if (!S.showStats) return;
  char b[80];
  if (sStats.battery >= 0) snprintf(b, sizeof b, "%.0f FPS  CPU %.0f %%  Akku %d %%%s", sStats.fps, sStats.cpu, sStats.battery, sStats.charging ? "+" : "");
  else snprintf(b, sizeof b, "%.0f FPS  CPU %.0f %%", sStats.fps, sStats.cpu);
  float w = text_width(F_TINY, b) + 10;
  d_rrect(SC_X + 4, SC_Y + 4, w, 17, 6, RGBA(0, 0, 0, 110));
  d_text(F_TINY, SC_X + 9, SC_Y + 5, AL_LEFT, RGBA(220, 210, 255, 170), b);
}

static void draw_toasts(double dt) {
  float y = SC_Y + SC_H - 112;
  for (int i = 0; i < MAX_TOASTS; i++) {
    Toast *t = &sToasts[i];
    if (t->t <= 0) continue;
    t->t -= dt;
    float a = t->t > 3.6 ? (float)((4.0 - t->t) / 0.4) : t->t < 0.6 ? (float)(t->t / 0.6) : 1;
    float w = text_width(F_SMALL, t->s) + 56;
    if (w > SC_W - 20) w = SC_W - 20;
    float x = ATOM_CX - w / 2;
    d_rrect(x, y, w, 32, 10, RGBA(30, 18, 56, (int)(235 * a)));
    d_rrect_line(x, y, w, 32, 10, 1.2f, col_alpha(t->c, 0.8f * a));
    d_sprite(t->spr, x + 18, y + 16, 22, 22, 0, RGBA(255, 255, 255, (int)(255 * a)));
    d_fit(F_SMALL, x + 36, y + 6, AL_LEFT, col_alpha(C_TEXT, a), t->s, w - 46);
    y -= 38;
  }
}

/* ------------------------------------------------------------------ overlays */
static void dim(void) {
  d_rect(0, 0, SCREEN_W, SCREEN_H, RGBA(8, 4, 18, 190));
  hit(H_BG, 0, 0, SCREEN_W, SCREEN_H);
}
static void box(float x, float y, float w, float h) {
  d_rrect(x + 3, y + 6, w, h, 18, RGBA(0, 0, 0, 120));
  d_rrect(x, y, w, h, 18, RGBA(40, 24, 74, 250));
  d_rrect_line(x, y, w, h, 18, 1.5f, C_ACC);
  hit(H_OK, x, y, w, h);
}

static void draw_menu(void) {
  dim();
  float x = 270, y = 30, w = 420, h = 486;
  box(x, y, w, h);
  d_sprite(SPR_C_ATOM, x + 36, y + 32, 34, 34, (float)sTime * 0.3f, RGBA(255, 255, 255, 255));
  d_text(F_BIG, x + 62, y + 12, AL_LEFT, C_TEXT, "Atom Clicker");
  for (int i = 0; i < MI_COUNT; i++) {
    float ry = y + 60 + i * 36;
    if (i == sMenuFocus) d_rrect(x + 16, ry - 2, w - 32, 32, 9, RGBA(110, 70, 190, 255));
    d_text(F_BODY, x + 30, ry + 2, AL_LEFT, i == MI_COUNT - 1 ? C_BAD : C_TEXT, MENU_ITEMS[i]);
    char b[40];
    menu_label(i, b, sizeof b);
    if (b[0]) d_text(F_BODY, x + w - 30, ry + 2, AL_RIGHT, C_ACC, b);
    hit(H_MENU + i, x + 16, ry - 2, w - 32, 34);
  }
  char v[120];
  snprintf(v, sizeof v, "Version %s  ·  Original: Atom Clicker von Ayfri (GPLv3)", VERSION_STR);
  d_text(F_TINY, x + w / 2, y + h - 24, AL_CENTER, C_FAINT, v);
}

static void stat_line(float x, float *y, const char *k, const char *v) {
  d_text(F_SMALL, x, *y, AL_LEFT, C_DIM, k);
  d_text(F_SMALL, x + 300, *y, AL_LEFT, C_TEXT, v);
  *y += 24;
}
static void draw_stats(void) {
  dim();
  box(180, 40, 600, 464);
  d_text(F_BIG, 480, 52, AL_CENTER, C_TEXT, "Statistik");
  Save *s = &G.s;
  float x = 220, y = 104;
  char b[64];
  stat_line(x, &y, "Atome insgesamt", fn(s->cur[CUR_ATOMS].earnedAll));
  stat_line(x, &y, "Atome in diesem Lauf", fn(s->cur[CUR_ATOMS].earnedRun));
  stat_line(x, &y, "Höchste Atome/s", fn(s->highestAPS));
  stat_line(x, &y, "Klicks insgesamt", fint(s->clicksAll));
  stat_line(x, &y, "Generatoren gekauft", fint(s->genPurchasedAll));
  stat_line(x, &y, "Upgrades gekauft", fint(s->upgPurchasedAll));
  stat_line(x, &y, "Higgs-Bosonen gefangen", fint(s->powerUpsCollected));
  snprintf(b, sizeof b, "%d / %d / %d", s->protonisesAll, s->electronizesAll, s->ionizesAll);
  stat_line(x, &y, "Protonisiert / Elektronisiert / Ionisiert", b);
  stat_line(x, &y, "Protonen insgesamt", fn(s->cur[CUR_PROTONS].earnedAll));
  stat_line(x, &y, "Elektronen insgesamt", fn(s->cur[CUR_ELECTRONS].earnedAll));
  stat_line(x, &y, "Photonen insgesamt", fn(s->cur[CUR_PHOTONS].earnedAll));
  snprintf(b, sizeof b, "%d / %d", G.d.achCount, NACH);
  stat_line(x, &y, "Erfolge", b);
  stat_line(x, &y, "Spielzeit", ftime(s->inGameTime));
  stat_line(x, &y, "Seit dem ersten Start", ftime(wall() - s->startDate));
  stat_line(x, &y, "Dieser Lauf", ftime(G.now - s->runStartedAt));
  rich(F_SMALL, 480, 470, AL_CENTER, C_FAINT, "[o] zurück", 1);
}

static void draw_changelog(void) {
  dim();
  box(150, 40, 660, 464);
  d_text(F_BIG, 480, 52, AL_CENTER, C_TEXT, "Änderungen");
  static const char *L[] = {
    "Vita 0.1.0 – erste Version der PS-Vita-Fassung",
    "• Spiellogik in C nachgebaut: 9 Generatoren, 435 Upgrades, 28 Fertigkeiten,",
    "  Photonenreich (25 Upgrades), Strahlungsreich mit Reaktor (9 Upgrades),",
    "  Protonisieren, Elektronisieren, Ionisieren, Higgs-Bosonen, Overdrive,",
    "  Boosts, Collider, Automatik, Offline-Fortschritt, 221 Erfolge, Quark-Laden.",
    "• Ohne Internet: Bestenliste, Konto, Cloud-Speicher und Tagesaufgaben fehlen.",
    "  Collider und „Gemeinschaftskraft“ rechnen lokal.",
    "• Noch nicht enthalten: Sternenlicht, Prisma/Licht, Kosmos, Periodensystem.",
    "",
    "Die vollständige Änderungsliste des Originals steht im Quelltext",
    "(static/Changelog.md, englisch).",
  };
  for (int i = 0; i < (int)(sizeof L / sizeof L[0]); i++) d_text(F_SMALL, 184, 110 + i * 27, AL_LEFT, i ? C_DIM : C_TEXT, L[i]);
  rich(F_SMALL, 480, 470, AL_CENTER, C_FAINT, "[o] zurück", 1);
}

static void draw_credits(void) {
  dim();
  box(130, 30, 700, 484);
  d_text(F_BIG, 480, 40, AL_CENTER, C_TEXT, "Credits");
  static const char *L[] = {
    "Atom Clicker – Spiel, Ideen, Zahlen und Grafiken: Ayfri",
    "Original: github.com/Ayfri/Atom-Clicker, Lizenz GNU GPL v3",
    "PS-Vita-Fassung: Neuschrieb in C mit vita2d, ebenfalls GPLv3",
    "Schrift: Murecho (SIL Open Font License)",
    "Klänge und Partikel: Kenney (CC0)  ·  Musik: kaino.dev (CC0)",
    "stb_truetype, stb_vorbis (Public Domain)  ·  vita2d, VitaSDK",
  };
  for (int i = 0; i < 6; i++) d_text(F_SMALL, 170, 94 + i * 26, AL_LEFT, i ? C_DIM : C_TEXT, L[i]);
  d_text(F_BODY, 170, 260, AL_LEFT, C_TEXT, "Links des Originals:");
  for (int k = 0; k < 4; k++) {
    float y = 290 + k * 38;
    if (k == sCreditFocus) d_rrect(160, y - 3, 640, 34, 9, RGBA(110, 70, 190, 255));
    d_sprite(k == 3 ? SPR_I_GITHUB : k == 2 ? SPR_I_DISCORD : SPR_C_WHITE_LIGHT, 182, y + 14, 22, 22, 0, RGBA(255, 255, 255, 255));
    d_text(F_BODY, 202, y, AL_LEFT, C_TEXT, LINKS[k].name);
    if (k == sLinkShown) d_text(F_SMALL, 790, y + 3, AL_RIGHT, C_GOLD, LINKS[k].url);
    hit(H_CREDIT + k, 160, y - 3, 640, 36);
  }
  // the hidden atom of the original's credits
  d_sprite(SPR_C_ATOM, 806, 488, 14, 14, (float)sTime, RGBA(255, 255, 255, 60));
  hit(H_HIDDEN, 790, 472, 34, 34);
  rich(F_SMALL, 480, 452, AL_CENTER, C_FAINT, "[x] Link anzeigen   [o] zurück", 1);
}

static void draw_reset(void) {
  dim();
  box(230, 150, 500, 240);
  d_text(F_BIG, 480, 166, AL_CENTER, C_BAD, "Spielstand löschen?");
  d_text(F_SMALL, 480, 222, AL_CENTER, C_DIM, "Alles geht verloren: Atome, Prestige, Erfolge, Quarks.");
  d_text(F_SMALL, 480, 246, AL_CENTER, C_DIM, "Das lässt sich nicht rückgängig machen.");
  for (int k = 0; k < 2; k++) {
    float x = 280 + k * 210, y = 300;
    d_rrect(x, y, 190, 46, 12, k == sResetFocus ? (k ? RGBA(110, 70, 190, 255) : RGBA(200, 70, 90, 255)) : RGBA(50, 30, 90, 255));
    d_text(F_BODY, x + 95, y + 11, AL_CENTER, C_TEXT, k ? "Abbrechen" : (sOvT > 1.0 ? "Löschen" : "…"));
    hit(k ? H_NO : H_YES, x, y, 190, 46);
  }
}

static void draw_offline(void) {
  dim();
  box(220, 110, 520, 320);
  d_text(F_BIG, 480, 124, AL_CENTER, C_TEXT, "Willkommen zurück!");
  char b[128];
  snprintf(b, sizeof b, "Du warst %s weg.", ftime(sOff.awaySec));
  d_text(F_BODY, 480, 176, AL_CENTER, C_DIM, b);
  float y = 214;
  if (sOff.appliedSec < sOff.awaySec - 1) {
    snprintf(b, sizeof b, "Angerechnet: %s (Grenze)", ftime(sOff.appliedSec));
    d_text(F_SMALL, 480, y, AL_CENTER, C_FAINT, b);
    y += 28;
  }
  for (int c = 0; c < CUR_COUNT; c++) {
    if (sOff.gained[c] < 0.5) continue;
    d_sprite(CUR_SPR[c], 360, y + 13, 24, 24, 0, RGBA(255, 255, 255, 255));
    snprintf(b, sizeof b, "+%s %s", fn(sOff.gained[c]), CUR_NAME[c]);
    d_text(F_BODY, 380, y, AL_LEFT, CUR_COL[c], b);
    y += 30;
  }
  if (sOff.levels > 0) { snprintf(b, sizeof b, "+%d Stufen", sOff.levels); d_text(F_SMALL, 480, y, AL_CENTER, C_GOOD, b); y += 26; }
  if (sOff.upgradesBought + sOff.gensBought > 0) {
    snprintf(b, sizeof b, "Automatik: %d Upgrades, %d Generatoren", sOff.upgradesBought, sOff.gensBought);
    d_text(F_SMALL, 480, y, AL_CENTER, C_DIM, b);
  }
  rich(F_SMALL, 480, 394, AL_CENTER, C_FAINT, "[x] weiter", 1);
}

static void draw_intro(void) {
  dim();
  box(170, 60, 620, 420);
  d_sprite(SPR_ATOM_BIG, 480, 120, 80, 80, (float)sTime * 0.3f, RGBA(255, 255, 255, 255));
  d_text(F_BIG, 480, 166, AL_CENTER, C_TEXT, "Atom Clicker");
  static const char *L[] = {
    "[s] oder Atom antippen: Atome erzeugen",
    "[x] kaufen  ·  Steuerkreuz wählen  ·  L/R Reiter",
    "[o] Higgs-Boson fangen (Bonus für kurze Zeit)",
    "[t] Reich wechseln (Photonen, Strahlung)",
    "SELECT Kaufmenge / alle Upgrades  ·  START Menü",
    "Alles geht auch per Touch.",
  };
  for (int i = 0; i < 6; i++) rich(F_BODY, 480, 220 + i * 34, AL_CENTER, i == 5 ? C_DIM : C_TEXT, L[i], 1);
  d_text(F_SMALL, 480, 434, AL_CENTER, C_FAINT, "Original von Ayfri (GPLv3) · Vita-Fassung " VERSION_STR);
}

/* ------------------------------------------------------------------ events */
static void handle_events(void) {
  int *e = G.events;
  if (e[EV_ACH]) {
    toast(C_GOLD, SPR_P_STAR_08, "Erfolg: %s (+1 Quark)", ACHS[G.lastAch].name);
    logf_("[erfolg] %s (%d/%d)", ACHS[G.lastAch].id, G.d.achCount, NACH);
    chord(659.26f);
  }
  if (e[EV_LEVEL]) { toast(RGBA(150, 255, 170, 255), SPR_I_OVERDRIVE, "Stufe %d erreicht", G.d.level); audio_tone(1046.5f, 0.2f, 0.10f, 0, 0); }
  if (e[EV_HIGGS_SPAWN]) audio_tone(1567.98f, 0.3f, 0.10f, 0, 0);
  if (e[EV_AUTOUPGRADE] && G.lastAutoUpgrades > 0) toast(C_ACC, SPR_I_OVERDRIVE, "Auto-Upgrade: %d gekauft", G.lastAutoUpgrades);
  memset(G.events, 0, sizeof G.events);
}

/* ------------------------------------------------------------------ init and frame */
static void log_status(const char *why) {
  logf_("[status:%s] atome %s (%s/s), P %s, E %s, ph %s, ex %s, higgs %s, quarks %s, stufe %d, gens %d, erfolge %d, "
        "prot %d, elek %d, ion %d, reaktor masse %s cpm %.0f, spielzeit %s",
        why, fn(G.s.cur[CUR_ATOMS].amount), fn(G.d.aps), fn(G.s.cur[CUR_PROTONS].amount), fn(G.s.cur[CUR_ELECTRONS].amount),
        fn(G.s.cur[CUR_PHOTONS].amount), fn(G.s.cur[CUR_EXCITED].amount), fn(G.s.cur[CUR_HIGGS].amount), fint(G.s.quarks),
        G.d.level, G.d.genTotal, G.d.achCount, G.s.protonisesAll, G.s.electronizesAll, G.s.ionizesAll, fn(G.s.radMass),
        G.d.radCpm, ftime(G.s.inGameTime));
}

static void apply_offline(double away) {
  if (away < 30) return;
  game_offline(&G, away, &sOff);
  memset(G.events, 0, sizeof G.events);
  logf_("[offline] weg %s, angerechnet %s, atome +%s", ftime(away), ftime(sOff.appliedSec), fn(sOff.gained[CUR_ATOMS]));
  if (sOff.appliedSec > 0) { sOverlay = OV_OFFLINE; sOvT = 0; }
}

int app_init(const AppConfig *cfg) {
  C = *cfg;
  snprintf(sSavePath, sizeof sSavePath, "%s/save.bin", C.saveDir);
  snprintf(sIniPath, sizeof sIniPath, "%s/settings.ini", C.saveDir);
  int fe = font_init(C.dataDir);
  if (fe) { logf_("font_init fehlgeschlagen (%d)", fe); return -1; }
  int se = sprites_init(C.dataDir);
  if (se) { logf_("sprites_init fehlgeschlagen (%d)", se); return -2; }
  settings_load();
  settings_apply();
  scene_init();
  sSkMinX = sSkMinY = 1e9f;
  sSkMaxX = sSkMaxY = -1e9f;
  for (int k = 0; k < NSKILL; k++) {
    sSkMinX = fminf(sSkMinX, SKILLS[k].x); sSkMaxX = fmaxf(sSkMaxX, SKILLS[k].x);
    sSkMinY = fminf(sSkMinY, SKILLS[k].y); sSkMaxY = fmaxf(sSkMaxY, SKILLS[k].y);
  }
  double w = wall();
  if (load_save()) {
    G.fieldW = PF_W;
    G.fieldH = PF_H;
    logf_("spielstand geladen (gespeichert vor %s)", ftime(w - G.s.lastSave));
    apply_offline(w - G.s.lastSave);
  } else {
    game_new(&G, w);
    logf_("neues spiel");
  }
  G.fieldW = PF_W;
  G.fieldH = PF_H;
  if (!S.seenIntro && sOverlay == OV_NONE) { sOverlay = OV_INTRO; sOvT = 0; }
  logf_("[settings] musik %d, lautstaerke %d/%d, %d FPS, kaufmenge %d, eckanzeige %d", S.music, S.musicVol, S.sfxVol,
        app_target_fps(), S.buyMode, S.showStats);
  log_status("start");
  return 0;
}

void app_frame(const Input *in, double dt) {
  static double statusT;
  if (dt > 5) { // back from sleep: pay the gap like a closed game
    G.now += dt;
    apply_offline(dt);
    dt = 0;
  }
  if (dt > 0.1) dt = 0.1;
  sTime += dt;
  sOvT += dt;
  memcpy(sHits, sHitsDraw, sizeof sHits);
  sNHits = sNHitsDraw;
  sNHitsDraw = 0;
  read_input(in, dt);
  handle_buttons(dt);
  handle_touch(in, dt);
  game_update(&G, dt); // the game keeps running behind the menus, like the web version
  if (!realm_visible(sRealm)) sRealm = REALM_ATOMS;
  if (!tab_visible(sTab)) sTab = T_GEN;
  handle_events();
  scene_update(dt);
  sSaveTimer += dt;
  if (sSaveTimer > 15) app_save();
  statusT += dt;
  if (statusT > 120) { statusT = 0; log_status("lauf"); }

  dl_begin();
  d_rect(0, 0, SCREEN_W, SCREEN_H, C_BG);
  draw_scene();
  draw_panel();
  draw_header();
  scene_draw_fx();
  draw_toasts(dt);
  draw_corner_stats();
  switch (sOverlay) {
  case OV_MENU: draw_menu(); break;
  case OV_STATS: draw_stats(); break;
  case OV_CHANGELOG: draw_changelog(); break;
  case OV_CREDITS: draw_credits(); break;
  case OV_RESET: draw_reset(); break;
  case OV_OFFLINE: draw_offline(); break;
  case OV_INTRO: draw_intro(); break;
  }
}
