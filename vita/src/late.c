// Late game of Atom Clicker: the Cosmos (CosmosManager.svelte.ts, data/cosmos.ts, data/guestStars.ts), the Prism
// (ChromaticManager.svelte.ts, ChromaticField.ts, data/chromatic.ts), the Periodic Table (PeriodicManager.svelte.ts,
// data/elements.ts, data/sites.ts, data/neutrinos.ts), offline daily quests (data/dailyQuests.ts) and the cosmetic
// themes/banners of the Quark shop. Formulas follow the original; comments name the source.
#include "game.h"
#include <math.h>
#include <string.h>

// cosmos.ts
#define IONIZE_STARLIGHT_STEP 0.15
#define IONIZE_FLASH_SECONDS 600.0
#define APERTURE_STEP 0.5
#define APERTURE_WIDEN_S 10.0
#define STUDY_S 10.0
#define OBSERVE_APS_SECONDS 60.0
#define STUDY_COST_GROWTH 2.5
#define STUDY_COST_SECONDS 30.0
#define SKY_LIGHT 0.3
#define SKY_CLICK_STARLIGHT_SECONDS 0.1
#define MAX_SKY_CLICKS_PER_S 20.0 // runBounds.MAX_CLICKS_PER_SECOND
// guestStars.ts
#define GUEST_MIN_S 240.0
#define GUEST_MAX_S 480.0
#define GUEST_REWARD_S 90.0
#define GUEST_LIFE_S 9.0
// chromatic.ts
#define BLUE_HALF_DROP 1.0
#define BLUE_HALF_HP 0.4
#define BLUE_HALF_LIFE 5.0
#define BLUE_HALF_SIZE 0.65
#define CHERENKOV_DROP 0.00003
#define CHERENKOV_MIN 0.01
#define CHROMA_BASE_SPAWN 8.0
#define CHROMA_MAX_ON_SCREEN 5
#define CHROMA_AUTO_DAMAGE 0.25
#define KILLS_PER_SPECTRUM 10
#define SPECTRUM_MAX 50
#define SPECTRUM_HP_GROWTH 1.1
#define SPECTRUM_DROP_GROWTH 1.12
#define WHITE_RECIPE 10.0
#define BOOST_SPECTRUM 5
// ChromaticField.ts
#define FLASH_S 0.08
#define HALF_DRAG 3.0
#define MAX_TURN 4.0
#define WANDER 14.0
// elements.ts / sites.ts / neutrinos.ts
#define LAMP_PAYBACK_S (25 * 86400.0)
#define NEED_PER_DECAY_EVENT 1e6
#define TUNE_MIN 375
#define TUNE_MAX 875
#define TUNE_WIDTH 50.0
#define TUNE_IN 0.2
#define TUNE_OUT 2.0
#define DECAY_EVENTS_PER_S 0.5
#define MAX_FORGES 5
#define MAX_UNREAD 2
#define FORGE_COST_SECONDS 1800.0
#define MAX_REACTOR_FACTOR 4.0
#define SET_BONUS 1.25
#define ELEMENT_GENERATOR_PERCENT 10.0
#define NEUTRINO_MIN_S 240.0
#define NEUTRINO_MAX_S 420.0
#define NEUTRINO_SKIP_S 600.0
#define NEUTRINO_FLIGHT_S 12.0
// offlineProgress.ts
#define OFFLINE_INCOME 0.1
#define OFFLINE_AUTO_FACTOR 120.0
// dailyQuests.ts
#define COSMOS_QUEST_SECONDS 10800.0

static const int FORGE_MILESTONES[4] = { 5, 15, 35, 70 };
static const int COL_CUR[3] = { CUR_BLUE, CUR_GREEN, CUR_RED };
static const int COL_GAIN[3] = { ST_BLUE_LIGHT_GAIN, ST_GREEN_LIGHT_GAIN, ST_RED_LIGHT_GAIN };
// CHROMATIC: hp, drop, lifetime (s), size (px), speed (px/s), per color (blue, green, red)
static const double CH_HP[3] = { 12, 6, 30 }, CH_DROP[3] = { 0, 1, 3 }, CH_LIFE[3] = { 8, 3, 12 }, CH_SIZE[3] = { 56, 48, 68 },
                    CH_SPEED[3] = { 0, 140, 0 };

static double rnd(Game *g, double a, double b) { return a + (b - a) * game_rand(g); }
static double clampd(double v, double a, double b) { return v < a ? a : v > b ? b : v; }

/* ================================================================== Cosmos */
int cosmos_owns(Game *g, int i) { return INSTRS[i].cost == 0 || g->s.instruments[i]; }
int cosmos_level(Game *g, int o) { return g->s.studies[o]; }
int cosmos_visible(Game *g, int o) { return OBJS[o].given || g->s.discovered[o]; }
double cosmos_study_cost(int o, int level) { return OBJS[o].starlight * STUDY_COST_SECONDS * pow(STUDY_COST_GROWTH, level); }
double cosmos_starlight_of(Game *g, int o) {
  if (!g->d.cosmosOpen || !cosmos_visible(g, o)) return 0;
  return OBJS[o].starlight * (1 + cosmos_level(g, o)) * g->d.starlightMul * boost_mul(g, CUR_STARLIGHT);
}
double cosmos_observe_cost(Game *g) { return g->d.aps * OBSERVE_APS_SECONDS; } // GameManager.observationCost

static void starlight_add(Game *g, double a) {
  if (!(a > 0)) return;
  cur_add(g, CUR_STARLIGHT, a);
  daily_count(g, QM_STARLIGHTEARNED, a);
}

int cosmos_start_observe(Game *g) {
  if (!g->d.canObserve || g->s.observing >= 0) return 0;
  if (!cur_spend(g, CUR_ATOMS, cosmos_observe_cost(g))) return 0;
  g->s.observing = g->d.nextDiscovery;
  g->s.observeLeft = 0;
  return 1;
}

int cosmos_discover(Game *g) {
  int o = g->s.observing;
  if (o < 0 || o != g->d.nextDiscovery || !g->d.canObserve) { g->s.observing = -1; return 0; }
  g->s.discovered[o] = 1;
  g->s.observing = -1;
  g->lastDiscover = o;
  g->events[EV_DISCOVER]++;
  g->effDirty = 1;
  game_derive(g);
  return 1;
}

int cosmos_buy_aperture(Game *g) {
  double cost = g->d.apertureCost;
  if (!g->d.cosmosOpen || g->s.wideningLeft > 0 || g->d.apertureMaxed || !cur_spend(g, CUR_STARLIGHT, cost)) return 0;
  g->s.wideningLeft = APERTURE_WIDEN_S;
  return 1;
}

int cosmos_buy_instrument(Game *g) {
  int i = g->d.nextInstr;
  if (!g->d.cosmosOpen || g->s.research >= 0 || !g->d.apertureMaxed || i < 0 || !cur_spend(g, CUR_STARLIGHT, INSTRS[i].cost)) return 0;
  g->s.research = i;
  g->s.researchLeft = INSTRS[i].researchS;
  return 1;
}

int cosmos_study(Game *g, int o) {
  if (!g->d.cosmosOpen || g->s.studying >= 0 || !cosmos_visible(g, o)) return 0;
  if (!cur_spend(g, CUR_STARLIGHT, cosmos_study_cost(o, cosmos_level(g, o)))) return 0;
  g->s.studying = o;
  g->s.studyLeft = STUDY_S;
  daily_count(g, QM_COSMOSSTUDIES, 1);
  return 1;
}

// CosmosManager.click + #flushClicks: a tap pays 0.1 s of Starlight income, at most MAX_SKY_CLICKS_PER_S per second
static double sTapBudget;
int cosmos_click(Game *g, int o) {
  if (!g->d.cosmosOpen || o < 0 || o >= NOBJ || !OBJS[o].clickable || !cosmos_visible(g, o)) return 0;
  if (sTapBudget < 1) return 0;
  sTapBudget -= 1;
  g->s.skyClicks[o] += 1;
  starlight_add(g, SKY_CLICK_STARLIGHT_SECONDS * g->d.starlightPS);
  return 1;
}

int cosmos_catch_guest(Game *g) {
  if (g->guestShownAt < 0) return 0;
  double pay = g->d.starlightPS * GUEST_REWARD_S;
  starlight_add(g, pay);
  g->lastGuestPay = pay;
  g->guestIdx = g->s.guestStars % 8;
  g->s.guestStars++;
  g->guestShownAt = -1;
  g->guestDue = rnd(g, GUEST_MIN_S, GUEST_MAX_S);
  g->events[EV_GUEST]++;
  return 1;
}

// CosmosManager.advance: Aperture widening, the running study, the instrument being built
static void cosmos_advance(Game *g, double dt) {
  Save *s = &g->s;
  if (s->wideningLeft > 0) {
    s->wideningLeft -= dt;
    if (s->wideningLeft <= 0) { s->wideningLeft = 0; s->aperture++; }
  }
  if (s->studying >= 0) {
    s->studyLeft -= dt;
    if (s->studyLeft <= 0) {
      s->studies[s->studying]++;
      s->studying = -1;
      s->studyLeft = 0;
      g->effDirty = 1;
      g->events[EV_STUDY]++;
    }
  }
  if (s->research >= 0) {
    s->researchLeft -= dt;
    if (s->researchLeft <= 0) {
      s->instruments[s->research] = 1;
      s->research = -1;
      s->researchLeft = 0;
      g->effDirty = 1;
      g->events[EV_INSTRUMENT]++;
    }
  }
}

void late_ionize_flash(Game *g, double peak, double line) {
  // CosmosManager.flashFor at the new Ionize count; the base is counted even while the Cosmos is still locked
  double mul = 1 + IONIZE_STARLIGHT_STEP * g->s.ionizesAll;
  double r = line > 0 ? peak / line : 0;
  double flash = g->d.starlightBase * mul * boost_mul(g, CUR_STARLIGHT) * IONIZE_FLASH_SECONDS * r * r;
  starlight_add(g, flash);
  g->lastFlash = flash;
  g->effDirty = 1;
}

/* ================================================================== Prism */
int prism_level(Game *g, int p) { return g->s.prism[p]; }
double prism_cost(int p, int level) { return floor(PRISMS[p].baseCost * pow(PRISMS[p].costMul, level)); }
int spectrum_level(Game *g, int c) {
  int l = (int)floor(g->s.kills[c] / KILLS_PER_SPECTRUM);
  return l < SPECTRUM_MAX ? l : SPECTRUM_MAX;
}
int prism_unlocked(Game *g, int p) {
  const PrismDef *d = &PRISMS[p];
  if (!g->d.prismOpen) return 0;
  if (d->table && !g->d.tableOpen) return 0;
  return d->unlockColor == 255 || spectrum_level(g, d->unlockColor) >= d->unlockSpectrum;
}
int prism_can(Game *g, int p) {
  const PrismDef *d = &PRISMS[p];
  int l = g->s.prism[p];
  if (l >= d->maxLevel || !prism_unlocked(g, p)) return 0;
  double c = prism_cost(p, l);
  for (int k = 0; k < 3; k++) if ((d->curMask >> k) & 1 && g->s.cur[COL_CUR[k]].amount < c) return 0;
  if ((d->curMask & 8) && g->s.cur[CUR_WHITE].amount < c) return 0;
  return 1;
}
int prism_buy(Game *g, int p) {
  if (!prism_can(g, p)) return 0;
  const PrismDef *d = &PRISMS[p];
  double c = prism_cost(p, g->s.prism[p]);
  for (int k = 0; k < 3; k++) if ((d->curMask >> k) & 1) cur_remove(g, COL_CUR[k], c);
  if (d->curMask & 8) cur_remove(g, CUR_WHITE, c);
  g->s.prism[p]++;
  g->effDirty = 1;
  game_derive(g);
  return 1;
}
double chroma_max_hp(Game *g, int c) { return CH_HP[c] * pow(SPECTRUM_HP_GROWTH, spectrum_level(g, c)); }

// chromatic.ts ionizeLightMultiplier
static double ionize_light_mul(int ion) {
  static const int ms[5] = { 5, 10, 20, 30, 50 };
  int m = 0;
  for (int k = 0; k < 5; k++) if (ion >= ms[k]) m = ms[k];
  return (1 + 0.5 * ion) * (1 + 0.02 * m);
}
static const int FOCUS[3] = { PR_BLUE_FOCUS, PR_GREEN_FOCUS, PR_RED_FOCUS };
static const int YIELD[3] = { PR_BLUE_YIELD, PR_GREEN_YIELD, PR_RED_YIELD };
double chroma_light_for(Game *g, int c, double drop) {
  double up = (1 + 0.25 * g->s.prism[YIELD[c]]) * (1 + 0.5 * g->s.prism[PR_WHITE_SPECTRUM]);
  return drop * pow(SPECTRUM_DROP_GROWTH, spectrum_level(g, c)) * up * ionize_light_mul(g->s.ionizesAll) * g->d.lightGain[c];
}
static double tap_damage(Game *g, int c, int isAuto) {
  double dmg = (1 + g->s.prism[FOCUS[c]]) * g->d.chromaDamage;
  return isAuto ? dmg * (CHROMA_AUTO_DAMAGE + 0.15 * g->s.prism[PR_PRISM_AUTOFOCUS]) : dmg;
}

void chroma_spawn(Game *g, int at, float x, float y) {
  if (g->nchroma >= MAX_CHROMA) return;
  int whole = 0;
  for (int i = 0; i < g->nchroma; i++) whole += !g->chroma[i].half;
  if (!at && whole >= g->d.chromaMax) return;
  int c = (int)(game_rand(g) * 3) % 3;
  Chroma *p = &g->chroma[g->nchroma++];
  memset(p, 0, sizeof *p);
  p->color = (uint8_t)c;
  p->drop = CH_DROP[c];
  p->size = (float)CH_SIZE[c];
  p->hp = p->maxHp = chroma_max_hp(g, c);
  p->maxLife = CH_LIFE[c] + g->d.chromaLifeBonus;
  double a = game_rand(g) * 6.2831853;
  p->vx = (float)(cos(a) * CH_SPEED[c]);
  p->vy = (float)(sin(a) * CH_SPEED[c]);
  float m = p->size, w = g->fieldW - 2 * m, h = g->fieldH - 2 * m;
  p->x = at ? x : m + (float)game_rand(g) * (w > 0 ? w : 0);
  p->y = at ? y : m + (float)game_rand(g) * (h > 0 ? h : 0);
}

int chroma_at(Game *g, float x, float y) {
  for (int i = g->nchroma - 1; i >= 0; i--) {
    Chroma *p = &g->chroma[i];
    float r = p->size / 2 + 6;
    if (r < 24) r = 24;
    float dx = x - p->x, dy = y - p->y;
    if (dx * dx + dy * dy <= r * r) return i;
  }
  return -1;
}

static void chroma_collect(Game *g, int c, double drop, int half) {
  double light = chroma_light_for(g, c, drop);
  cur_add(g, COL_CUR[c], light);
  if (!half) {
    g->s.kills[c] += 1;
    daily_count(g, QM_CHROMATICBREAKS, 1);
    g->s.dailyColor[c] += 1;
  }
}

int chroma_hit(Game *g, int idx, int isAuto) {
  if (idx < 0 || idx >= g->nchroma) return 0;
  Chroma *p = &g->chroma[idx];
  p->hp -= tap_damage(g, p->color, isAuto);
  p->flash = (float)FLASH_S;
  g->events[EV_CHROMA_HIT]++;
  if (p->hp > 0) return 1;
  Chroma b = *p;
  g->chroma[idx] = g->chroma[--g->nchroma];
  if (b.color == COL_BLUE && !b.half) // #split
    for (int dir = -1; dir <= 1; dir += 2) {
      if (g->nchroma >= MAX_CHROMA) break;
      Chroma *h = &g->chroma[g->nchroma++];
      *h = b;
      h->drop = BLUE_HALF_DROP;
      h->flash = 0;
      h->half = 1;
      h->hp = h->maxHp = b.maxHp * BLUE_HALF_HP;
      h->life = 0;
      h->maxLife = BLUE_HALF_LIFE + g->d.chromaLifeBonus;
      h->size = b.size * (float)BLUE_HALF_SIZE;
      h->vx = (float)(dir * 160);
      h->vy = (float)((game_rand(g) - 0.5) * 60);
      h->x = b.x + dir * 8;
    }
  chroma_collect(g, b.color, b.drop, b.half);
  g->lastChromaX = b.x; g->lastChromaY = b.y; g->lastChromaCol = b.color;
  g->lastChromaLight = chroma_light_for(g, b.color, b.drop);
  g->events[EV_CHROMA_BREAK]++;
  return 2;
}

static void chroma_update(Game *g, double dt) {
  int alive = 0;
  float W = g->fieldW, H = g->fieldH;
  for (int i = 0; i < g->nchroma; i++) {
    Chroma *p = &g->chroma[i];
    p->life += dt;
    p->flash = p->flash - (float)dt > 0 ? p->flash - (float)dt : 0;
    if (p->life >= p->maxLife) continue;
    if (p->vx != 0 || p->vy != 0) { // #move
      if (!p->half) {
        p->turn = (float)clampd(p->turn + (game_rand(g) - 0.5) * WANDER * sqrt(dt), -MAX_TURN, MAX_TURN);
        double ang = atan2(p->vy, p->vx) + p->turn * dt, sp = hypot(p->vx, p->vy);
        p->vx = (float)(cos(ang) * sp);
        p->vy = (float)(sin(ang) * sp);
      }
      float r = p->size / 2;
      p->x += p->vx * (float)dt;
      p->y += p->vy * (float)dt;
      if (p->x < r || p->x > W - r) p->vx = -p->vx;
      if (p->y < r || p->y > H - r) p->vy = -p->vy;
      p->x = (float)clampd(p->x, r, W - r > r ? W - r : r);
      p->y = (float)clampd(p->y, r, H - r > r ? H - r : r);
      if (p->half) {
        float drag = (float)(1 - HALF_DRAG * dt);
        if (drag < 0) drag = 0;
        p->vx *= drag; p->vy *= drag;
      }
    }
    g->chroma[alive++] = *p;
  }
  g->nchroma = alive;
}

double prism_recombinable(Game *g) {
  double m = g->s.cur[CUR_BLUE].amount;
  if (g->s.cur[CUR_GREEN].amount < m) m = g->s.cur[CUR_GREEN].amount;
  if (g->s.cur[CUR_RED].amount < m) m = g->s.cur[CUR_RED].amount;
  return floor(m / WHITE_RECIPE);
}
double prism_recombine(Game *g, double limit) {
  double a = prism_recombinable(g);
  if (limit < a) a = limit;
  if (!(a > 0)) return 0;
  for (int k = 0; k < 3; k++) cur_remove(g, COL_CUR[k], a * WHITE_RECIPE);
  cur_add(g, CUR_WHITE, a);
  return a;
}

/* ================================================================== Periodic Table */
static int step_index(int site, int z) {
  const SiteDef *s = &SITES[site];
  for (int k = 0; k < s->nsteps; k++) if (s->steps[k] == z) return k;
  return -1;
}
int table_forged(Game *g, int z) {
  int site = ELEMS[z - 1].site, k = step_index(site, z);
  return k >= 0 && k < g->s.sites[site].index;
}
static int meets_gate(Game *g, int site) {
  const SiteDef *s = &SITES[site];
  if (s->object >= 0) return g->s.discovered[s->object];
  for (int k = 0; k < s->nopens; k++) if (!g->s.identified[s->opens[k] - 1]) return 0;
  return 1;
}
int table_site_open(Game *g, int site) { return g->d.tableOpen && meets_gate(g, site); }
static const SeedDef *seed_of(int site, int z) {
  for (int k = 0; k < NSEED; k++) if (SEEDS[k].site == site && SEEDS[k].z == z) return &SEEDS[k];
  return NULL;
}
static int unread_of(Game *g, int site, int index) {
  int n = 0;
  for (int k = 0; k < index && k < SITES[site].nsteps; k++) n += !g->s.identified[SITES[site].steps[k] - 1];
  return n;
}
int table_unread(Game *g, int site) { return unread_of(g, site, g->s.sites[site].index); }

// statusOf; `made` lists elements forged earlier in the same tick
static int status_at(Game *g, int site, int index, const uint8_t *made, int *zOut, int *missing, int *object) {
  if (missing) *missing = 0;
  if (object) *object = -1;
  if (!table_site_open(g, site)) return TS_LOCKED;
  if (index >= SITES[site].nsteps) return TS_DONE;
  int z = SITES[site].steps[index];
  if (zOut) *zOut = z;
  const SeedDef *sd = seed_of(site, z);
  int miss = 0, obj = -1;
  if (sd) {
    for (int k = 0; k < sd->nneeds; k++) {
      int nz = sd->needs[k];
      if (!table_forged(g, nz) && !(made && made[nz])) { if (!miss && missing) *missing = nz; miss++; }
    }
    if (sd->object >= 0 && !g->s.discovered[sd->object]) obj = sd->object;
  }
  if (object) *object = obj;
  if (!g->s.active[site]) return TS_IDLE;
  if (unread_of(g, site, index) >= MAX_UNREAD) return TS_FULL;
  if (miss || obj >= 0) return TS_WAITING;
  return TS_FORGING;
}
int table_status(Game *g, int site, int *z, int *missing, int *object) {
  if (z) *z = 0;
  return status_at(g, site, g->s.sites[site].index, NULL, z, missing, object);
}

static double reactor_factor(Game *g, double cpm) {
  double f = cpm / game_ionize_cpm(g);
  return f < MAX_REACTOR_FACTOR ? f : MAX_REACTOR_FACTOR;
}
static double rate_with(Game *g, int site, double reactor) {
  return SITES[site].baseRate * (1 + g->s.sites[site].level) * (site == SITE_REACTOR ? reactor : 1);
}
double table_rate(Game *g, int site) { return rate_with(g, site, reactor_factor(g, g->d.radCpm)); }

// PeriodicManager.tick: every active source on its own clock, a step waiting on another source starts when that element is made
static int table_advance(Game *g, double total, double reactor) {
  Save *s = &g->s;
  if (!g->d.tableOpen) return 0;
  int sites[NSITE], n = 0;
  for (int k = 0; k < NSITE; k++) if (s->active[k]) sites[n++] = k;
  if (!n) return 0;
  double clock[NSITE], rate[NSITE], madeAt[ELEM_CAP + 1];
  uint8_t made[ELEM_CAP + 1];
  memset(made, 0, sizeof made);
  for (int i = 0; i < n; i++) { clock[i] = 0; rate[i] = rate_with(g, sites[i], reactor); }
  int count = 0, progressed = 1;
  while (progressed) {
    progressed = 0;
    for (int i = 0; i < n; i++) {
      int site = sites[i];
      SiteForge *f = &s->sites[site];
      while (rate[i] > 0 && clock[i] < total) {
        int z = 0;
        if (status_at(g, site, f->index, made, &z, NULL, NULL) != TS_FORGING) break;
        double start = clock[i];
        const SeedDef *sd = seed_of(site, z);
        if (sd) for (int k = 0; k < sd->nneeds; k++) if (made[sd->needs[k]] && madeAt[sd->needs[k]] > start) start = madeAt[sd->needs[k]];
        double left = ELEMS[z - 1].need - f->progress, budget = rate[i] * (total - start);
        if (budget < 0) budget = 0;
        clock[i] = start;
        if (budget < left) { f->progress += budget; clock[i] = total; break; }
        clock[i] += left / rate[i];
        made[z] = 1;
        madeAt[z] = clock[i];
        f->index++;
        f->progress = 0;
        g->lastForged = z;
        count++;
        progressed = 1;
      }
    }
  }
  for (int i = 0; i < n; i++) if (s->sites[sites[i]].index >= SITES[sites[i]].nsteps) s->active[sites[i]] = 0;
  if (count) g->events[EV_FORGED] += count;
  return count;
}

// lightCost with the Prism's tuning window (tuning < 0: plain cost)
static double line_weight(double nm, double t) {
  if (t < 0 || nm < 350 || nm > 900) return 1;
  return fabs(nm - t) <= TUNE_WIDTH / 2 ? TUNE_IN : TUNE_OUT;
}
static int color_of(double nm) { return nm >= 600 ? COL_RED : nm >= 500 ? COL_GREEN : COL_BLUE; }
static double light_share(const ElemDef *e, int c, double t) {
  double total = e->need / 50, sum = 0;
  for (int k = 0; k < e->nlines; k++) if (color_of(e->lines[k]) == c) sum += line_weight(e->lines[k], t);
  return ceil(total * sum / e->nlines);
}
void table_cost(Game *g, int z, int tuned, double light[3], double *decay) {
  const ElemDef *e = &ELEMS[z - 1];
  *decay = e->decay;
  for (int c = 0; c < 3; c++) {
    if (!e->nlines) { light[c] = 0; continue; }
    double plain = light_share(e, c, -1);
    if (tuned && g->s.prism[PR_PRISM_TUNING]) {
      double t = light_share(e, c, g->s.tuning);
      light[c] = t < plain ? t : plain;
    } else light[c] = plain;
  }
}
int table_best_tuning(int z) { return ELEMS[z - 1].best ? ELEMS[z - 1].best : TUNE_MIN; }
void table_set_tuning(Game *g, int nm) { g->s.tuning = nm < TUNE_MIN ? TUNE_MIN : nm > TUNE_MAX ? TUNE_MAX : nm; }

int table_can_identify(Game *g, int z) {
  if (!g->d.tableOpen || !table_forged(g, z) || g->s.identified[z - 1]) return 0;
  double light[3], decay, left = 1 - g->s.paid[z - 1] - 1e-9;
  table_cost(g, z, 1, light, &decay);
  if (decay > 0 && g->s.cur[CUR_DECAY].amount < decay * left) return 0;
  for (int c = 0; c < 3; c++) if (light[c] > 0 && g->s.cur[COL_CUR[c]].amount < light[c] * left) return 0;
  return 1;
}
int table_identify(Game *g, int z) {
  if (!table_can_identify(g, z)) return 0;
  double light[3], decay, left = 1 - g->s.paid[z - 1];
  table_cost(g, z, 1, light, &decay);
  cur_remove(g, CUR_DECAY, decay * left);
  for (int c = 0; c < 3; c++) cur_remove(g, COL_CUR[c], light[c] * left);
  g->s.paid[z - 1] = 0;
  g->s.identified[z - 1] = 1;
  g->effDirty = 1;
  g->events[EV_IDENTIFIED]++;
  game_derive(g);
  return 1;
}
int table_assign(Game *g, int site) {
  Save *s = &g->s;
  if (!table_site_open(g, site) || s->active[site] || s->sites[site].index >= SITES[site].nsteps) return 0;
  int used = 0;
  for (int k = 0; k < NSITE; k++) used += s->active[k];
  if (used < s->forges) s->active[site] = 1;
  else if (s->forges == 1) { memset(s->active, 0, sizeof s->active); s->active[site] = 1; }
  else return 0;
  return 1;
}
int table_release(Game *g, int site) {
  if (!g->s.active[site]) return 0;
  g->s.active[site] = 0;
  return 1;
}
int table_next_forge_unlocked(Game *g) { return g->s.forges < MAX_FORGES && g->d.identifiedN >= FORGE_MILESTONES[g->s.forges - 1]; }
int table_buy_forge(Game *g) {
  if (!table_next_forge_unlocked(g) || !cur_spend(g, CUR_STARLIGHT, g->d.forgeCost)) return 0;
  g->s.forges++;
  return 1;
}
double table_study_cost(int level) { return 1e9 * pow(4, level); }
int table_study(Game *g, int site) {
  if (!table_site_open(g, site) || !cur_spend(g, CUR_STARLIGHT, table_study_cost(g->s.sites[site].level))) return 0;
  g->s.sites[site].level++;
  game_derive(g);
  return 1;
}
static int table_skippable(Game *g) {
  if (g->d.decayPS > 0) return 1;
  for (int k = 0; k < NSITE; k++) if (table_status(g, k, NULL, NULL, NULL) == TS_FORGING) return 1;
  return 0;
}
// GameManager.catchNeutrino: the Table runs 10 minutes ahead at the live reactor power
int table_catch_neutrino(Game *g) {
  if (g->neutrinoShownAt < 0) return 0;
  cur_add(g, CUR_DECAY, g->d.decayPS * NEUTRINO_SKIP_S);
  for (int c = 0; c < 3; c++) cur_add(g, COL_CUR[c], g->d.lampLight[c] * g->d.lightGain[c] * NEUTRINO_SKIP_S);
  g->s.neutrinos++;
  table_advance(g, NEUTRINO_SKIP_S, reactor_factor(g, g->d.radCpm));
  g->neutrinoShownAt = -1;
  g->neutrinoDue = rnd(g, NEUTRINO_MIN_S, NEUTRINO_MAX_S);
  g->events[EV_NEUTRINO]++;
  game_derive(g);
  return 1;
}

/* ================================================================== derived values and effect sources */
void late_derive(Game *g) {
  Save *s = &g->s;
  Derived *d = &g->d;
  d->cosmosOpen = d->prismOpen = s->ionizesAll > 0;
  d->instrument = 0;
  for (int i = 0; i < NINSTR; i++) if (!INSTRS[i].tool && cosmos_owns(g, i)) d->instrument = i;
  const InstrDef *in = &INSTRS[d->instrument];
  d->limit = in->limit + APERTURE_STEP * s->aperture;
  if (d->limit > in->reach) d->limit = in->reach;
  d->apertureMaxed = d->limit >= in->reach;
  d->apertureCost = APERTURE_COST[s->aperture < NAPERTURE ? s->aperture : NAPERTURE - 1];
  d->nextDiscovery = -1;
  for (int o = 0; o < NOBJ; o++)
    if (!OBJS[o].given && !s->discovered[o]) {
      for (int i = 0; i < NINSTR; i++) if (INSTRS[i].era == OBJS[o].era && cosmos_owns(g, i)) { d->nextDiscovery = o; break; }
      break;
    }
  d->canObserve = d->nextDiscovery >= 0 && OBJS[d->nextDiscovery].magnitude <= d->limit;
  d->nextInstr = -1;
  for (int i = 0; i < NINSTR; i++) if (INSTRS[i].cost > 0 && !s->instruments[i]) { d->nextInstr = i; break; }
  d->starlightBase = 0;
  d->discoveredN = d->studyLevels = 0;
  for (int o = 0; o < NOBJ; o++) {
    d->discoveredN += s->discovered[o];
    d->studyLevels += s->studies[o];
    if (cosmos_visible(g, o)) d->starlightBase += OBJS[o].starlight * (1 + s->studies[o]);
  }
  d->starlightMul = 1 + IONIZE_STARLIGHT_STEP * s->ionizesAll;
  d->starlightPS = d->cosmosOpen ? d->starlightBase * d->starlightMul * boost_mul(g, CUR_STARLIGHT) : 0;
  d->tableOpen = d->cosmosOpen && s->instruments[IN_SPECTROSCOPE];
  // light
  for (int c = 0; c < 3; c++) { d->lightGain[c] = eff_value(g, COL_GAIN[c], 1, 0); d->lampLight[c] = 0; }
  double sky[3] = { 0, 0, 0 };
  if (d->cosmosOpen && s->instruments[IN_SPECTROSCOPE])
    for (int o = 0; o < NOBJ; o++)
      if (cosmos_visible(g, o))
        for (int c = 0; c < 3; c++) sky[c] += SKY_LIGHT * OBJS[o].light[c] * (1 + s->studies[o]);
  d->identifiedN = 0;
  for (int z = 1; z <= NELEM; z++)
    if (s->identified[z - 1]) {
      d->identifiedN++;
      for (int c = 0; c < 3; c++) d->lampLight[c] += ELEMS[z - 1].light[c] / LAMP_PAYBACK_S;
    }
  for (int c = 0; c < 3; c++) d->passiveLight[c] = (d->lampLight[c] + sky[c]) * d->lightGain[c];
  d->chromaDamage = eff_value(g, ST_CHROMATIC_DAMAGE, 1, 0);
  d->chromaSpawn = CHROMA_BASE_SPAWN * pow(0.92, s->prism[PR_PRISM_FREQUENCY]);
  d->chromaLifeBonus = 1.0 * s->prism[PR_PRISM_PERSISTENCE] + 0.5 * s->prism[PR_PRISM_AFTERGLOW];
  d->chromaMax = CHROMA_MAX_ON_SCREEN + s->prism[PR_WHITE_PRISM];
  // GameManager.cherenkovLightAt
  if (s->ionizesAll == 0 || d->radCpm <= 0) d->cherenkov = 0;
  else {
    double l = chroma_light_for(g, COL_BLUE, CHERENKOV_DROP);
    d->cherenkov = (d->radCpm / d->radMaxCpm < 1 ? d->radCpm / d->radMaxCpm : 1) * (l > CHERENKOV_MIN ? l : CHERENKOV_MIN);
  }
  d->decayPS = 0;
  for (int k = 0; k < NSITE; k++)
    if (SITES[k].decaySite && table_site_open(g, k)) d->decayPS += DECAY_EVENTS_PER_S * (1 + s->sites[k].level);
  double fc = ceil(d->starlightBase * d->starlightMul * FORGE_COST_SECONDS * (d->cosmosOpen ? 1 : 0));
  d->forgeCost = fc > 1 ? fc : 1;
  double peak = s->radPeak < d->radMaxCpm ? s->radPeak : d->radMaxCpm, line = game_ionize_cpm(g);
  d->flashPreview = d->starlightBase * (1 + IONIZE_STARLIGHT_STEP * (s->ionizesAll + 1)) * boost_mul(g, CUR_STARLIGHT) *
                    IONIZE_FLASH_SECONDS * (peak / line) * (peak / line);
}

void late_effects(Game *g, void (*push)(const Eff *)) {
  Save *s = &g->s;
  if (s->ionizesAll > 0) // cosmosManager.effectSources: discovery counts as the first study step
    for (int o = 0; o < NOBJ; o++)
      if (cosmos_visible(g, o)) {
        Eff e = { EK_MUL, OBJS[o].boostStat, 0, DY_NONE, 1 + OBJS[o].boostAmount * (s->studies[o] + 1) };
        push(&e);
      }
  for (int p = 0; p < NPRISM; p++) // Prism upgrade effects
    if (PRISMS[p].neff && s->prism[p]) {
      double l = s->prism[p];
      Eff e = { PRISMS[p].effKind, PRISMS[p].effStat, 0, DY_NONE, PRISMS[p].effKind == EK_MUL ? 1 + PRISMS[p].per * l : PRISMS[p].per * l };
      push(&e);
    }
  // periodicManager.effectSources: one source per family, ×SET_BONUS when complete, and the generator affinities
  for (int f = 0; f < NFAMILY; f++) {
    int members = 0, lit = 0, cnt[ST_COUNT];
    memset(cnt, 0, sizeof cnt);
    for (int z = 1; z <= NELEM; z++)
      if (ELEMS[z - 1].family == f) {
        members++;
        if (s->identified[z - 1]) { lit++; cnt[ELEMS[z - 1].stat]++; }
      }
    if (!lit) continue;
    double set = lit == members ? SET_BONUS : 1;
    for (int st = 0; st < ST_COUNT; st++)
      if (cnt[st]) {
        Eff e = { EK_MUL, (uint8_t)st, 0, DY_NONE, (1 + FAMILIES[f].step / 100.0 * cnt[st]) * set };
        push(&e);
      }
  }
  for (int i = 0; i < NGEN; i++) {
    int lit = 0;
    for (int k = 0; k < 6; k++) if (GEN_ELEMS[i][k] && s->identified[GEN_ELEMS[i][k] - 1]) lit++;
    if (lit) {
      Eff e = { EK_MUL, ST_GENERATOR, (uint8_t)(i + 1), DY_NONE, 1 + ELEMENT_GENERATOR_PERCENT / 100.0 * lit };
      push(&e);
    }
  }
}

/* ================================================================== daily quests (offline, local calendar day) */
static uint32_t simple_hash(const char *str) {
  int32_t h = 0;
  for (; *str; str++) h = (int32_t)((uint32_t)h * 31u + (uint8_t)*str); // ((h << 5) - h) + c
  return h < 0 ? (uint32_t)(-(int64_t)h) : (uint32_t)h;
}
static int quest_available(Game *g, int q) {
  Save *s = &g->s;
  switch (q) {
  case Q_CHROMATIC_BREAKS: case Q_CHROMATIC_EACH_COLOR: return s->ionizesAll > 0;
  case Q_ACHIEVEMENTS_TEN: return NACH - g->d.achCount > 10;
  case Q_ELECTRONIZE_THREE_TIMES: return s->electronizesAll > 0;
  case Q_FUEL_INJECTED: return s->realmRadiation;
  case Q_HIGGS_BOSONS_COLLECTED: return s->realmPhotons;
  case Q_COMPLETE_OTHER_DAILY_QUESTS: return s->quark[QK_CONVENIENCE_THIRD_DAILY_QUEST];
  case Q_STARLIGHT_EARNED: case Q_COSMOS_STUDIES: return g->d.cosmosOpen;
  }
  return 1;
}
// CosmosManager.studyLevelsWithin
static double study_levels_within(Game *g, double budget) {
  int lv[NOBJ];
  for (int o = 0; o < NOBJ; o++) lv[o] = g->s.studies[o];
  int count = 0;
  for (;;) {
    int best = -1;
    double cost = INFINITY;
    for (int o = 0; o < NOBJ; o++) {
      if (!cosmos_visible(g, o)) continue;
      double c = cosmos_study_cost(o, lv[o]);
      if (c < cost) { cost = c; best = o; }
    }
    if (best < 0 || cost > budget || count > 10000) return count;
    budget -= cost;
    lv[best]++;
    count++;
  }
}
static double quest_target(Game *g, int q) {
  Derived *d = &g->d;
  double t = 0;
  switch (q) {
  case Q_ATOMS_EARNED: t = g->s.highestAPSRun * 10800; break;
  case Q_CHROMATIC_EACH_COLOR: t = 20 * (CHROMA_BASE_SPAWN / d->chromaSpawn); break;
  case Q_FUEL_INJECTED: t = (g->s.cur[CUR_ELECTRONS].amount + d->electronGain) * d->radMassPerElectron / 2; break;
  case Q_STARLIGHT_EARNED: t = d->starlightPS * COSMOS_QUEST_SECONDS; break;
  case Q_COSMOS_STUDIES: t = study_levels_within(g, d->starlightPS * COSMOS_QUEST_SECONDS); break;
  }
  t = round(t);
  return t > QUESTS[q].floor ? t : QUESTS[q].floor;
}
void quests_roll(Game *g, int dayKey) {
  Save *s = &g->s;
  if (s->dayKey == dayKey && s->nquests > 0) return;
  s->dayKey = dayKey;
  memset(s->daily, 0, sizeof s->daily);
  memset(s->dailyColor, 0, sizeof s->dailyColor);
  memset(s->questDone, 0, sizeof s->questDone);
  char key[16];
  int y = dayKey / 10000, m = dayKey / 100 % 100, dd = dayKey % 100;
  key[0] = (char)('0' + y / 1000 % 10); key[1] = (char)('0' + y / 100 % 10); key[2] = (char)('0' + y / 10 % 10); key[3] = (char)('0' + y % 10);
  key[4] = '-'; key[5] = (char)('0' + m / 10); key[6] = (char)('0' + m % 10); key[7] = '-'; key[8] = (char)('0' + dd / 10);
  key[9] = (char)('0' + dd % 10); key[10] = 0;
  uint32_t seed = simple_hash(key);
  int pool[NQUEST], n = 0;
  for (int q = 0; q < NQUEST; q++) if (quest_available(g, q)) pool[n++] = q;
  for (int i = n - 1; i > 0; i--) { // pickDailyQuests: xorshift32 shuffle
    seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5;
    int j = (int)floor(seed / 4294967296.0 * (i + 1));
    int t = pool[i]; pool[i] = pool[j]; pool[j] = t;
  }
  int count = s->quark[QK_CONVENIENCE_THIRD_DAILY_QUEST] ? 3 : 2;
  if (count > n) count = n;
  s->nquests = count;
  for (int k = 0; k < count; k++) { s->questIds[k] = pool[k]; s->questTargets[k] = quest_target(g, pool[k]); }
}
double quest_progress(Game *g, int k) {
  Save *s = &g->s;
  int q = s->questIds[k], m = QUESTS[q].metric;
  if (m == QM_CHROMATICCOLORBREAKS) {
    double v = s->dailyColor[0];
    for (int c = 1; c < 3; c++) if (s->dailyColor[c] < v) v = s->dailyColor[c];
    return v;
  }
  return s->daily[m];
}
static void quests_check(Game *g) {
  Save *s = &g->s;
  for (int k = 0; k < s->nquests; k++) {
    if (s->questDone[k] || quest_progress(g, k) < s->questTargets[k]) continue;
    s->questDone[k] = 1;
    s->quarks += QUESTS[s->questIds[k]].reward;
    g->lastQuest = k;
    g->events[EV_QUEST]++;
    for (int j = 0; j < s->nquests; j++) if (j != k && s->questIds[j] == Q_COMPLETE_OTHER_DAILY_QUESTS) s->daily[QM_OTHERDAILYQUESTSCOMPLETED] += 1;
  }
}

/* ================================================================== cosmetics */
int theme_buy(Game *g, int t) {
  if (g->s.themeOwned[t] || g->s.quarks < THEMES[t].cost) return 0;
  g->s.quarks -= THEMES[t].cost;
  g->s.themeOwned[t] = 1;
  g->s.themeSel[THEMES[t].realm] = (int8_t)t;
  return 1;
}
int banner_buy(Game *g, int b) {
  if (g->s.bannerOwned[b] || g->s.quarks < BANNERS[b].cost) return 0;
  g->s.quarks -= BANNERS[b].cost;
  g->s.bannerOwned[b] = 1;
  g->s.bannerSel = (int8_t)b;
  return 1;
}

/* ================================================================== ticks */
static int day_key(Game *g) {
  long days = (long)floor((g->now + g->tzOffset) / 86400.0);
  // civil_from_days (Howard Hinnant)
  long z = days + 719468, era = (z >= 0 ? z : z - 146096) / 146097;
  unsigned doe = (unsigned)(z - era * 146097), yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
  long y = (long)yoe + era * 400;
  unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100), mp = (5 * doy + 2) / 153, d = doy - (153 * mp + 2) / 5 + 1,
           m = mp < 10 ? mp + 3 : mp - 9;
  if (m <= 2) y++;
  return (int)(y * 10000 + m * 100 + d);
}

void late_tick(Game *g, double dt) {
  Save *s = &g->s;
  Derived *d = &g->d;
  sTapBudget += dt * MAX_SKY_CLICKS_PER_S;
  if (sTapBudget > MAX_SKY_CLICKS_PER_S) sTapBudget = MAX_SKY_CLICKS_PER_S;
  // CosmosManager.tick, GameManager.tick: Starlight, Decay events, passive and Cherenkov Light
  if (d->starlightPS > 0) starlight_add(g, d->starlightPS * dt);
  cosmos_advance(g, dt);
  if (d->decayPS > 0) cur_add(g, CUR_DECAY, d->decayPS * dt);
  for (int c = 0; c < 3; c++) if (d->passiveLight[c] > 0) cur_add(g, COL_CUR[c], d->passiveLight[c] * dt);
  if (d->cherenkov > 0) cur_add(g, CUR_BLUE, d->cherenkov * dt);
  table_advance(g, dt, reactor_factor(g, d->radCpm));
  // the Prism's colored photons
  if (d->prismOpen && s->realmPhotons) {
    g->chromaAcc += dt;
    while (g->chromaAcc >= d->chromaSpawn) { g->chromaAcc -= d->chromaSpawn; chroma_spawn(g, 0, 0, 0); }
    chroma_update(g, dt);
  } else g->nchroma = 0;
  // guest stars count Cosmos time only while the sky is shown
  if (g->guestShownAt >= 0 && g->now - g->guestShownAt > GUEST_LIFE_S) {
    g->guestShownAt = -1;
    g->guestDue = rnd(g, GUEST_MIN_S, GUEST_MAX_S);
  }
  if (d->cosmosOpen && g->inCosmos && g->guestShownAt < 0) {
    if (g->guestDue <= 0) g->guestDue = rnd(g, GUEST_MIN_S, GUEST_MAX_S);
    g->guestDue -= dt;
    if (g->guestDue <= 0) {
      g->guestShownAt = g->now;
      g->guestX = (float)rnd(g, 0.1, 0.9);
      g->guestY = (float)rnd(g, 0.2, 0.7);
    }
  }
  // neutrinos cross the Table while it is shown and something can run ahead
  if (g->neutrinoShownAt >= 0 && g->now - g->neutrinoShownAt > NEUTRINO_FLIGHT_S) {
    g->neutrinoShownAt = -1;
    g->neutrinoDue = rnd(g, NEUTRINO_MIN_S, NEUTRINO_MAX_S);
  }
  if (d->tableOpen && g->inTable && g->neutrinoShownAt < 0 && table_skippable(g)) {
    if (g->neutrinoDue <= 0) g->neutrinoDue = rnd(g, NEUTRINO_MIN_S, NEUTRINO_MAX_S);
    g->neutrinoDue -= dt;
    if (g->neutrinoDue <= 0) {
      g->neutrinoShownAt = g->now;
      g->neutrinoY = (float)rnd(g, 0.15, 0.85);
    }
  }
  // daily quests: roll at the local day change, check once per second
  g->questAcc += dt;
  if (g->questAcc >= 1) {
    g->questAcc = 0;
    if (g->now > 1e9 && g->s.protonisesAll > 0) quests_roll(g, day_key(g)); // Vita 0.2.2: not before the first protonize
    quests_check(g);
  }
}

// ChromaticManager.autoLightPerSecond: half the photon auto-clicks land on colored photons, never faster than they spawn
static void auto_light(Game *g, double cps, double spawnFactor, double out[3]) {
  double spawns = 1.0 / g->d.chromaSpawn / 3 / spawnFactor, clicks = cps / 2 / 3;
  for (int c = 0; c < 3; c++) {
    int blue = c == COL_BLUE;
    double hp = chroma_max_hp(g, c) * (blue ? 1 + 2 * BLUE_HALF_HP : 1);
    double drop = blue ? 2 * BLUE_HALF_DROP : CH_DROP[c];
    double breaks = clicks * tap_damage(g, c, 1) / hp;
    if (spawns < breaks) breaks = spawns;
    out[c] = breaks * chroma_light_for(g, c, drop);
  }
}

void late_offline(Game *g, double sec, double avgCpm, double autoPhotonCps) {
  Derived *d = &g->d;
  game_derive(g);
  if (autoPhotonCps > 0 && g->s.ionizesAll > 0) {
    double r[3];
    auto_light(g, autoPhotonCps, OFFLINE_AUTO_FACTOR, r);
    for (int c = 0; c < 3; c++) cur_add(g, COL_CUR[c], r[c] * sec);
  }
  double passive = sec * OFFLINE_INCOME;
  starlight_add(g, d->starlightPS * passive);
  cur_add(g, CUR_DECAY, d->decayPS * passive);
  for (int c = 0; c < 3; c++) cur_add(g, COL_CUR[c], d->passiveLight[c] * passive);
  if (g->s.ionizesAll > 0 && avgCpm > 0) {
    double l = chroma_light_for(g, COL_BLUE, CHERENKOV_DROP);
    double share = avgCpm / d->radMaxCpm < 1 ? avgCpm / d->radMaxCpm : 1;
    cur_add(g, CUR_BLUE, share * (l > CHERENKOV_MIN ? l : CHERENKOV_MIN) * passive);
  }
  cosmos_advance(g, sec);
  table_advance(g, sec, reactor_factor(g, avgCpm));
  g->effDirty = 1;
  game_derive(g);
}
