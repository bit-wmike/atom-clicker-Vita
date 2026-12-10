// Atom Clicker game logic: a C port of Ayfri's Atom Clicker (GPLv3, SvelteKit/TypeScript), src/lib/helpers/managers
// and src/lib/data. Numbers are plain doubles like the original's JavaScript numbers (the original never leaves the
// double range either); formulas and constants follow GameManager.svelte.ts, RadiationManager.svelte.ts,
// offlineProgress.ts and PhotonRealm.svelte. Times are seconds of the game clock (wall clock while running).
#pragma once
#include <stdint.h>
#include "gamedata.h"

#define SAVE_MAGIC "ATCL"
#define SAVE_VERSION 1
#define MAX_POWERUPS 12
#define MAX_CIRCLES 100

typedef struct { double amount, earnedRun, earnedAll; } CurState;
typedef struct { double mult, dur, start; } ActivePowerUp;

// everything that is saved (raw struct, append new fields at the end before `reserve`)
typedef struct {
  char magic[4];
  int32_t version;
  CurState cur[CUR_COUNT];
  int32_t genCount[NGEN];
  uint8_t genUnlocked[NGEN];
  int32_t keptGen[NGEN];
  uint8_t upg[NUPG];
  uint8_t skill[NSKILL];
  uint8_t photon[NPHOTON];
  uint8_t rad[NRAD];
  uint8_t ach[NACH];
  uint8_t quark[NQUARK];
  int32_t boosts[CUR_COUNT];
  double totalXP;
  double clicksRun, clicksAll;
  int32_t protonisesAll, protonisesRun, electronizesAll, electronizesRun, ionizesAll;
  double genPurchasedAll, upgPurchasedAll, powerUpsCollected;
  double inGameTime;     // s played
  double startDate;      // wall clock of the first start
  double lastSave;       // wall clock
  double lastInteraction;// game clock of the last click that resets the Stability Field
  double runStartedAt;
  double highestAPS, highestAPSRun;
  ActivePowerUp pu[MAX_POWERUPS];
  int32_t npu;
  uint8_t odActive[NGEN];
  double odPaidUntil[NGEN];
  double radMass, radRod, radPeak;
  int32_t radUnlocked;
  uint8_t autoClick, autoClickPhotons, autoUpgrade, offlineEnabled;
  uint8_t autoBuy[NGEN];
  double quarks;           // offline replacement for the server-side Quark balance
  double colliderTotal;    // particles in the local Collider ring
  double colliderReadyAt;  // game clock
  uint8_t realmPhotons, realmRadiation; // realms unlocked (sticky)
  uint8_t pad[2];
  double reserve[32];
} Save;

typedef struct {
  float x, y, size;      // field coordinates (0..1 scaled by the front end), size in px
  double life, maxLife;  // s
  double photons;
  float rot, spin, phase;
  uint8_t excited;
} Circle;

// derived values, recomputed by game_derive()
typedef struct {
  double global, bonus, stability, radMult, aps, clickPower, autoCps;
  double unit[NGEN], prod[NGEN];
  double protonGain, electronGain;
  int level;
  double levelXP, nextLevelXP;
  double stabMax, stabProgress, stabTime;
  double photonSpawn, photonLife, excitedLifeMul, photonSize, excitedChance, excitedDouble, excitedFromMax;
  double photonValue, photonDouble, photonAutoPer5;
  double puInterval[2], puDurMul, puEffMul;
  double radMaxCpm, radCpm, radDecayPct, radRegen, radMassPerElectron, radEnrich, radPreserve, radCrit;
  int photonLevels, achCount, genTotal, genLevels, typesOwned;
  double autoBuyInterval[NGEN]; // 0 = off
  double autoUpgradeInterval;   // 0 = off
  int feature[FT_COUNT];
} Derived;

typedef struct {
  double awaySec, appliedSec, capSec;
  double gained[CUR_COUNT];
  double autoClicks, xp;
  int levels, upgradesBought, gensBought;
  double radAvgMult;
} OfflineSummary;

// one-shot events for the front end (sounds, toasts), cleared by the front end
enum { EV_ACH, EV_LEVEL, EV_HIGGS_SPAWN, EV_POWERUP, EV_AUTOBUY, EV_AUTOUPGRADE, EV_PROTONIZE, EV_ELECTRONIZE, EV_IONIZE,
       EV_PHOTON, EV_EXCITED, EV_COUNT };

typedef struct {
  Save s;
  Derived d;
  double now;            // game clock (s)
  // runtime
  int effDirty;
  double radAcc, achAcc, ionizeHold;
  double autoBuyNext[NGEN], autoUpgradeNext, autoClickAcc;
  double photonSpawnAcc, photonAutoAcc;
  Circle circles[MAX_CIRCLES];
  int ncircles;
  float fieldW, fieldH;
  double higgsNext;      // game clock when the next Higgs Boson appears
  double higgsShownAt;   // < 0: none on screen
  float higgsX, higgsY;  // 0..1
  int higgsPu;           // power-up index of the visible boson
  uint32_t rng;
  int events[EV_COUNT];
  int lastAch;           // index of the latest unlocked achievement
  int lastAutoUpgrades;
} Game;

void game_new(Game *g, double wall);
void game_fix(Game *g);                 // after loading: validate, rebuild caches
void game_derive(Game *g);              // recompute Derived (call after any change; game_update does it)
void game_update(Game *g, double dt);   // dt seconds, advances g->now
double game_rand(Game *g);              // 0..1

// effects
double eff_value(Game *g, int stat, double base, int target);
int eff_has(Game *g, int stat, int target);

// actions
void game_click_atom(Game *g);
double gen_cost(const Game *g, int i, double amount);
double gen_max_affordable(const Game *g, int i);
int gen_buy(Game *g, int i, double amount);
int upg_visible(Game *g, int u);        // condition (incl. gate) met
int upg_gated(Game *g, int u, char *reason, int n); // visible family member closed by a gate
int upg_buy(Game *g, int u);
int upg_buy_all(Game *g, int currency); // -1 = any currency, returns count
int skill_can(Game *g, int k);
int skill_buy(Game *g, int k);
double photon_cost(int p, int level);
int photon_visible(Game *g, int p);
int photon_buy(Game *g, int p);
double rad_cost(int r, int level);
int rad_visible(Game *g, int r);
int rad_buy(Game *g, int r);
int quark_buy(Game *g, int q);
int quark_refund(Game *g, int q);
int game_protonize(Game *g);
int game_electronize(Game *g);
int game_ionize(Game *g);
int game_ionize_ready(Game *g);
double game_ionize_cpm(Game *g);
double game_ionize_hold(Game *g);
int boost_add(Game *g, int cur);
int boost_remove(Game *g, int cur);
void boost_assign_all(Game *g, int cur);
void boost_split_even(Game *g);
int boost_points_total(Game *g);
int boost_points_used(Game *g);
int overdrive_toggle(Game *g, int i);
int rad_inject(Game *g, double electrons);
void rad_set_rod(Game *g, double level);
int collider_inject(Game *g);
double collider_bonus(Game *g);
int photon_click(Game *g, int idx, int isAuto);
int higgs_collect(Game *g);
void ach_unlock(Game *g, int a);
void game_offline(Game *g, double awaySec, OfflineSummary *sum); // pays an absence
double offline_cap(Game *g);
double xp_for_level(int level);
double xp_total_for_level(int level);
int has_feature(Game *g, int ft);
int skill_owned(Game *g, int k);
double game_cur(Game *g, int c);
