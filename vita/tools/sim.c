// Bot: plays Atom Clicker with the real game logic to find walls, overflows and crashes and to time the milestones.
//   make sim && build/host/sim <hours> [clicks_per_s] [save_out.bin]
// It clicks the atom (and photons while in the Photon realm), catches every Higgs Boson, buys the best generator by
// payback time, every affordable upgrade, skills, photon and reactor upgrades, assigns boost points, runs the reactor
// and prestiges with simple doubling rules.
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/game.h"
#include "../src/num.h"

static Game G;
static double T0;

static const char *tm(double s) {
  static char b[4][32];
  static int k;
  k = (k + 1) & 3;
  snprintf(b[k], 32, "%3dh%02dm", (int)(s / 3600), (int)(fmod(s, 3600) / 60));
  return b[k];
}
static const char *nf(double v) {
  static char b[8][40];
  static int k;
  k = (k + 1) & 7;
  n_fmt(b[k], 40, n_of(v));
  return b[k];
}

static double lastPG, lastEG, pgSeen, pgSince, egSeen, egSince;

static void buy_generators(void) {
  for (int rep = 0; rep < 400; rep++) {
    int best = -1;
    double bestScore = 1e300;
    for (int i = 0; i < NGEN; i++) {
      if (!G.s.genUnlocked[i] && G.s.cur[CUR_ATOMS].amount < GENS[i].cost) continue;
      double c = gen_cost(&G, i, 1);
      double gain = G.d.unit[i] * pow(2.0, 0.01) + G.d.prod[i] * (pow(2.0, 0.01) - 1); // next one + the count bonus
      if (G.s.genCount[i] % 100 == 99) gain += G.d.prod[i] * 0.5;
      double score = c / (gain > 0 ? gain : 1e-300);
      if (score < bestScore) { bestScore = score; best = i; }
    }
    if (best < 0 || !gen_buy(&G, best, 1)) break;
  }
}

static void manage(void) {
  Game *g = &G;
  // skills: cheapest affordable first
  for (int pass = 0; pass < 3; pass++)
    for (int k = 0; k < NSKILL; k++)
      if (skill_can(g, k)) {
        // keep enough protons for the Proton Power line early on: skip the collider until rich
        if (k == SK_collider && g->s.cur[CUR_PROTONS].amount < 2e6) continue;
        if (skill_buy(g, k)) printf("%s skill %-28s (%d/%d)\n", tm(g->now - T0), SKILLS[k].name, pass, k);
      }
  upg_buy_all(g, -1);
  buy_generators();
  for (int p = 0; p < NPHOTON; p++) while (photon_buy(g, p)) {}
  for (int q = 0; q < NQUARK; q++) if (q != QK_CONVENIENCE_KEEP_CURRENCY_BOOSTS || g->s.quarks > 200) quark_buy(g, q);
  // boosts: atoms first, then split when the balancer exists
  if (skill_owned(g, SK_boostEvenSplit)) boost_split_even(g);
  else while (boost_add(g, CUR_ATOMS) || boost_add(g, CUR_PROTONS)) {}
  if (has_feature(g, FT_OVERDRIVE))
    for (int i = 0; i < NGEN; i++) if (!g->s.odActive[i] && g->s.genCount[i] > 0 && g->s.cur[CUR_HIGGS].amount > 3) overdrive_toggle(g, i);
  if (has_feature(g, FT_COLLIDER)) collider_inject(g);
  // reactor: keep half the electrons for upgrades, the rest is fuel; power at the cap or the stable level
  if (g->s.radUnlocked) {
    for (int r = 0; r < NRAD; r++) while (rad_buy(g, r)) {}
    double e = g->s.cur[CUR_ELECTRONS].amount;
    if (e >= 2) rad_inject(g, floor(e * 0.5));
    double capLevel = g->s.radMass > 0 ? g->d.radMaxCpm / (g->s.radMass * 10 * g->d.radEnrich) : 1;
    rad_set_rod(g, capLevel > 1 ? 1 : capLevel);
    if (game_ionize_ready(g)) { game_ionize(g); lastPG = lastEG = pgSeen = egSeen = 0; printf("%s IONIZE #%d\n", tm(g->now - T0), g->s.ionizesAll); }
  }
  // prestige like the original benchmark bot: reset once the run is worth 5x the last gain, or when the gain stopped
  // growing for 10 minutes and still beats the last one
  double pg = g->d.protonGain, eg = g->d.electronGain;
  if (pg > pgSeen) { pgSeen = pg; pgSince = g->now; }
  if (eg > egSeen) { egSeen = eg; egSince = g->now; }
  if (pg >= 1 && (pg >= fmax(1, lastPG * 5) || (g->now - pgSince > 600 && pg > fmax(1, lastPG)))) {
    lastPG = pg; pgSeen = 0;
    game_protonize(g);
    printf("%s protonize #%d -> %s protons (electrons %s)\n", tm(g->now - T0), g->s.protonisesAll, nf(g->s.cur[CUR_PROTONS].amount),
           nf(g->s.cur[CUR_ELECTRONS].amount));
  }
  if (eg >= 1 && (eg >= fmax(1, lastEG * 5) || (g->now - egSince > 1200 && eg > fmax(1, lastEG)))) {
    lastEG = eg; egSeen = 0; lastPG = 0; pgSeen = 0;
    game_electronize(g);
    printf("%s ELECTRONIZE #%d -> %s electrons\n", tm(g->now - T0), g->s.electronizesAll, nf(g->s.cur[CUR_ELECTRONS].amount));
  }
}

int main(int argc, char **argv) {
  double hours = argc > 1 ? atof(argv[1]) : 10;
  double cps = argc > 2 ? atof(argv[2]) : 6;
  T0 = 1.8e9;
  game_new(&G, T0);
  G.fieldW = 440; G.fieldH = 470;
  const double dt = 0.25;
  double clickAcc = 0, mAcc = 0, repAcc = 0;
  int lastAch = 0;
  long steps = (long)(hours * 3600 / dt);
  for (long st = 0; st < steps; st++) {
    // the bot spends a third of its time in the Photon realm once it exists
    int inPhotons = G.s.realmPhotons && fmod(G.now - T0, 90) < 30;
    clickAcc += cps * dt;
    while (clickAcc >= 1) {
      clickAcc -= 1;
      if (inPhotons) { if (G.ncircles) photon_click(&G, 0, 0); }
      else game_click_atom(&G);
    }
    if (G.higgsShownAt >= 0 && G.now - G.higgsShownAt > 2) higgs_collect(&G);
    game_update(&G, dt);
    mAcc += dt;
    if (mAcc >= 1) { mAcc = 0; manage(); }
    if (G.d.achCount != lastAch) lastAch = G.d.achCount;
    repAcc += dt;
    if (repAcc >= 3600) {
      repAcc = 0;
      printf("%s == atoms %s aps %s | P %s E %s | ph %s ex %s | higgs %s | lvl %d | gens %d | upg %d | ach %d | rad mass %s cpm %.0f x%.1f | q %.0f\n",
             tm(G.now - T0), nf(G.s.cur[CUR_ATOMS].amount), nf(G.d.aps), nf(G.s.cur[CUR_PROTONS].amount), nf(G.s.cur[CUR_ELECTRONS].amount),
             nf(G.s.cur[CUR_PHOTONS].amount), nf(G.s.cur[CUR_EXCITED].amount), nf(G.s.cur[CUR_HIGGS].amount), G.d.level, G.d.genTotal,
             (int)G.s.upgPurchasedAll, G.d.achCount, nf(G.s.radMass), G.d.radCpm, G.d.radMult, G.s.quarks);
      fflush(stdout);
    }
    for (int c = 0; c < CUR_COUNT; c++)
      if (!(G.s.cur[c].amount >= 0) || isinf(G.s.cur[c].amount)) { printf("BAD currency %d = %g at %s\n", c, G.s.cur[c].amount, tm(G.now - T0)); return 1; }
  }
  int ownedU = 0, ownedS = 0;
  for (int u = 0; u < NUPG; u++) ownedU += G.s.upg[u];
  for (int k = 0; k < NSKILL; k++) ownedS += G.s.skill[k];
  printf("END %s: upgrades owned %d/%d, skills %d/%d, achievements %d/%d, protonizes %d, electronizes %d, ionizes %d\n", tm(G.now - T0),
         ownedU, NUPG, ownedS, NSKILL, G.d.achCount, NACH, G.s.protonisesAll, G.s.electronizesAll, G.s.ionizesAll);
  for (int k = 0; k < NSKILL; k++) if (!G.s.skill[k]) printf("  missing skill %s\n", SKILLS[k].name);
  G.s.lastSave = G.now;
  if (argc > 3) { FILE *f = fopen(argv[3], "wb"); if (f) { fwrite(&G.s, sizeof G.s, 1, f); fclose(f); } }
  return 0;
}
