// Atom Clicker game logic: a C port of Ayfri's Atom Clicker (GPLv3, SvelteKit/TypeScript), src/lib/helpers/managers
// and src/lib/data. Numbers are plain doubles like the original's JavaScript numbers (the original never leaves the
// double range either); formulas and constants follow GameManager.svelte.ts, RadiationManager.svelte.ts,
// offlineProgress.ts and PhotonRealm.svelte. Times are seconds of the game clock (wall clock while running).
#pragma once
#include <stdint.h>
#include "gamedata.h"
#include "extdata.h"

#define SAVE_MAGIC "ATCL"
#define SAVE_VERSION 2
// capacities of saved arrays, larger than the tables so that new table entries need no migration
#define CUR_CAP 16
#define ACH_CAP 400
#define QUARK_CAP 16
#define OBJ_CAP 48
#define INSTR_CAP 16
#define PRISM_CAP 32
#define ELEM_CAP 128
#define SITE_CAP 12
#define QM_CAP 20
#define THEME_CAP 32
#define BANNER_CAP 32
#define MAX_CHROMA 24
#define MAX_POWERUPS 12
#define MAX_CIRCLES 100

typedef struct { double amount, earnedRun, earnedAll; } CurState;
typedef struct { double mult, dur, start; } ActivePowerUp;
typedef struct { int32_t index, level; double progress; } SiteForge;

// everything that is saved (raw struct, append new fields at the end before `reserve`)
typedef struct {
  char magic[4];
  int32_t version;
  CurState cur[CUR_CAP];
  int32_t genCount[NGEN];
  uint8_t genUnlocked[NGEN];
  int32_t keptGen[NGEN];
  uint8_t upg[NUPG];
  uint8_t skill[NSKILL];
  uint8_t photon[NPHOTON];
  uint8_t rad[NRAD];
  uint8_t ach[ACH_CAP];
  uint8_t quark[QUARK_CAP];
  int32_t boosts[CUR_CAP];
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
  // --- version 2: Cosmos (CosmosManager), kept through every prestige
  int32_t aperture, research, studying, guestStars;  // research/studying: index or -1
  double researchLeft, studyLeft, wideningLeft;       // s
  uint8_t discovered[OBJ_CAP], instruments[INSTR_CAP];
  int32_t studies[OBJ_CAP];
  double skyClicks[OBJ_CAP];
  // Prism (ChromaticManager)
  double kills[4];
  uint8_t prism[PRISM_CAP];
  // Periodic Table (PeriodicManager)
  uint8_t identified[ELEM_CAP];
  double paid[ELEM_CAP];
  SiteForge sites[SITE_CAP];
  uint8_t active[SITE_CAP];
  int32_t forges, tuning, neutrinos, tableIntro;
  // daily quests (offline: local calendar day)
  int32_t dayKey, nquests;
  int32_t questIds[4];
  double questTargets[4];
  uint8_t questDone[4];
  double daily[QM_CAP];
  double dailyColor[4];
  // cosmetics (Quark shop themes and banners)
  uint8_t themeOwned[THEME_CAP], bannerOwned[BANNER_CAP];
  int8_t themeSel[4], bannerSel, pad2[3];
  int32_t observing;       // object being observed (paid) or -1
  double observeLeft;      // s
  double reserve[32];
} Save;

// a colored photon of the Prism (ChromaticField.ts)
typedef struct {
  float x, y, vx, vy, size, turn, flash;
  double hp, maxHp, life, maxLife, drop;
  uint8_t color, half;
} Chroma;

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
  // late game
  double starlightPS, starlightBase, starlightMul, flashPreview;
  double light[3], lightGain[3], passiveLight[3], cherenkov, chromaDamage, chromaSpawn, chromaLifeBonus;
  double decayPS, lampLight[3], forgeCost;
  int cosmosOpen, prismOpen, tableOpen, instrument, nextInstr, nextDiscovery, canObserve, apertureMaxed, chromaMax;
  int discoveredN, studyLevels, identifiedN;
  double limit, apertureCost;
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
  int odPaused;                       // Overdrive switches paused while away (no Higgs Bosons spent)
  double radMassBefore, radMassAfter; // reactor fuel burnt while away
} OfflineSummary;

// one-shot events for the front end (sounds, toasts), cleared by the front end
enum { EV_ACH, EV_LEVEL, EV_HIGGS_SPAWN, EV_POWERUP, EV_AUTOBUY, EV_AUTOUPGRADE, EV_PROTONIZE, EV_ELECTRONIZE, EV_IONIZE,
       EV_PHOTON, EV_EXCITED, EV_CHROMA_BREAK, EV_CHROMA_HIT, EV_DISCOVER, EV_INSTRUMENT, EV_STUDY, EV_GUEST, EV_FORGED,
       EV_IDENTIFIED, EV_NEUTRINO, EV_QUEST, EV_COUNT };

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
  // late game runtime
  Chroma chroma[MAX_CHROMA];
  int nchroma;
  double chromaAcc;
  double guestDue, guestShownAt; // guestShownAt < 0: none in the sky
  float guestX, guestY;
  int guestIdx;
  double neutrinoDue, neutrinoShownAt;
  float neutrinoX, neutrinoY;
  int lastDiscover, lastForged, lastQuest;
  double lastFlash, lastGuestPay;
  int inCosmos, inTable;   // the front end shows that realm (guest stars / neutrinos only appear there)
  float lastChromaX, lastChromaY;
  int lastChromaCol;
  double lastChromaLight, questAcc;
  double tzOffset;         // local time minus UTC in s (daily quests follow the local calendar day)
} Game;

void game_new(Game *g, double wall);
int save_load(Save *dst, const void *buf, long len); // accepts version 1 (migrated) and 2; 0 = not a save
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
void cur_add(Game *g, int c, double a);
void cur_remove(Game *g, int c, double a);
int cur_spend(Game *g, int c, double a);
double boost_mul(Game *g, int c);
double rad_max_cpm(Game *g);
void daily_count(Game *g, int metric, double n);

// late game (late.c)
void late_derive(Game *g);               // called by game_derive
void late_effects(Game *g, void (*push)(const Eff *)); // effect sources of the Cosmos, the Prism and the Table
void late_tick(Game *g, double dt);      // online tick
void late_offline(Game *g, double sec, double avgCpm, double autoPhotonCps); // catch-up
void late_ionize_flash(Game *g, double peakCpm, double ionizeCpm); // pays the Starlight flash
// Cosmos
int cosmos_owns(Game *g, int i);
int cosmos_level(Game *g, int o);
int cosmos_visible(Game *g, int o);       // in the sky (given or discovered)
double cosmos_study_cost(int o, int level);
double cosmos_starlight_of(Game *g, int o);
double cosmos_observe_cost(Game *g);
int cosmos_start_observe(Game *g);       // pays atoms, starts the observation of the next signal
int cosmos_discover(Game *g);            // finishes the observation
int cosmos_buy_aperture(Game *g);
int cosmos_buy_instrument(Game *g);
int cosmos_study(Game *g, int o);
int cosmos_click(Game *g, int o);        // sky tap
int cosmos_catch_guest(Game *g);
// Prism
int prism_level(Game *g, int p);
double prism_cost(int p, int level);
int prism_unlocked(Game *g, int p);
int prism_can(Game *g, int p);
int prism_buy(Game *g, int p);
int spectrum_level(Game *g, int col);
double chroma_max_hp(Game *g, int col);
double chroma_light_for(Game *g, int col, double drop);
int chroma_hit(Game *g, int idx, int isAuto); // 1 = hit, 2 = broken
int chroma_at(Game *g, float x, float y);
void chroma_spawn(Game *g, int at, float x, float y); // at: released at (x, y), skips the cap
double prism_recombinable(Game *g);
double prism_recombine(Game *g, double limit);
// Periodic Table
int table_forged(Game *g, int z);         // 1-based Z
int table_site_open(Game *g, int site);
int table_status(Game *g, int site, int *z, int *missing, int *object); // ST_* below
enum { TS_LOCKED, TS_DONE, TS_FORGING, TS_FULL, TS_IDLE, TS_WAITING };
double table_rate(Game *g, int site);
void table_cost(Game *g, int z, int tuned, double light[3], double *decay);
int table_can_identify(Game *g, int z);
int table_identify(Game *g, int z);
int table_assign(Game *g, int site);
int table_release(Game *g, int site);
int table_buy_forge(Game *g);
int table_next_forge_unlocked(Game *g);
double table_study_cost(int level);
int table_study(Game *g, int site);
void table_set_tuning(Game *g, int nm);
int table_best_tuning(int z);
int table_unread(Game *g, int site);
int table_catch_neutrino(Game *g);
// daily quests
void quests_roll(Game *g, int dayKey);   // yyyymmdd of the local calendar day
double quest_progress(Game *g, int k);
// cosmetics
int theme_buy(Game *g, int t);
int banner_buy(Game *g, int b);
