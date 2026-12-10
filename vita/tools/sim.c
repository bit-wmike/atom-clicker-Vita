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
static int sOrigBot;
static double T0;

static const char *tm(double s) {
  static char b[4][32];
  static int k;
  k = (k + 1) & 3;
  snprintf(b[k], 32, "%3dh%02dm", (int)(s / 3600), (int)(fmod(s, 3600) / 60));
  return b[k];
}
static const char *nf(double v) {
  static char b[32][40];
  static int k;
  k = (k + 1) & 31;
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


/* ---------------------------------------------------------------- late game, rules of the original bot (simulation/engine.ts) */
static double observedS;
static int siteStatus(int site, int *z, int *missing, int *object) { return table_status(&G, site, z, missing, object); }

// cosmosReserve: Starlight kept for the Aperture level or the instrument the Cosmos waits on
static double cosmos_reserve(void) {
  Game *g = &G;
  if (g->d.nextDiscovery >= 0) return g->d.canObserve ? 0 : g->d.apertureCost;
  int ins = g->s.research >= 0 ? -1 : g->d.nextInstr;
  if (ins < 0) return 0;
  return g->d.apertureMaxed ? INSTRS[ins].cost : g->d.apertureCost;
}
static int best_study(void) {
  Game *g = &G;
  double reserve = cosmos_reserve(), sl = g->s.cur[CUR_STARLIGHT].amount;
  int best = -1, bestL = 0;
  double bestC = 0;
  for (int o = 0; o < NOBJ; o++) {
    if (!cosmos_visible(g, o)) continue;
    int l = cosmos_level(g, o);
    double c = cosmos_study_cost(o, l), left = sl - c;
    if (left < 0) continue;
    double per = cosmos_starlight_of(g, o);
    double payback = per > 0 ? c * (1 + l) / per : 1e300;
    if (left < reserve && payback > (reserve - left) / fmax(g->d.starlightPS, 1e-300)) continue;
    if (best < 0 || l < bestL || (l == bestL && c < bestC)) { best = o; bestL = l; bestC = c; }
  }
  return best;
}
static double site_eta(int site) {
  int z, miss, obj;
  int st = siteStatus(site, &z, &miss, &obj);
  if (st != TS_FORGING) return INFINITY;
  double r = table_rate(&G, site);
  return r > 0 ? (ELEMS[z - 1].need - G.s.sites[site].progress) / r : INFINITY;
}
static int best_forge_site(void) {
  int best = -1;
  double bestEta = 0;
  for (int k = 0; k < NSITE; k++) {
    if (!table_site_open(&G, k)) continue;
    int z, miss, obj;
    if (siteStatus(k, &z, &miss, &obj) != TS_IDLE || miss || obj >= 0 || table_unread(&G, k) >= 2) continue;
    double r = table_rate(&G, k);
    if (r <= 0) continue;
    double eta = (ELEMS[z - 1].need - G.s.sites[k].progress) / r;
    if (best < 0 || eta < bestEta) { best = k; bestEta = eta; }
  }
  return best;
}
static int best_site_study(void) {
  Game *g = &G;
  double reserve = cosmos_reserve(), sl = g->s.cur[CUR_STARLIGHT].amount, held = g->s.cur[CUR_DECAY].amount;
  double deficit = 0, minUn = INFINITY;
  for (int z = 1; z <= NELEM; z++)
    if (table_forged(g, z) && !g->s.identified[z - 1] && ELEMS[z - 1].decay > held && ELEMS[z - 1].decay < minUn) minUn = ELEMS[z - 1].decay;
  if (isfinite(minUn)) deficit = minUn - held;
  double rate = g->d.decayPS;
  int best = -1;
  double bestEta = 0;
  for (int k = 0; k < NSITE; k++) {
    if (!table_site_open(g, k)) continue;
    int lvl = g->s.sites[k].level;
    if (sl - table_study_cost(lvl) < reserve) continue;
    double eta = site_eta(k);
    if (!isfinite(eta) || eta / (lvl + 2) < 3600) eta = 0;
    if (SITES[k].decaySite && deficit > 0) {
      double saving = rate > 0 ? deficit / rate - deficit / (rate + 0.5) : INFINITY;
      if (saving >= 3600) eta = fmax(eta, saving * (lvl + 2));
    }
    if (eta > 0 && (best < 0 || eta > bestEta)) { best = k; bestEta = eta; }
  }
  return best;
}
static int cheapest_prism(void) {
  Game *g = &G;
  int best = -1;
  double bestPrice = 0, bestMissing = 0;
  for (int p = 0; p < NPRISM; p++) {
    int l = prism_level(g, p);
    if (l >= PRISMS[p].maxLevel || !prism_unlocked(g, p)) continue;
    double c = prism_cost(p, l);
    int white = PRISMS[p].curMask & 8, ncur = 0;
    for (int k = 0; k < 3; k++) ncur += (PRISMS[p].curMask >> k) & 1;
    double missing = white ? fmax(0, c - g->s.cur[CUR_WHITE].amount) : 0;
    int reachable = white ? prism_recombinable(g) >= missing : prism_can(g, p);
    double price = white ? c * 10 * 3 : c * ncur;
    if (reachable && (best < 0 || price < bestPrice)) { best = p; bestPrice = price; bestMissing = missing; }
  }
  if (best >= 0 && bestMissing > 0) prism_recombine(g, ceil(bestMissing));
  return best;
}

static void late_manage(void) {
  Game *g = &G;
  if (g->d.tableOpen) {
    // identify the cheapest ready element (best tuning window once the Prism Tuning exists)
    int bz = 0;
    for (int z = 1; z <= NELEM; z++) {
      if (!table_forged(g, z) || g->s.identified[z - 1]) continue;
      if (g->s.prism[PR_PRISM_TUNING] && ELEMS[z - 1].nlines) table_set_tuning(g, table_best_tuning(z));
      if (table_can_identify(g, z) && (!bz || ELEMS[z - 1].need < ELEMS[bz - 1].need)) bz = z;
    }
    if (bz) {
      if (g->s.prism[PR_PRISM_TUNING] && ELEMS[bz - 1].nlines) table_set_tuning(g, table_best_tuning(bz));
      if (table_identify(g, bz)) printf("%s identify %s (%d)\n", tm(g->now - T0), ELEMS[bz - 1].sym, g->d.identifiedN);
    }
    for (int k = 0; k < NSITE; k++) if (g->s.active[k] && siteStatus(k, NULL, NULL, NULL) == TS_WAITING) table_release(g, k);
    if (table_buy_forge(g)) printf("%s forge #%d\n", tm(g->now - T0), g->s.forges);
    for (int k = best_forge_site(), n = 0; k >= 0 && n < NSITE; k = best_forge_site(), n++) {
      int used = 0;
      for (int j = 0; j < NSITE; j++) used += g->s.active[j];
      if (used >= g->s.forges || !table_assign(g, k)) break;
    }
  }
  if (g->s.ionizesAll > 0) {
    int p = cheapest_prism();
    if (p >= 0 && prism_buy(g, p)) {
      if (p == PR_BLUE_COOLANT || p == PR_PRISM_TUNING || prism_level(g, p) == 1)
        printf("%s prism %s %d\n", tm(g->now - T0), PRISMS[p].id, prism_level(g, p));
    }
  }
  if (g->d.cosmosOpen) {
    int next = g->d.canObserve ? g->d.nextDiscovery : -1;
    int study = best_study(), site = g->d.tableOpen ? best_site_study() : -1, ins = g->d.nextInstr;
    if (next < 0) observedS = 0;
    else if (observedS > 0 || cosmos_start_observe(g)) observedS += 1;
    if (next >= 0 && observedS >= 45 && cosmos_discover(g)) {
      observedS = 0;
      printf("%s DISCOVER %s (%d)\n", tm(g->now - T0), OBJS[next].name, g->d.discoveredN);
    } else if (next < 0 && (g->d.nextDiscovery >= 0 || (ins >= 0 && g->s.research < 0)) && cosmos_buy_aperture(g)) {
    } else if (g->s.research < 0 && ins >= 0 && cosmos_buy_instrument(g)) {
      printf("%s INSTRUMENT %s\n", tm(g->now - T0), INSTRS[ins].name);
    } else if (site >= 0 && table_study(g, site)) {
    } else if (study >= 0) cosmos_study(g, study);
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
  late_manage();
  // reactor: keep half the electrons for upgrades, the rest is fuel; power at the cap or the stable level
  if (g->s.radUnlocked) {
    for (int r = 0; r < NRAD; r++) while (rad_buy(g, r)) {}
    double e = g->s.cur[CUR_ELECTRONS].amount;
    if (sOrigBot) { // engine.ts: keep 3 electronizes of reserve, 30 % of the rest, at most 20 per tick (2 ticks/s)
      double reserve = g->d.electronGain > 0 ? g->d.electronGain * 3 : 50, surplus = e - reserve;
      double loss = g->s.radMass * g->d.radDecayPct - g->d.radRegen;
      if (surplus > 0 && (g->s.radMass <= 0 || (loss > 0 && g->s.radMass / loss < 3600))) rad_inject(g, fmin(floor(surplus * 0.3), 20) * 2);
    } else if (e >= 2) rad_inject(g, floor(e * 0.5));
    double capLevel = g->s.radMass > 0 ? g->d.radMaxCpm / (g->s.radMass * 10 * g->d.radEnrich) : 1;
    // ORIGBOT=1: like the original's benchmark bot, the rods only hold the ionization line (smaller Starlight flash)
    double line = game_ionize_cpm(g);
    if (sOrigBot && g->s.radMass > 0 && g->s.radMass * 10 * g->d.radEnrich >= line && line * 1.01 <= g->d.radMaxCpm)
      capLevel = line * 1.01 / (g->s.radMass * 10 * g->d.radEnrich);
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
  sOrigBot = getenv("ORIGBOT") && atoi(getenv("ORIGBOT"));
  game_new(&G, T0);
  G.fieldW = 440; G.fieldH = 470;
  const double dt = 0.25;
  double clickAcc = 0, mAcc = 0, repAcc = 0;
  int lastAch = 0;
  long steps = (long)(hours * 3600 / dt);
  for (long st = 0; st < steps; st++) {
    // the bot rotates through the realms in 30 s slots: atoms, photons, and once open the sky and the Table
    int nslots = 1 + (G.s.realmPhotons ? 1 : 0) + (G.d.cosmosOpen ? 1 : 0) + (G.d.tableOpen ? 1 : 0);
    int slot = (int)fmod((G.now - T0) / 30, nslots);
    int inPhotons = G.s.realmPhotons && slot == 1;
    G.inCosmos = G.d.cosmosOpen && slot == 2;
    G.inTable = G.d.tableOpen && slot == 3;
    if (G.guestShownAt >= 0 && G.now - G.guestShownAt > 2) cosmos_catch_guest(&G);
    if (G.neutrinoShownAt >= 0 && G.now - G.neutrinoShownAt > 3) table_catch_neutrino(&G);
    clickAcc += cps * dt;
    while (clickAcc >= 1) {
      clickAcc -= 1;
      if (inPhotons) { if (G.nchroma) chroma_hit(&G, 0, 0); else if (G.ncircles) photon_click(&G, 0, 0); }
      else if (G.inCosmos) { // sky taps on the object with the fewest taps
        int best = -1;
        for (int o = 0; o < NOBJ; o++)
          if (OBJS[o].clickable && cosmos_visible(&G, o) && (best < 0 || G.s.skyClicks[o] < G.s.skyClicks[best])) best = o;
        if (best >= 0) cosmos_click(&G, best);
      } else if (G.inTable) game_click_atom(&G);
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
      printf("%s == atoms %s aps %s | P %s E %s | ph %s ex %s | higgs %s | lvl %d | gens %d | upg %d | ach %d | rad mass %s cpm %.0f/%.0f x%.1f | q %.0f\n"
             "        late: SL %s (+%s/s) | B %s G %s R %s W %s | spec %d/%d/%d | disc %d instr %d studies %d | elem %d forges %d decay %s\n",
             tm(G.now - T0), nf(G.s.cur[CUR_ATOMS].amount), nf(G.d.aps), nf(G.s.cur[CUR_PROTONS].amount), nf(G.s.cur[CUR_ELECTRONS].amount),
             nf(G.s.cur[CUR_PHOTONS].amount), nf(G.s.cur[CUR_EXCITED].amount), nf(G.s.cur[CUR_HIGGS].amount), G.d.level, G.d.genTotal,
             (int)G.s.upgPurchasedAll, G.d.achCount, nf(G.s.radMass), G.d.radCpm, G.d.radMaxCpm, G.d.radMult, G.s.quarks,
             nf(G.s.cur[CUR_STARLIGHT].amount), nf(G.d.starlightPS), nf(G.s.cur[CUR_BLUE].amount), nf(G.s.cur[CUR_GREEN].amount),
             nf(G.s.cur[CUR_RED].amount), nf(G.s.cur[CUR_WHITE].amount), spectrum_level(&G, 0), spectrum_level(&G, 1), spectrum_level(&G, 2),
             G.d.discoveredN, G.d.instrument, G.d.studyLevels, G.d.identifiedN, G.s.forges, nf(G.s.cur[CUR_DECAY].amount));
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
  int ownedP = 0, maxP = 0, ins = 0;
  for (int p = 0; p < NPRISM; p++) { ownedP += G.s.prism[p]; maxP += PRISMS[p].maxLevel; }
  for (int i = 0; i < NINSTR; i++) ins += cosmos_owns(&G, i);
  printf("LATE: instruments %d/%d, discoveries %d, study levels %d, prism levels %d/%d, elements %d/%d, forges %d, quests done (quarks %.0f)\n",
         ins, NINSTR, G.d.discoveredN, G.d.studyLevels, ownedP, maxP, G.d.identifiedN, NELEM, G.s.forges, G.s.quarks);
  for (int a = 0; a < NACH; a++) if (!G.s.ach[a]) printf("  missing achievement %s\n", ACHS[a].id);
  G.s.lastSave = G.now;
  if (getenv("QUARKS")) G.s.quarks = atof(getenv("QUARKS")); // test saves for the Quark shop
  if (argc > 3) { FILE *f = fopen(argv[3], "wb"); if (f) { fwrite(&G.s, sizeof G.s, 1, f); fclose(f); } }
  return 0;
}
