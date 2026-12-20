// Atom Clicker game logic (see game.h). Comments name the original source of each rule.
#include "game.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

// constants.ts
#define GEN_COST_MUL 1.17
#define LEVEL_UP_COST 100
#define LEVEL_MUL 1.5
#define PROTONS_ATOMS_REQUIRED 1e9
#define ELECTRONS_PROTONS_REQUIRED 1e9
#define XP_PER_ATOM 0.1
#define MAX_BOOST_POINTS 20
#define OVERDRIVE_PERIOD 300.0
// GameManager.svelte.ts
#define AUTO_BASE_MS 30000.0
#define AUTO_MIN_MS 1000.0
#define STABILITY_BASE_S 600.0
// RadiationManager.svelte.ts
#define BASE_DECAY_PERCENT 0.02
#define MASS_PER_ELECTRON 0.1
#define IONIZE_CPM 10000.0
#define IONIZE_CPM_STEP 2000.0
#define IONIZE_HOLD_S 60.0
// offlineProgress.ts
#define OFFLINE_AUTO_FACTOR 120.0
#define OFFLINE_BASE_S (6 * 3600.0)
#define OFFLINE_INCOME 0.1
#define OFFLINE_MIN_S 30.0
// Bonus.svelte, powerUp.ts
#define HIGGS_VISIBLE_S 30.0
#define PU_MIN_INTERVAL 20.0
// collider.ts (offline replacement: the local ring counts each injection as COLLIDER_PER_INJECT particles)
#define COLLIDER_COOLDOWN 60.0
#define COLLIDER_PER_INJECT 100.0
// "Community Power": the original reads the number of registered players from the server
#define OFFLINE_PLAYERS 10000.0

static const double AUTO_BUY_BULK[5] = { 1, 5, 15, 50, INFINITY };

double game_rand(Game *g) {
  uint32_t x = g->rng ? g->rng : 0x9e3779b9u;
  x ^= x << 13; x ^= x >> 17; x ^= x << 5;
  g->rng = x;
  return (x >> 8) / 16777216.0;
}

double game_cur(Game *g, int c) { return g->s.cur[c].amount; }
static int sOffline; // inside game_offline: daily quest counters stay still like the original's applyingOfflineProgress

void cur_add(Game *g, int c, double a) {
  if (!(a > 0)) return;
  g->s.cur[c].amount += a;
  g->s.cur[c].earnedRun += a;
  g->s.cur[c].earnedAll += a;
}
void cur_remove(Game *g, int c, double a) {
  if (!(a > 0)) return;
  g->s.cur[c].amount = g->s.cur[c].amount - a > 0 ? g->s.cur[c].amount - a : 0;
}
int cur_spend(Game *g, int c, double a) {
  if (!(g->s.cur[c].amount >= a)) return 0;
  cur_remove(g, c, a);
  return 1;
}

int skill_owned(Game *g, int k) { return g->s.skill[k] != 0; }
void daily_count(Game *g, int metric, double n) { if (!sOffline && n > 0) g->s.daily[metric] += n; }
int has_feature(Game *g, int ft) { return g->d.feature[ft]; }
static int gen_level(const Game *g, int i) { return g->s.genCount[i] / LEVEL_UP_COST; }

/* ------------------------------------------------------------------ XP (xp.ts) */
#define XP_LEVELS 1800
static double sXpCost[XP_LEVELS + 1], sXpCum[XP_LEVELS + 1];
static void xp_init(void) {
  if (sXpCost[1] > 0) return;
  for (int l = 1; l <= XP_LEVELS; l++) {
    sXpCost[l] = floor(100.0 * pow(l, 1.1) * pow(1.55, l - 1));
    sXpCum[l] = sXpCum[l - 1] + sXpCost[l];
  }
}
double xp_for_level(int l) { xp_init(); return l < 1 ? 0 : l > XP_LEVELS ? INFINITY : sXpCost[l]; }
double xp_total_for_level(int l) { xp_init(); return l < 1 ? 0 : l > XP_LEVELS ? INFINITY : sXpCum[l]; }
static int level_from_xp(double xp) {
  xp_init();
  if (!(xp > 0)) return 0;
  int lo = 0, hi = XP_LEVELS;
  while (lo < hi) {
    int mid = (lo + hi + 1) >> 1;
    if (sXpCum[mid] <= xp) lo = mid; else hi = mid - 1;
  }
  return lo;
}

/* ------------------------------------------------------------------ effects (effects.ts) */
// Each (stat, target) bucket folds the constant amounts once; amounts that read live state stay in a list.
typedef struct { uint8_t kind, dyn, target; double param; } DynRef;
#define MAX_DYN 16
typedef struct { double add, mul, sumAch, sumLvl; uint8_t used, ndyn; DynRef dyn[MAX_DYN]; } Bucket;
static Bucket sB[ST_COUNT][NGEN + 1];

static void bucket_push(const Eff *e) {
  int t = e->kind == EK_SUM ? 0 : e->target;
  Bucket *b = &sB[e->stat][t];
  b->used = 1;
  if (e->kind == EK_SUM) {
    if (e->dyn == DY_PER_ACHIEVEMENTS) b->sumAch += e->amount;
    else b->sumLvl += e->amount;
  } else if (e->dyn != DY_NONE) {
    if (b->ndyn < MAX_DYN) b->dyn[b->ndyn++] = (DynRef){ e->kind, e->dyn, e->target, e->amount };
  } else if (e->kind == EK_ADD) b->add += e->amount;
  else b->mul *= e->amount;
}

static void effects_rebuild(Game *g) {
  for (int s = 0; s < ST_COUNT; s++)
    for (int t = 0; t <= NGEN; t++) { memset(&sB[s][t], 0, sizeof(Bucket)); sB[s][t].mul = 1; }
  for (int u = 0; u < NUPG; u++)
    if (g->s.upg[u]) for (int k = 0; k < UPGS[u].neff; k++) bucket_push(&UPGS[u].eff[k]);
  for (int k = 0; k < NSKILL; k++)
    if (g->s.skill[k]) for (int e = 0; e < SKILLS[k].neff; e++) bucket_push(&SKILLS[k].eff[e]);
  for (int p = 0; p < NPHOTON; p++) {
    int l = g->s.photon[p];
    if (!l) continue;
    const Eff *e = &PHOTON_EFFS[PHOTONS[p].effFirst + (l - 1) * PHOTONS[p].effPerLevel];
    for (int k = 0; k < PHOTONS[p].effPerLevel; k++) if (e[k].stat || e[k].kind || e[k].amount != 0) bucket_push(&e[k]);
  }
  for (int q = 0; q < NQUARK; q++)
    if (g->s.quark[q]) for (int k = 0; k < QUARKS[q].neff; k++) bucket_push(&QUARKS[q].eff[k]);
  late_effects(g, bucket_push); // cosmosManager/periodicManager.effectSources, Prism upgrades
  // GameManager.allEffectSources: Overdrive, live per generator
  int od = 0;
  for (int k = 0; k < NSKILL; k++) if (g->s.skill[k] && SKILLS[k].feature == FT_OVERDRIVE) od = 1;
  if (od)
    for (int i = 0; i < NGEN; i++) { Eff e = { EK_MUL, ST_GENERATOR, (uint8_t)(i + 1), DY_OVERDRIVE, 0 }; bucket_push(&e); }
  g->effDirty = 0;
}

static double dyn_value(Game *g, const DynRef *r) {
  const Save *s = &g->s;
  switch (r->dyn) {
  case DY_GEN_LEVEL_MASTERY: return 1 + gen_level(g, r->target - 1) * 0.1;
  case DY_CLICK_MASTERY: return 1 + floor(s->clicksRun / 100) * 0.1;
  case DY_LEVEL_MASTERY: return 1 + floor(g->d.level / 10) * 0.2;
  case DY_PROTONISES_RUN: return s->protonisesRun;
  case DY_PROTONISE_MASTER: return 1 + s->protonisesRun * 0.25 * r->param;
  case DY_COMMUNITY: return 1 + OFFLINE_PLAYERS / 100000.0;
  case DY_PRESTIGE_BONUS: return 1 + s->electronizesAll * 0.01;
  case DY_QUANTUM: return 1 + floor(g->d.genTotal / 100) * 0.2;
  case DY_ACCELERATOR: return 1 + s->protonisesRun * 0.25;
  case DY_SYNERGY: return 1 + g->d.typesOwned * 0.05;
  case DY_COLLIDER: return 1 + collider_bonus(g);
  case DY_PHOTON_LEVELS: return 1 + g->d.photonLevels * 0.01;
  case DY_STAB_SHARE: return 1 + (g->d.stability - 1) * r->param;
  case DY_OVERDRIVE: return s->odActive[r->target - 1] ? 2.0 : 1.0;
  }
  return 1;
}

double eff_value(Game *g, int stat, double base, int target) {
  if (g->effDirty) effects_rebuild(g);
  const Bucket *b = &sB[stat][target];
  if (!b->used) return base;
  double v = base + b->add;
  for (int i = 0; i < b->ndyn; i++) if (b->dyn[i].kind == EK_ADD) v += dyn_value(g, &b->dyn[i]);
  v *= b->mul;
  for (int i = 0; i < b->ndyn; i++) if (b->dyn[i].kind == EK_MUL) v *= dyn_value(g, &b->dyn[i]);
  if (b->sumAch != 0) v *= 1 + g->d.achCount * b->sumAch;
  if (b->sumLvl != 0) v *= 1 + g->d.level * b->sumLvl;
  return v;
}
int eff_has(Game *g, int stat, int target) {
  if (g->effDirty) effects_rebuild(g);
  return sB[stat][target].used;
}

/* ------------------------------------------------------------------ setup */
static void save_defaults(Save *s);
void game_new(Game *g, double wall) {
  memset(g, 0, sizeof *g);
  memcpy(g->s.magic, SAVE_MAGIC, 4);
  g->s.version = SAVE_VERSION;
  g->s.startDate = g->s.lastSave = wall;
  g->now = wall;
  g->s.lastInteraction = g->s.runStartedAt = wall;
  g->s.radRod = 0.5; // stats.ts default
  g->s.offlineEnabled = 1;
  g->rng = (uint32_t)(wall * 1000.0) | 1;
  save_defaults(&g->s);
  game_fix(g);
}

static double rnd_between(Game *g, double a, double b) { return a + (b - a) * game_rand(g); }

// save.bin of version 0.1.x (6 currencies, 221 achievements, 6 Quark items); same field order as Save up to pad[2]
typedef struct {
  char magic[4];
  int32_t version;
  CurState cur[6];
  int32_t genCount[NGEN];
  uint8_t genUnlocked[NGEN];
  int32_t keptGen[NGEN];
  uint8_t upg[NUPG];
  uint8_t skill[NSKILL];
  uint8_t photon[NPHOTON];
  uint8_t rad[NRAD];
  uint8_t ach[221];
  uint8_t quark[6];
  int32_t boosts[6];
  double totalXP;
  double clicksRun, clicksAll;
  int32_t protonisesAll, protonisesRun, electronizesAll, electronizesRun, ionizesAll;
  double genPurchasedAll, upgPurchasedAll, powerUpsCollected;
  double inGameTime, startDate, lastSave, lastInteraction, runStartedAt, highestAPS, highestAPSRun;
  ActivePowerUp pu[MAX_POWERUPS];
  int32_t npu;
  uint8_t odActive[NGEN];
  double odPaidUntil[NGEN];
  double radMass, radRod, radPeak;
  int32_t radUnlocked;
  uint8_t autoClick, autoClickPhotons, autoUpgrade, offlineEnabled;
  uint8_t autoBuy[NGEN];
  double quarks, colliderTotal, colliderReadyAt;
  uint8_t realmPhotons, realmRadiation;
  uint8_t pad[2];
  double reserve[32];
} SaveV1;

static void save_defaults(Save *s) {
  s->research = s->studying = s->observing = -1;
  s->forges = 1;
  s->tuning = 375;
  for (int i = 0; i < 4; i++) s->themeSel[i] = -1;
  s->bannerSel = -1;
}

int save_load(Save *dst, const void *buf, long len) {
  const char *b = buf;
  if (len < 8 || memcmp(b, SAVE_MAGIC, 4)) return 0;
  int32_t ver;
  memcpy(&ver, b + 4, 4);
  if (ver == SAVE_VERSION && len == (long)sizeof(Save)) {
    memcpy(dst, b, sizeof *dst);
    return 1;
  }
  if (ver != 1 || len != (long)sizeof(SaveV1)) return 0;
  static SaveV1 o;
  memcpy(&o, b, sizeof o);
  Save *s = dst;
  memset(s, 0, sizeof *s);
  memcpy(s->magic, SAVE_MAGIC, 4);
  s->version = SAVE_VERSION;
  for (int c = 0; c < 6; c++) { s->cur[c] = o.cur[c]; s->boosts[c] = o.boosts[c]; }
#define CP(f) memcpy(&s->f, &o.f, sizeof o.f)
  CP(genCount); CP(genUnlocked); CP(keptGen); CP(upg); CP(skill); CP(photon); CP(rad);
  for (int a = 0; a < 221; a++) if (o.ach[a] && ACH_V1[a] >= 0) s->ach[ACH_V1[a]] = 1;
  for (int q = 0; q < 6; q++) s->quark[q + 1] = o.quark[q]; // the third daily quest item comes first now
  CP(totalXP); CP(clicksRun); CP(clicksAll); CP(protonisesAll); CP(protonisesRun); CP(electronizesAll);
  CP(electronizesRun); CP(ionizesAll); CP(genPurchasedAll); CP(upgPurchasedAll); CP(powerUpsCollected);
  CP(inGameTime); CP(startDate); CP(lastSave); CP(lastInteraction); CP(runStartedAt); CP(highestAPS); CP(highestAPSRun);
  CP(pu); CP(npu); CP(odActive); CP(odPaidUntil); CP(radMass); CP(radRod); CP(radPeak); CP(radUnlocked);
  CP(autoClick); CP(autoClickPhotons); CP(autoUpgrade); CP(offlineEnabled); CP(autoBuy); CP(quarks);
  CP(colliderTotal); CP(colliderReadyAt); CP(realmPhotons); CP(realmRadiation);
#undef CP
  save_defaults(s);
  return 2;
}

void game_fix(Game *g) {
  Save *s = &g->s;
  for (int c = 0; c < CUR_COUNT; c++) {
    CurState *k = &s->cur[c];
    if (!(k->amount >= 0) || isinf(k->amount)) k->amount = 0;
    if (!(k->earnedRun >= 0)) k->earnedRun = 0;
    if (!(k->earnedAll >= 0)) k->earnedAll = 0;
  }
  if (s->npu < 0 || s->npu > MAX_POWERUPS) s->npu = 0;
  if (!(s->radRod >= 0 && s->radRod <= 1)) s->radRod = 0;
  if (!(s->radMass >= 0)) s->radMass = 0;
  for (int i = 0; i < NGEN; i++) if (s->genCount[i] < 0) s->genCount[i] = 0;
  // late game
  if (s->aperture < 0 || s->aperture > 80) s->aperture = 0;
  if (s->research < -1 || s->research >= NINSTR) s->research = -1;
  if (s->studying < -1 || s->studying >= NOBJ) s->studying = -1;
  if (s->observing < -1 || s->observing >= NOBJ) s->observing = -1;
  if (!(s->researchLeft >= 0)) s->researchLeft = 0;
  if (!(s->studyLeft >= 0)) s->studyLeft = 0;
  if (!(s->wideningLeft >= 0)) s->wideningLeft = 0;
  if (!(s->observeLeft >= 0)) s->observeLeft = 0;
  for (int o = 0; o < NOBJ; o++) {
    if (s->studies[o] < 0 || s->studies[o] > 1000) s->studies[o] = 0;
    if (!(s->skyClicks[o] >= 0)) s->skyClicks[o] = 0;
  }
  for (int c = 0; c < 4; c++) if (!(s->kills[c] >= 0)) s->kills[c] = 0;
  for (int z = 0; z < NELEM; z++) if (!(s->paid[z] >= 0)) s->paid[z] = 0;
  for (int k = 0; k < NSITE; k++) {
    if (s->sites[k].index < 0) s->sites[k].index = 0;
    if (s->sites[k].level < 0 || s->sites[k].level > 1000) s->sites[k].level = 0;
    if (!(s->sites[k].progress >= 0)) s->sites[k].progress = 0;
  }
  if (s->forges < 1 || s->forges > 5) s->forges = 1;
  if (s->tuning < 375 || s->tuning > 875) s->tuning = 375;
  if (s->nquests < 0 || s->nquests > 4) s->nquests = 0;
  for (int k = 0; k < 4; k++) {
    if (s->questIds[k] < 0 || s->questIds[k] >= NQUEST) s->questIds[k] = 0;
    if (s->themeSel[k] < -1 || s->themeSel[k] >= NTHEME) s->themeSel[k] = -1;
  }
  if (s->bannerSel < -1 || s->bannerSel >= NBANNER) s->bannerSel = -1;
  for (int q = 0; q < QM_CAP; q++) if (!(s->daily[q] >= 0)) s->daily[q] = 0;
  if (!g->rng) g->rng = 0x1234567u;
  g->effDirty = 1;
  g->higgsShownAt = -1;
  g->ionizeHold = 0;
  game_derive(g);
  g->higgsNext = g->now + rnd_between(g, g->d.puInterval[0], g->d.puInterval[1]);
  for (int i = 0; i < NGEN; i++) g->autoBuyNext[i] = 0;
  g->autoUpgradeNext = 0;
  if (g->fieldW <= 0) { g->fieldW = 440; g->fieldH = 440; }
}

/* ------------------------------------------------------------------ derived values */
double boost_mul(Game *g, int c) { return 1 + g->s.boosts[c] * 0.1; }
// RadiationManager.maxCpm with ChromaticManager.reactorCapBonus (Blue Coolant)
double rad_max_cpm(Game *g) {
  const Save *s = &g->s;
  return (1000 * (1 + s->rad[RU_COOLANT_PUMPS] * 0.5) + s->rad[RU_FUSION_IGNITION] * 1000) * (1 + 0.1 * s->prism[PR_BLUE_COOLANT]);
}

double collider_bonus(Game *g) { return floor(g->s.colliderTotal / 1000.0) * 0.001; }

static double rad_cpm_for(Game *g, double mass, double rod) {
  if (mass <= 0 || rod <= 0) return 0;
  double c = mass * rod * 10 * g->d.radEnrich;
  return c < g->d.radMaxCpm ? c : g->d.radMaxCpm;
}
static double rad_mult_for(Game *g, double cpm) {
  return cpm > 0 ? 1 + (cpm / 50) * (1 + g->d.radCrit) * (1 + 0.2 * g->s.rad[RU_ION_LATTICE]) : 1;
}

void game_derive(Game *g) {
  Save *s = &g->s;
  Derived *d = &g->d;
  if (g->effDirty) effects_rebuild(g);
  memset(d->feature, 0, sizeof d->feature);
  for (int k = 0; k < NSKILL; k++) if (s->skill[k] && SKILLS[k].feature < FT_COUNT) d->feature[SKILLS[k].feature] = 1;
  d->level = has_feature(g, FT_LEVELS) || s->totalXP > 0 ? level_from_xp(s->totalXP) : 0;
  d->levelXP = s->totalXP - xp_total_for_level(d->level);
  if (d->levelXP < 0) d->levelXP = 0;
  d->nextLevelXP = xp_for_level(d->level + 1);
  d->achCount = 0;
  for (int a = 0; a < NACH; a++) d->achCount += s->ach[a];
  d->genTotal = d->genLevels = d->typesOwned = 0;
  for (int i = 0; i < NGEN; i++) {
    d->genTotal += s->genCount[i];
    d->genLevels += gen_level(g, i);
    d->typesOwned += s->genCount[i] > 0;
  }
  d->photonLevels = 0;
  for (int p = 0; p < NPHOTON; p++) d->photonLevels += s->photon[p];

  // radiation (RadiationManager)
  d->radEnrich = (1 + s->rad[RU_ISOTOPIC_ENRICHMENT] * 0.25) * (1 + 0.1 * s->prism[PR_BLUE_ENRICHMENT]); // reactorOutputBonus
  d->radMaxCpm = rad_max_cpm(g);
  double moderator = 1 - s->rad[RU_GRAPHITE_MODERATORS] * 0.1;
  if (moderator < 0.2) moderator = 0.2;
  d->radDecayPct = BASE_DECAY_PERCENT * s->radRod * s->radRod * moderator;
  d->radRegen = s->rad[RU_BREEDER_REACTOR] * 0.2;
  d->radPreserve = s->rad[RU_MAGNETIC_CONFINEMENT] * 0.1 < 0.5 ? s->rad[RU_MAGNETIC_CONFINEMENT] * 0.1 : 0.5;
  d->radCrit = s->rad[RU_CHERENKOV_GLOW] * 0.05;
  d->radMassPerElectron = MASS_PER_ELECTRON * (1 + 0.25 * s->rad[RU_NEUTRON_REFLECTOR]);
  d->radCpm = rad_cpm_for(g, s->radMass, s->radRod);
  d->radMult = s->radUnlocked ? rad_mult_for(g, d->radCpm) : 1;

  // power-ups
  d->bonus = 1;
  for (int i = 0; i < s->npu; i++) d->bonus *= s->pu[i].mult;
  for (int k = 0; k < 2; k++) {
    double v = eff_value(g, ST_POWER_UP_INTERVAL, k ? 300.0 : 180.0, 0);
    d->puInterval[k] = v > PU_MIN_INTERVAL ? v : PU_MIN_INTERVAL;
  }
  d->puDurMul = eff_value(g, ST_POWER_UP_DURATION, 1, 0);
  d->puEffMul = eff_value(g, ST_POWER_UP_MULTIPLIER, 1, 0);

  // stability field
  double cap = eff_value(g, ST_STABILITY_CAPACITY, 1, 0), boost = eff_value(g, ST_STABILITY_BOOST, 2, 0);
  double speed = eff_value(g, ST_STABILITY_SPEED, 1, 0);
  d->stabMax = 1 + (boost - 1) * cap;
  d->stabTime = STABILITY_BASE_S * cap / speed;
  double pr = (g->now - s->lastInteraction) / d->stabTime;
  d->stabProgress = pr < 0 ? 0 : pr > 1 ? 1 : pr;
  // Vita 0.2.2: the field keeps working while a power-up runs (the original drops it to x1, a trap that punished
  // catching a Higgs Boson late in the game)
  d->stability = !has_feature(g, FT_STABILITY_FIELD) ? 1 : 1 + (d->stabMax - 1) * d->stabProgress;

  // production (generatorUnitProductions, atomsPerSecond)
  d->global = eff_value(g, ST_GLOBAL, 1, 0) * d->radMult;
  double common = d->global * d->bonus * d->stability;
  d->aps = 0;
  for (int i = 0; i < NGEN; i++) {
    double rate = eff_value(g, ST_GENERATOR, eff_value(g, ST_GENERATOR, GENS[i].rate, 0), i + 1);
    d->unit[i] = rate * pow(2.0, s->genCount[i] / (double)LEVEL_UP_COST) * pow(LEVEL_MUL, gen_level(g, i)) * common;
    d->prod[i] = s->genCount[i] * d->unit[i];
    d->aps += d->prod[i];
  }
  d->aps *= boost_mul(g, CUR_ATOMS);
  d->clickPower = (eff_value(g, ST_CLICK, 1, 0) + eff_value(g, ST_CLICK_APS, 0, 0) * d->aps) * d->bonus;
  d->autoCps = s->autoClick ? eff_value(g, ST_AUTO_CLICK, 0, 0) : 0;

  // prestige gains
  double atoms = s->cur[CUR_ATOMS].amount, protons = s->cur[CUR_PROTONS].amount;
  d->protonGain = atoms < PROTONS_ATOMS_REQUIRED ? 0
                  : eff_value(g, ST_PROTON_GAIN, floor(sqrt(atoms / PROTONS_ATOMS_REQUIRED)), 0) * boost_mul(g, CUR_PROTONS);
  double eb = protons < ELECTRONS_PROTONS_REQUIRED ? 0 : floor(1 + log10(protons / ELECTRONS_PROTONS_REQUIRED));
  d->electronGain = eb * eff_value(g, ST_ELECTRON_GAIN, 1, 0) * boost_mul(g, CUR_ELECTRONS);

  // photon realm
  d->photonSpawn = eff_value(g, ST_PHOTON_SPAWN_INTERVAL, 2000, 0) / 1000.0;
  d->photonLife = (5000 + eff_value(g, ST_PHOTON_DURATION, 0, 0)) / 1000.0;
  d->excitedLifeMul = eff_value(g, ST_EXCITED_PHOTON_DURATION, 1, 0);
  d->photonSize = eff_value(g, ST_PHOTON_SIZE, 1, 0);
  d->excitedChance = eff_value(g, ST_EXCITED_PHOTON_CHANCE, 0.002, 0);
  d->excitedDouble = eff_value(g, ST_EXCITED_PHOTON_DOUBLE, 0, 0);
  d->excitedFromMax = eff_value(g, ST_EXCITED_PHOTON_FROM_MAX, 0, 0);
  d->photonValue = eff_value(g, ST_PHOTON_VALUE, 0, 0);
  d->photonDouble = eff_value(g, ST_PHOTON_DOUBLE_CHANCE, 0, 0);
  d->photonAutoPer5 = s->autoClickPhotons ? eff_value(g, ST_PHOTON_AUTO_CLICK, 0, 0) : 0;

  // automation (autoBuyIntervals, autoUpgradeInterval)
  double aspeed = eff_value(g, ST_AUTO_SPEED, 1, 0);
  for (int i = 0; i < NGEN; i++) {
    d->autoBuyInterval[i] = 0;
    if (!eff_has(g, ST_AUTO_BUY, i + 1) || !s->autoBuy[i]) continue;
    double v = eff_value(g, ST_AUTO_BUY, AUTO_BASE_MS, i + 1);
    d->autoBuyInterval[i] = (v > AUTO_MIN_MS ? v : AUTO_MIN_MS) / aspeed / 1000.0;
  }
  d->autoUpgradeInterval = 0;
  if (s->autoUpgrade && eff_has(g, ST_AUTO_UPGRADE, 0)) {
    double v = eff_value(g, ST_AUTO_UPGRADE, AUTO_BASE_MS, 0);
    d->autoUpgradeInterval = (v > AUTO_MIN_MS ? v : AUTO_MIN_MS) / 1000.0;
  }
  late_derive(g);
}

/* ------------------------------------------------------------------ atoms, clicks */
static void add_atoms(Game *g, double a) {
  cur_add(g, CUR_ATOMS, a);
  daily_count(g, QM_ATOMSEARNED, a);
  if (a > 0 && has_feature(g, FT_LEVELS)) g->s.totalXP += a * XP_PER_ATOM * eff_value(g, ST_XP_GAIN, 1, 0);
}

static void increment_clicks(Game *g, int isAuto, double n) {
  g->s.clicksRun += n;
  g->s.clicksAll += n;
  daily_count(g, QM_CLICKS, n);
  if (!has_feature(g, isAuto ? FT_STABLE_ATOM_AUTO_CLICK : FT_STABLE_ATOM_CLICK)) g->s.lastInteraction = g->now;
}

void game_click_atom(Game *g) {
  add_atoms(g, g->d.clickPower);
  increment_clicks(g, 0, 1);
}

/* ------------------------------------------------------------------ generators */
double gen_cost(const Game *g, int i, double amount) {
  double next = GENS[i].cost * pow(GEN_COST_MUL, g->s.genCount[i]);
  return round(next * (pow(GEN_COST_MUL, amount) - 1) / (GEN_COST_MUL - 1));
}

double gen_max_affordable(const Game *g, int i) {
  double r = GEN_COST_MUL, next = GENS[i].cost * pow(r, g->s.genCount[i]), owned = g->s.cur[CUR_ATOMS].amount;
  double mx = floor(log(owned * (r - 1) / next + 1) / log(r));
  if (!isfinite(mx)) return mx;
  while (gen_cost(g, i, mx + 1) <= owned) mx++;
  while (mx > 0 && gen_cost(g, i, mx) > owned) mx--;
  return mx;
}

int gen_buy(Game *g, int i, double amount) {
  if (!(amount >= 1) || amount > 1e9 || amount != floor(amount)) return 0;
  if (!cur_spend(g, CUR_ATOMS, gen_cost(g, i, amount))) return 0;
  g->s.genCount[i] += (int)amount;
  g->s.genUnlocked[i] = 1;
  g->s.genPurchasedAll += amount;
  daily_count(g, QM_GENERATORSPURCHASED, amount);
  game_derive(g);
  return 1;
}

static double auto_buy_gen(Game *g, int i) {
  double mx = gen_max_affordable(g, i);
  if (!isfinite(mx)) return 0;
  double want = AUTO_BUY_BULK[g->s.photon[PH_AUTO_BUY_BULK] < 5 ? g->s.photon[PH_AUTO_BUY_BULK] : 4];
  double amount = want < mx ? want : mx;
  return amount >= 1 && gen_buy(g, i, amount) ? amount : 0;
}

/* ------------------------------------------------------------------ upgrades (upgrades.ts conditions) */
static int upg_cond_raw(Game *g, int u, int withGate) {
  const UpgDef *d = &UPGS[u];
  switch (d->cond) {
  case UC_NONE: return 1;
  case UC_NEVER: return 0;
  case UC_GEN_BOOST:
    if (!g->s.genUnlocked[d->condGen - 1]) return 0;
    return !withGate || g->s.protonisesAll >= (d->condArg - 1) / 5;
  case UC_GEN_COUNT100: return g->s.genCount[d->condGen - 1] >= 100;
  case UC_GEN_UNLOCKED: return g->s.genUnlocked[d->condGen - 1];
  case UC_FEATURE: return has_feature(g, d->condArg);
  case UC_SOUP: return !withGate || d->condArg == 1 || g->d.achCount > 10 * d->condArg;
  case UC_HIGGS_EARNED: return g->s.cur[CUR_HIGGS].earnedAll > 0;
  case UC_OWNS: return g->s.upg[d->condArg];
  case UC_SKILL: return g->s.skill[d->condArg];
  case UC_STAR5: return g->s.genCount[G_STAR - 1] >= 5;
  case UC_DEEP_RETENTION: return g->s.ionizesAll >= 5 && g->s.upg[d->condArg];
  case UC_IONIZES: return g->s.ionizesAll >= d->condArg;
  }
  return 1;
}
int upg_visible(Game *g, int u) { return upg_cond_raw(g, u, 1); }
int upg_gated(Game *g, int u, char *reason, int n) {
  if (upg_cond_raw(g, u, 1) || !upg_cond_raw(g, u, 0)) return 0;
  const UpgDef *d = &UPGS[u];
  if (reason) {
    if (d->cond == UC_SOUP) snprintf(reason, n, "Nächste Stufe ab %d Erfolgen", 10 * d->condArg + 1);
    else snprintf(reason, n, "Weitere Stufen nach dem nächsten Protonisieren");
  }
  return 1;
}

int upg_buy(Game *g, int u) {
  if (g->s.upg[u] || !upg_visible(g, u) || !cur_spend(g, UPGS[u].cur, UPGS[u].cost)) return 0;
  g->s.upg[u] = 1;
  g->s.upgPurchasedAll++;
  daily_count(g, QM_UPGRADESPURCHASED, 1);
  g->effDirty = 1;
  game_derive(g);
  return 1;
}

// purchaseAffordableUpgrades: cheapest first, conditions read once, one balance per currency
int upg_buy_all(Game *g, int currency) {
  static short cand[NUPG];
  int n = 0;
  for (int u = 0; u < NUPG; u++)
    if (!g->s.upg[u] && (currency < 0 || UPGS[u].cur == currency) && upg_visible(g, u)) cand[n++] = (short)u;
  for (int i = 1; i < n; i++) { // insertion sort by cost (stable like Array.sort)
    short v = cand[i];
    int j = i - 1;
    while (j >= 0 && UPGS[cand[j]].cost > UPGS[v].cost) { cand[j + 1] = cand[j]; j--; }
    cand[j + 1] = v;
  }
  double rem[CUR_COUNT];
  for (int c = 0; c < CUR_COUNT; c++) rem[c] = g->s.cur[c].amount;
  int bought = 0;
  for (int i = 0; i < n; i++) {
    const UpgDef *d = &UPGS[cand[i]];
    if (!(rem[d->cur] >= d->cost)) continue;
    rem[d->cur] -= d->cost;
    g->s.upg[cand[i]] = 1;
    bought++;
  }
  if (!bought) return 0;
  for (int c = 0; c < CUR_COUNT; c++) cur_remove(g, c, g->s.cur[c].amount - rem[c]);
  g->s.upgPurchasedAll += bought;
  daily_count(g, QM_UPGRADESPURCHASED, bought);
  g->effDirty = 1;
  game_derive(g);
  return bought;
}

/* ------------------------------------------------------------------ skills */
static void sync_unlocks(Game *g) {
  game_derive(g);
  if (has_feature(g, FT_RADIATION_REALM)) { g->s.radUnlocked = 1; g->s.realmRadiation = 1; }
  if (has_feature(g, FT_PURPLE_REALM)) g->s.realmPhotons = 1;
}

int skill_can(Game *g, int k) {
  const SkillDef *s = &SKILLS[k];
  if (g->s.skill[k]) return 0;
  for (int r = 0; r < s->nreq; r++) if (!g->s.skill[s->req[r]]) return 0;
  if (k == SK_hoverCollection) {
    int owned = 0;
    for (int p = 0; p < NPHOTON; p++) owned += g->s.photon[p] > 0;
    if (owned < 1) return 0;
  }
  return g->s.cur[s->cur].amount >= s->cost;
}

int skill_buy(Game *g, int k) {
  if (!skill_can(g, k) || !cur_spend(g, SKILLS[k].cur, SKILLS[k].cost)) return 0;
  g->s.skill[k] = 1;
  g->effDirty = 1;
  // a fresh automation starts on: the original's settings default to off, but on the Vita every toggle costs a trip
  // to the Automatik tab, so the first purchase switches it on (it can be turned off there)
  if (k == SK_autoClicker) g->s.autoClick = 1;
  if (k == SK_autoUpgrade) g->s.autoUpgrade = 1;
  for (int i = 0; i < NGEN; i++) if (k == SK_moleculeAutoBuy + i) g->s.autoBuy[i] = 1;
  sync_unlocks(g);
  return 1;
}

/* ------------------------------------------------------------------ photon upgrades (photonUpgrades.ts) */
double photon_cost(int p, int level) { return ceil(PHOTONS[p].baseCost * pow(PHOTONS[p].costMul, level)); }
int photon_visible(Game *g, int p) {
  switch (PHOTONS[p].cond) {
  case PC_HAS_AUTOBUY: { for (int i = 1; i <= NGEN; i++) if (eff_has(g, ST_AUTO_BUY, i)) return 1; return 0; }
  case PC_ELECTRONS_GT0: return g->s.cur[CUR_ELECTRONS].amount > 0;
  case PC_ELECTRONS_10: return g->s.cur[CUR_ELECTRONS].amount >= 10;
  case PC_OFFLINE: return has_feature(g, FT_OFFLINE_PROGRESS);
  case PC_THREE_UPGRADES: { int n = 0; for (int k = 0; k < NPHOTON; k++) n += g->s.photon[k] > 0; return n >= 3; }
  case PC_HAS_EFFICIENCY: return g->s.photon[PH_PHOTON_EFFICIENCY] > 0;
  case PC_PROTONS_GT0: return g->s.cur[CUR_PROTONS].amount > 0;
  case PC_PROTONS_5: return g->s.cur[CUR_PROTONS].amount >= 5;
  case PC_EXCITED_EARNED: return g->s.cur[CUR_EXCITED].earnedAll > 0;
  }
  return 1;
}
int photon_buy(Game *g, int p) {
  int l = g->s.photon[p];
  if (l >= PHOTONS[p].maxLevel || !photon_visible(g, p)) return 0;
  if (!cur_spend(g, PHOTONS[p].excited ? CUR_EXCITED : CUR_PHOTONS, photon_cost(p, l))) return 0;
  g->s.photon[p] = (uint8_t)(l + 1);
  g->effDirty = 1;
  game_derive(g);
  return 1;
}

/* ------------------------------------------------------------------ radiation (RadiationManager) */
double rad_cost(int r, int level) { return floor(RADS[r].baseCost * pow(RADS[r].costMul, level)); }
int rad_visible(Game *g, int r) { return g->s.ionizesAll >= RADS[r].ionizes; }
int rad_buy(Game *g, int r) {
  int l = g->s.rad[r];
  if (!g->s.radUnlocked || l >= RADS[r].maxLevel || !rad_visible(g, r)) return 0;
  if (!cur_spend(g, CUR_ELECTRONS, rad_cost(r, l))) return 0;
  g->s.rad[r] = (uint8_t)(l + 1);
  game_derive(g);
  return 1;
}
int rad_inject(Game *g, double e) {
  if (!g->s.radUnlocked || !(e > 0) || g->s.cur[CUR_ELECTRONS].amount < e) return 0;
  cur_remove(g, CUR_ELECTRONS, e);
  g->s.radMass += e * g->d.radMassPerElectron;
  daily_count(g, QM_FUELINJECTED, e * g->d.radMassPerElectron);
  game_derive(g);
  return 1;
}
void rad_set_rod(Game *g, double l) {
  g->s.radRod = l < 0 ? 0 : l > 1 ? 1 : l;
  game_derive(g);
}
double game_ionize_cpm(Game *g) { return IONIZE_CPM + IONIZE_CPM_STEP * g->s.ionizesAll; }
int game_ionize_ready(Game *g) { return g->ionizeHold >= IONIZE_HOLD_S; }
double game_ionize_hold(Game *g) { return g->ionizeHold; }

static void rad_tick(Game *g, double sec) {
  Save *s = &g->s;
  if (!s->radUnlocked || s->radMass <= 0) {
    if (!game_ionize_ready(g)) g->ionizeHold = 0;
    return;
  }
  s->radMass += g->d.radRegen * sec;
  double decay = s->radMass * g->d.radDecayPct * sec;
  if (g->d.radPreserve > 0 && game_rand(g) < g->d.radPreserve) decay *= 0.5;
  s->radMass = s->radMass - decay > 0 ? s->radMass - decay : 0;
  double cpm = rad_cpm_for(g, s->radMass, s->radRod);
  if (cpm > s->radPeak) s->radPeak = cpm;
  if (!game_ionize_ready(g)) g->ionizeHold = cpm >= game_ionize_cpm(g) ? g->ionizeHold + sec : 0;
}

// tickOffline: closed form of the mass over `sec`, returns the multiplier at the average mass
static double sAvgCpm; // CPM at the average mass of the last rad_tick_offline (offlineAvgCpm)
static double rad_tick_offline(Game *g, double sec) {
  Save *s = &g->s;
  sAvgCpm = 0;
  if (!s->radUnlocked || s->radMass <= 0) return rad_mult_for(g, rad_cpm_for(g, s->radMass, s->radRod));
  double k = g->d.radDecayPct * (1 - 0.5 * g->d.radPreserve), R = g->d.radRegen, avg = s->radMass;
  if (sec > 0) {
    if (k > 1e-6) {
      double eq = R / k, m0 = s->radMass, ex = exp(-k * sec);
      avg = eq + (m0 - eq) / (k * sec) * (1 - ex);
      s->radMass = eq + (m0 - eq) * ex;
    } else {
      double fin = s->radMass + R * sec;
      avg = (s->radMass + fin) / 2;
      s->radMass = fin;
    }
  }
  sAvgCpm = rad_cpm_for(g, avg, s->radRod);
  return rad_mult_for(g, sAvgCpm);
}

/* ------------------------------------------------------------------ quark shop (offline replacement) */
int quark_buy(Game *g, int q) {
  if (g->s.quark[q] || g->s.quarks < QUARKS[q].cost) return 0;
  g->s.quarks -= QUARKS[q].cost;
  g->s.quark[q] = 1;
  g->effDirty = 1;
  game_derive(g);
  return 1;
}
int quark_refund(Game *g, int q) { // the original refunds boosts in full
  if (!g->s.quark[q]) return 0;
  g->s.quarks += QUARKS[q].cost;
  g->s.quark[q] = 0;
  g->effDirty = 1;
  game_derive(g);
  return 1;
}

/* ------------------------------------------------------------------ prestige */
// resetLayer: stats of layer 1..layer go back to their defaults (stats.ts), currencies of those layers too
static void reset_layer(Game *g, int layer) {
  Save *s = &g->s;
  int keepBoosts = s->quark[QK_CONVENIENCE_KEEP_CURRENCY_BOOSTS];
  if (layer >= 1) { // PROTONIZER
    s->npu = 0;
    if (!keepBoosts) memset(s->boosts, 0, sizeof s->boosts);
    memset(s->genCount, 0, sizeof s->genCount);
    memset(s->genUnlocked, 0, sizeof s->genUnlocked);
    memset(s->keptGen, 0, sizeof s->keptGen);
    memset(s->odActive, 0, sizeof s->odActive);
    memset(s->odPaidUntil, 0, sizeof s->odPaidUntil);
    s->clicksRun = 0;
    s->totalXP = 0;
    memset(s->upg, 0, sizeof s->upg);
    s->cur[CUR_ATOMS].amount = s->cur[CUR_ATOMS].earnedRun = 0;
  }
  if (layer >= 2) { // ELECTRONIZE
    s->highestAPSRun = 0;
    s->protonisesRun = 0;
    s->cur[CUR_PROTONS].amount = s->cur[CUR_PROTONS].earnedRun = 0;
  }
  if (layer >= 3) { // PHOTON_REALM currencies
    s->cur[CUR_PHOTONS].amount = s->cur[CUR_PHOTONS].earnedRun = 0;
    s->cur[CUR_EXCITED].amount = s->cur[CUR_EXCITED].earnedRun = 0;
  }
  if (layer >= 4) memset(s->rad, 0, sizeof s->rad); // RADIATION_REALM
}

static int keeps_generators(Game *g, int layer) {
  if (layer == 1) return g->s.upg[U_ELECTRON_KEEP_GENERATORS] || g->s.upg[U_ELECTRON_KEEP_GENERATORS_DEEP];
  return layer == 2 && g->s.upg[U_ELECTRON_KEEP_GENERATORS_DEEP];
}

static void prestige(Game *g, int layer, int gainCur, double gain) {
  Save *s = &g->s;
  uint8_t keepUpg[NUPG];
  for (int u = 0; u < NUPG; u++) keepUpg[u] = s->upg[u] && (UPGS[u].cur == CUR_PROTONS || UPGS[u].cur == CUR_ELECTRONS);
  int keep = keeps_generators(g, layer);
  int32_t gc[NGEN];
  uint8_t gu[NGEN], oa[NGEN];
  double op[NGEN];
  memcpy(gc, s->genCount, sizeof gc); memcpy(gu, s->genUnlocked, sizeof gu);
  memcpy(oa, s->odActive, sizeof oa); memcpy(op, s->odPaidUntil, sizeof op);
  reset_layer(g, layer);
  memcpy(s->upg, keepUpg, sizeof keepUpg);
  if (keep) {
    memcpy(s->genCount, gc, sizeof gc); memcpy(s->genUnlocked, gu, sizeof gu);
    memcpy(s->odActive, oa, sizeof oa); memcpy(s->odPaidUntil, op, sizeof op);
    for (int i = 0; i < NGEN; i++) s->keptGen[i] = gc[i];
  }
  if (gainCur >= 0) cur_add(g, gainCur, gain);
  s->lastInteraction = s->runStartedAt = g->now;
  g->effDirty = 1;
  g->ncircles = 0;
  game_derive(g);
}

int game_protonize(Game *g) {
  if (g->s.cur[CUR_ATOMS].amount < PROTONS_ATOMS_REQUIRED) return 0;
  double gain = g->d.protonGain;
  g->s.protonisesAll++;
  g->s.protonisesRun++;
  daily_count(g, QM_PROTONISES, 1);
  prestige(g, 1, CUR_PROTONS, gain);
  cur_add(g, CUR_ATOMS, eff_value(g, ST_START_ATOMS, 0, 0));
  game_derive(g);
  g->events[EV_PROTONIZE]++;
  return 1;
}

int game_electronize(Game *g) {
  if (g->s.cur[CUR_PROTONS].amount < ELECTRONS_PROTONS_REQUIRED) return 0;
  double gain = g->d.electronGain;
  g->s.electronizesAll++;
  g->s.electronizesRun++;
  daily_count(g, QM_ELECTRONIZES, 1);
  prestige(g, 2, CUR_ELECTRONS, gain);
  g->events[EV_ELECTRONIZE]++;
  return 1;
}

// Layer 4 (GameManager.ionize): pays the Starlight flash sized by the run's peak CPM, opens the Cosmos and the Prism.
int game_ionize(Game *g) {
  if (!game_ionize_ready(g)) return 0;
  double peak = g->s.radPeak < g->d.radMaxCpm ? g->s.radPeak : g->d.radMaxCpm; // flashCpm
  double line = game_ionize_cpm(g);
  g->s.ionizesAll++;
  late_ionize_flash(g, peak, line);
  prestige(g, 4, -1, 0);
  cur_remove(g, CUR_ELECTRONS, g->s.cur[CUR_ELECTRONS].amount);
  g->s.electronizesRun = 0;
  g->s.radRod = 0; g->s.radMass = 0; g->s.radPeak = 0;
  g->ionizeHold = 0;
  game_derive(g);
  g->events[EV_IONIZE]++;
  return 1;
}

/* ------------------------------------------------------------------ currency boosts */
int boost_points_total(Game *g) { return g->d.genLevels; }
int boost_points_used(Game *g) { int n = 0; for (int c = 0; c < CUR_COUNT; c++) n += g->s.boosts[c]; return n; }
int boost_add(Game *g, int c) {
  if (boost_points_total(g) - boost_points_used(g) <= 0 || g->s.boosts[c] >= MAX_BOOST_POINTS) return 0;
  g->s.boosts[c]++;
  game_derive(g);
  return 1;
}
int boost_remove(Game *g, int c) {
  if (g->s.boosts[c] <= 0) return 0;
  g->s.boosts[c]--;
  game_derive(g);
  return 1;
}
void boost_assign_all(Game *g, int c) {
  int free = boost_points_total(g) - boost_points_used(g), room = MAX_BOOST_POINTS - g->s.boosts[c];
  int add = free < room ? free : room;
  if (add > 0) g->s.boosts[c] += add;
  game_derive(g);
}
// splitCurrencyBoostsEvenly over the currencies the player has earned
void boost_split_even(Game *g) {
  int list[CUR_COUNT], n = 0;
  for (int c = 0; c < CUR_COUNT; c++) if (c != CUR_HIGGS && g->s.cur[c].earnedAll > 0) list[n++] = c;
  if (!n) return;
  int b[CUR_COUNT] = { 0 }, rem = boost_points_total(g);
  for (int i = 0; rem > 0 && i < n * MAX_BOOST_POINTS; i++) {
    int c = list[i % n];
    if (b[c] >= MAX_BOOST_POINTS) continue;
    b[c]++;
    rem--;
  }
  memcpy(g->s.boosts, b, sizeof b);
  game_derive(g);
}

/* ------------------------------------------------------------------ overdrive */
int overdrive_toggle(Game *g, int i) {
  Save *s = &g->s;
  if (s->odActive[i]) { s->odActive[i] = 0; game_derive(g); return 1; }
  if (!has_feature(g, FT_OVERDRIVE) || s->genCount[i] < 1) return 0;
  if (g->now >= s->odPaidUntil[i]) {
    if (!cur_spend(g, CUR_HIGGS, 1)) return 0;
    s->odPaidUntil[i] = g->now + OVERDRIVE_PERIOD;
  }
  s->odActive[i] = 1;
  game_derive(g);
  return 1;
}
static void overdrive_renew(Game *g, int i, double now) {
  Save *s = &g->s;
  if (!s->odActive[i] || now < s->odPaidUntil[i]) return;
  int paid = cur_spend(g, CUR_HIGGS, 1);
  double until = (now - s->odPaidUntil[i] > OVERDRIVE_PERIOD ? now : s->odPaidUntil[i]) + OVERDRIVE_PERIOD;
  if (paid) s->odPaidUntil[i] = until;
  else s->odActive[i] = 0;
}

/* ------------------------------------------------------------------ collider (offline ring) */
int collider_inject(Game *g) {
  if (!has_feature(g, FT_COLLIDER) || g->now < g->s.colliderReadyAt) return 0;
  g->s.colliderTotal += COLLIDER_PER_INJECT;
  g->s.colliderReadyAt = g->now + COLLIDER_COOLDOWN;
  game_derive(g);
  return 1;
}

/* ------------------------------------------------------------------ power-ups (Bonus.svelte) */
int higgs_collect(Game *g) {
  Save *s = &g->s;
  if (g->higgsShownAt < 0) return 0;
  const PowerUpDef *p = &POWERUPS[g->higgsPu];
  if (s->npu < MAX_POWERUPS) s->pu[s->npu++] = (ActivePowerUp){ p->multiplier * g->d.puEffMul, p->duration * g->d.puDurMul, g->now };
  s->powerUpsCollected++;
  daily_count(g, QM_POWERUPSCOLLECTED, 1);
  daily_count(g, QM_HIGGSBOSONSCOLLECTED, 1);
  if (s->cur[CUR_ATOMS].earnedRun == 0) ach_unlock(g, ACH_HIGGS_NO_ATOMS);
  cur_add(g, CUR_HIGGS, 1);
  // Vita 0.2.2: catching a boson never resets the Stability Field (the original's "Calm catch" rule always applies)
  if (game_rand(g) < 1.0 / 300) s->quarks += 1; // QuarksManager.collectHiggsBoson: 1 in 300 bosons releases a Quark
  g->higgsShownAt = -1;
  g->higgsNext = g->now + rnd_between(g, g->d.puInterval[0], g->d.puInterval[1]);
  g->events[EV_POWERUP]++;
  game_derive(g);
  return 1;
}

static void higgs_update(Game *g) {
  if (g->higgsShownAt >= 0) {
    if (g->now - g->higgsShownAt >= HIGGS_VISIBLE_S) {
      g->higgsShownAt = -1;
      g->higgsNext = g->now + rnd_between(g, g->d.puInterval[0], g->d.puInterval[1]);
    }
    return;
  }
  if (g->now >= g->higgsNext) {
    g->higgsShownAt = g->now;
    g->higgsX = (float)game_rand(g);
    g->higgsY = (float)game_rand(g);
    g->higgsPu = (int)(game_rand(g) * NPOWERUP) % NPOWERUP;
    g->events[EV_HIGGS_SPAWN]++;
  }
}

/* ------------------------------------------------------------------ photon field (PhotonRealm.svelte) */
static void photon_spawn(Game *g) {
  if (g->ncircles >= MAX_CIRCLES) return;
  Derived *d = &g->d;
  Circle *c = &g->circles[g->ncircles++];
  int ex = game_rand(g) < d->excitedChance;
  double baseSize = game_rand(g) * 50 + 30;
  double basePh = floor(game_rand(g) * 10) + 1;
  double fin = ex ? (game_rand(g) < d->excitedDouble ? 2 : 1) + (10 + d->photonValue) * d->excitedFromMax
                  : game_rand(g) < d->photonDouble ? (basePh + d->photonValue) * 2 : basePh + d->photonValue;
  c->excited = (uint8_t)ex;
  c->size = (float)(baseSize * d->photonSize);
  c->photons = floor(fin);
  c->life = 0;
  c->maxLife = ex ? d->photonLife * d->excitedLifeMul : d->photonLife;
  float m = 80; // MAX_SIZE margin
  float w = g->fieldW - 2 * m, h = g->fieldH - 2 * m;
  c->x = (float)(game_rand(g) * (w > 1 ? w : 1) + m);
  c->y = (float)(game_rand(g) * (h > 1 ? h : 1) + m);
  c->rot = (float)(game_rand(g) * 6.2832);
  c->spin = (float)((game_rand(g) < 0.5 ? -1 : 1) * (10 + game_rand(g) * 20) * 3.14159 / 180);
  c->phase = (float)(game_rand(g) * 6.2832);
}

static double circle_value(Game *g, const Circle *c) {
  return floor(eff_value(g, c->excited ? ST_EXCITED_PHOTON_STABILITY : ST_PHOTON_STABILITY, c->photons, 0));
}

int photon_click(Game *g, int idx, int isAuto) {
  if (idx < 0 || idx >= g->ncircles) return 0;
  Circle c = g->circles[idx];
  double v = circle_value(g, &c);
  if (c.excited) {
    cur_add(g, CUR_EXCITED, v * boost_mul(g, CUR_EXCITED));
    g->events[EV_EXCITED]++;
    // PhotonRealm.clickCircle: Prism Resonance strikes a colored photon, Prism Excitation releases one where the circle was
    if (g->d.prismOpen) {
      if (g->nchroma > 0 && game_rand(g) < 0.1 * g->s.prism[PR_PRISM_RESONANCE]) chroma_hit(g, (int)(game_rand(g) * g->nchroma) % g->nchroma, 0);
      if (game_rand(g) < 0.01 * g->s.prism[PR_PRISM_EXCITATION]) chroma_spawn(g, 1, c.x, c.y);
    }
  }
  else { cur_add(g, CUR_PHOTONS, v * boost_mul(g, CUR_PHOTONS)); g->events[EV_PHOTON]++; }
  g->circles[idx] = g->circles[--g->ncircles];
  if (g->s.photon[PH_EXCITED_STABILIZATION] > 0 && !has_feature(g, isAuto ? FT_STABLE_PHOTON_AUTO_CLICK : FT_STABLE_PHOTON_CLICK))
    g->s.lastInteraction = g->now;
  return 1;
}

static void photon_update(Game *g, double dt) {
  if (!g->s.realmPhotons) { g->ncircles = 0; return; }
  int alive = 0;
  for (int i = 0; i < g->ncircles; i++) {
    Circle *c = &g->circles[i];
    c->life += dt;
    c->rot += c->spin * (float)dt;
    if (c->life < c->maxLife) g->circles[alive++] = *c;
  }
  g->ncircles = alive;
  g->photonSpawnAcc += dt;
  double iv = g->d.photonSpawn > 0.02 ? g->d.photonSpawn : 0.02;
  while (g->photonSpawnAcc >= iv) { g->photonSpawnAcc -= iv; photon_spawn(g); }
  double per5 = g->d.photonAutoPer5;
  if (per5 > 0) {
    g->photonAutoAcc += dt;
    double aiv = 5.0 / per5;
    while (g->photonAutoAcc >= aiv) {
      g->photonAutoAcc -= aiv;
      int allowEx = g->s.photon[PH_EXCITED_AUTO_CLICK] > 0, valid[MAX_CIRCLES], n = 0;
      for (int i = 0; i < g->ncircles; i++) if (allowEx || !g->circles[i].excited) valid[n++] = i;
      // simulateClick: colored photons share the draw with the circles, one auto-click chips at their HP
      int targets = n + g->nchroma;
      if (targets) {
        int pick = (int)(game_rand(g) * targets) % targets;
        if (pick >= n) chroma_hit(g, pick - n, 1);
        else photon_click(g, valid[pick], 1);
      }
    }
  } else g->photonAutoAcc = 0;
}

/* ------------------------------------------------------------------ achievements */
void ach_unlock(Game *g, int a) {
  if (g->s.ach[a]) return;
  g->s.ach[a] = 1;
  daily_count(g, QM_ACHIEVEMENTSUNLOCKED, 1);
  g->s.quarks += 1; // QUARK_ACHIEVEMENT_REWARD, claimed at once (no server)
  g->lastAch = a;
  g->events[EV_ACH]++;
  g->d.achCount++;
}

static int ach_met(Game *g, int a) {
  const AchDef *d = &ACHS[a];
  const Save *s = &g->s;
  double n = d->n;
  switch (d->kind) {
  case AC_GEN_COUNT: return s->genCount[d->arg - 1] >= n;
  case AC_TOTAL_GENS: return g->d.genTotal >= n;
  case AC_GEN_LEVELS: return g->d.genLevels >= n;
  case AC_APS: return g->d.aps >= n;
  case AC_CLICKS: return s->clicksAll >= n;
  case AC_LEVEL: return g->d.level >= n;
  case AC_PROTONISES: return s->protonisesAll >= n;
  case AC_ELECTRONIZES: return s->electronizesAll >= n;
  case AC_IONIZES: return s->ionizesAll >= n;
  case AC_EARNED: return s->cur[d->arg].earnedAll >= n;
  case AC_FIRST_BOOST: return boost_points_used(g) >= 1;
  case AC_MAX_BOOST: { for (int c = 0; c < CUR_COUNT; c++) if (s->boosts[c] >= 20) return 1; return 0; }
  case AC_PHOTON_LEVELS: return g->d.photonLevels >= n;
  case AC_RAD_MASS: return s->radMass >= n;
  case AC_RAD_POWER: return s->radRod >= 1;
  case AC_RAD_CPM: return g->d.radCpm >= n;
  case AC_RAD_UPGRADES: { int k = 0; for (int r = 0; r < NRAD; r++) k += s->rad[r]; return k >= n; }
  case AC_FLAG: return 0;
  case AC_SKILL_MASTER: { for (int k = 0; k < NSKILL; k++) if (!s->skill[k]) return 0; return 1; }
  case AC_PLAYTIME: return s->inGameTime >= n;
  case AC_SINCE_START: return g->now - s->startDate >= n;
  case AC_SPECTRUM: { for (int c = 0; c < 3; c++) if (spectrum_level(g, c) < n) return 0; return 1; }
  case AC_DISCOVERIES: return g->d.discoveredN >= n;
  case AC_INSTRUMENT: return s->instruments[d->arg];
  case AC_STUDIES: return g->d.studyLevels >= n;
  case AC_SKY_CLICKS: return s->skyClicks[d->arg] >= n;
  case AC_GUEST_STARS: return s->guestStars >= n;
  case AC_NEUTRINOS: return s->neutrinos >= n;
  case AC_MINIMALIST: {
    double start = s->protonisesRun > 0 ? eff_value(g, ST_START_ATOMS, 0, 0) : 0;
    if (s->cur[CUR_ATOMS].earnedRun - start < n) return 0;
    for (int u = 0; u < NUPG; u++) if (s->upg[u] && UPGS[u].cur == CUR_ATOMS) return 0;
    return 1;
  }
  }
  return 0;
}

/* ------------------------------------------------------------------ the tick */
static void drop_expired_powerups(Game *g) {
  Save *s = &g->s;
  int k = 0;
  for (int i = 0; i < s->npu; i++) if (g->now - s->pu[i].start < s->pu[i].dur) s->pu[k++] = s->pu[i];
  s->npu = k;
}

static void sanitize(Game *g) {
  for (int c = 0; c < CUR_COUNT; c++) {
    CurState *k = &g->s.cur[c];
    if (k->amount != k->amount) k->amount = 0;
    if (k->amount > 1.7e308) k->amount = 1.7e308;
    if (k->earnedRun > 1.7e308 || k->earnedRun != k->earnedRun) k->earnedRun = 1.7e308;
    if (k->earnedAll > 1.7e308 || k->earnedAll != k->earnedAll) k->earnedAll = 1.7e308;
  }
  if (g->s.totalXP != g->s.totalXP || g->s.totalXP > 1.7e308) g->s.totalXP = 1.7e308;
}

void game_update(Game *g, double dt) {
  Save *s = &g->s;
  if (dt < 0) dt = 0;
  if (dt > 1) dt = 1; // longer gaps are paid by game_offline
  g->now += dt;
  s->inGameTime += dt;
  game_derive(g);
  Derived *d = &g->d;
  int levelBefore = d->level;
  // production and the auto-clicker (tick + the +page.svelte commit loop)
  if (d->aps > 0) add_atoms(g, d->aps * dt);
  if (d->autoCps > 0) {
    add_atoms(g, d->clickPower * d->autoCps * dt);
    g->autoClickAcc += d->autoCps * dt;
    double n = floor(g->autoClickAcc + 1e-9);
    if (n >= 1) { g->autoClickAcc -= n; increment_clicks(g, 1, n); }
  }
  if (d->aps > s->highestAPS) s->highestAPS = d->aps;
  if (d->aps > s->highestAPSRun) s->highestAPSRun = d->aps;
  // 1 Hz parts of GameManager.tick
  g->radAcc += dt;
  while (g->radAcc >= 1.0) {
    g->radAcc -= 1.0;
    rad_tick(g, 1.0);
    for (int i = 0; i < NGEN; i++) if (s->odActive[i] && has_feature(g, FT_OVERDRIVE)) overdrive_renew(g, i, g->now);
  }
  drop_expired_powerups(g);
  higgs_update(g);
  photon_update(g, dt);
  late_tick(g, dt);
  // automation (autoBuy.svelte.ts / autoUpgrade.svelte.ts)
  game_derive(g);
  for (int i = 0; i < NGEN; i++) {
    double iv = d->autoBuyInterval[i];
    if (iv <= 0) { g->autoBuyNext[i] = 0; continue; }
    if (g->autoBuyNext[i] <= 0) g->autoBuyNext[i] = g->now + iv;
    else if (g->now >= g->autoBuyNext[i]) {
      if (auto_buy_gen(g, i) > 0) g->events[EV_AUTOBUY]++;
      g->autoBuyNext[i] = g->autoBuyNext[i] + iv > g->now ? g->autoBuyNext[i] + iv : g->now;
    }
  }
  if (d->autoUpgradeInterval > 0) {
    if (g->autoUpgradeNext <= 0) g->autoUpgradeNext = g->now + d->autoUpgradeInterval;
    else if (g->now >= g->autoUpgradeNext) {
      int n = upg_buy_all(g, -1);
      if (n > 0) { g->events[EV_AUTOUPGRADE]++; g->lastAutoUpgrades = n; }
      g->autoUpgradeNext = g->now + d->autoUpgradeInterval;
    }
  } else g->autoUpgradeNext = 0;
  // achievements, once per second like the original sweep
  g->achAcc += dt;
  if (g->achAcc >= 1.0) {
    g->achAcc = 0;
    game_derive(g);
    for (int a = 0; a < NACH; a++) if (!s->ach[a] && ach_met(g, a)) ach_unlock(g, a);
    g->effDirty |= 0; // Atom Soup reads achCount live
  }
  sanitize(g);
  game_derive(g);
  if (d->level > levelBefore && levelBefore > 0) g->events[EV_LEVEL]++;
}

/* ------------------------------------------------------------------ offline progress (offlineProgress.ts) */
double offline_cap(Game *g) {
  double cap = OFFLINE_BASE_S;
  static const int ids[5] = { U_OFFLINE_CAP_12H, U_OFFLINE_CAP_1D, U_OFFLINE_CAP_1_5D, U_OFFLINE_CAP_2D, U_OFFLINE_CAP_3D };
  static const double hours[5] = { 12, 24, 36, 48, 72 };
  for (int k = 0; k < 5; k++) if (g->s.upg[ids[k]] && hours[k] * 3600 > cap) cap = hours[k] * 3600;
  return cap;
}

void game_offline(Game *g, double away, OfflineSummary *sum) {
  Save *s = &g->s;
  memset(sum, 0, sizeof *sum);
  sum->awaySec = away;
  if (!s->offlineEnabled || !has_feature(g, FT_OFFLINE_PROGRESS)) return;
  drop_expired_powerups(g);
  game_derive(g);
  double cap = offline_cap(g), applied = away < cap ? away : cap;
  sum->capSec = cap;
  if (applied < OFFLINE_MIN_S) return;
  sum->appliedSec = applied;
  Derived *d = &g->d;
  double before[CUR_COUNT];
  for (int c = 0; c < CUR_COUNT; c++) before[c] = s->cur[c].amount;
  int levelBefore = d->level;
  double xpBefore = s->totalXP;
  int atomAuto = has_feature(g, FT_OFFLINE_AUTO_CLICK) && s->autoClick && d->autoCps > 0;
  int photonOffline = s->photon[PH_OFFLINE_PROGRESS] > 0;
  int autoUpg = has_feature(g, FT_OFFLINE_AUTO_UPGRADE) && s->autoUpgrade;
  int photonAuto = photonOffline && s->autoClickPhotons;
  double nextBuy[NGEN], ivBuy[NGEN];
  for (int i = 0; i < NGEN; i++) {
    ivBuy[i] = photonOffline && d->autoBuyInterval[i] > 0 ? d->autoBuyInterval[i] * OFFLINE_AUTO_FACTOR : 0;
    nextBuy[i] = ivBuy[i];
  }
  double ivUpg = autoUpg ? d->autoUpgradeInterval * OFFLINE_AUTO_FACTOR : 0, nextUpg = ivUpg;
  // Vita 0.2.2: Overdrive pauses while the game is closed (the original kept paying 1 Higgs Boson per generator and
  // 5 minutes and emptied the balance without a word); the paid time is kept for the return
  uint8_t odKeep[NGEN];
  memcpy(odKeep, s->odActive, sizeof odKeep);
  for (int i = 0; i < NGEN; i++) if (s->odActive[i]) { sum->odPaused++; s->odPaidUntil[i] += away; }
  memset(s->odActive, 0, sizeof s->odActive);
  sum->radMassBefore = s->radMass;
  double elapsed = 0, atomsGained = 0, autoClicks = 0, radSum = 0, cpmSum = 0;
  sOffline = 1;
  int radSteps = 0;
  const double eps = 1e-4;
  while (elapsed < applied) {
    double next = applied;
    for (int i = 0; i < NGEN; i++) if (ivBuy[i] > 0 && nextBuy[i] < next) next = nextBuy[i];
    if (ivUpg > 0 && nextUpg < next) next = nextUpg;
    double step = (next < applied ? next : applied) - elapsed;
    if (step > 0) {
      game_derive(g);
      double rate = atomAuto ? d->autoCps / OFFLINE_AUTO_FACTOR : 0;
      double prodNoRad = d->aps / d->radMult;
      double rm = rad_tick_offline(g, step);
      radSum += rm;
      cpmSum += sAvgCpm * step;
      radSteps++;
      double income = (prodNoRad * rm + rate * d->clickPower) * OFFLINE_INCOME * step;
      if (income > 0) { atomsGained += income; cur_add(g, CUR_ATOMS, income); }
      autoClicks += rate * OFFLINE_INCOME * step;
      elapsed += step;
    }
    if (elapsed + eps >= applied) break;
    game_derive(g);
    if (ivUpg > 0 && nextUpg <= elapsed + eps) { sum->upgradesBought += upg_buy_all(g, -1); nextUpg += ivUpg; }
    for (int i = 0; i < NGEN; i++)
      if (ivBuy[i] > 0 && nextBuy[i] <= elapsed + eps) { sum->gensBought += (int)auto_buy_gen(g, i); nextBuy[i] += ivBuy[i]; }
  }
  // photon auto-clicks at their expected value
  game_derive(g);
  double pps = photonAuto ? d->photonAutoPer5 / 5 / OFFLINE_AUTO_FACTOR : 0;
  if (pps > 0) {
    double clicks = pps * applied;
    double expN = (5.5 + d->photonValue) * (1 + d->photonDouble);
    double expE = 1 + d->excitedDouble + (10 + d->photonValue) * d->excitedFromMax;
    double exc = s->photon[PH_EXCITED_AUTO_CLICK] > 0 ? d->excitedChance : 0;
    cur_add(g, CUR_PHOTONS, (1 - exc) * expN * clicks);
    cur_add(g, CUR_EXCITED, exc * expE * clicks);
  }
  late_offline(g, applied, cpmSum / applied, pps);
  sOffline = 0;
  if (atomsGained > 0 && has_feature(g, FT_LEVELS)) s->totalXP += atomsGained * XP_PER_ATOM * eff_value(g, ST_XP_GAIN, 1, 0);
  double ac = floor(autoClicks);
  if (ac > 0) { s->clicksRun += ac; s->clicksAll += ac; }
  if ((atomAuto && !has_feature(g, FT_STABLE_ATOM_AUTO_CLICK)) ||
      (photonAuto && d->photonAutoPer5 > 0 && !has_feature(g, FT_STABLE_PHOTON_AUTO_CLICK)))
    s->lastInteraction = g->now;
  memcpy(s->odActive, odKeep, sizeof odKeep);
  sum->radMassAfter = s->radMass;
  game_derive(g);
  for (int c = 0; c < CUR_COUNT; c++) sum->gained[c] = s->cur[c].amount - before[c];
  sum->gained[CUR_ATOMS] = atomsGained;
  sum->xp = s->totalXP - xpBefore;
  sum->levels = d->level - levelBefore;
  sum->autoClicks = autoClicks;
  sum->radAvgMult = radSteps ? radSum / radSteps : 1;
  sanitize(g);
}
