// Dumps the original game's late-game tables (Cosmos, Prism, Periodic Table, daily quests, themes, banners and the
// full achievement list) to vita/data/ext.json for tools/gen_ext.py.
// Run from the repository root: bun --preload ./tests/preload.ts vita/tools/dump_ext.ts
const cosmos = await import('#data/cosmos.js');
const chrom = await import('#data/chromatic.js');
const el = await import('#data/elements.js');
const sites = await import('#data/sites.js');
const dq = await import('#data/dailyQuests.js');
const qs = await import('#data/quarkShop.js');
const gs = await import('#data/guestStars.js');
const nu = await import('#data/neutrinos.js');
const ach = await import('#data/achievements.js');
const { writeFileSync } = await import('node:fs');

const eff = (e: any) => ({ kind: e.kind, stat: e.stat, target: e.target ?? null, amount: typeof e.amount === 'number' ? e.amount : null });
const out: any = {};
out.instruments = cosmos.COSMOS_INSTRUMENTS.map((i: any) => ({ id: i.id, name: i.name, cost: i.cost, era: i.era, limit: i.limit, reach: i.reach, researchMs: i.researchMs, tool: !!i.tool, year: i.year, description: i.description }));
out.objects = cosmos.COSMOS_OBJECTS.map((o: any) => ({ id: o.id, name: o.name, era: o.era, magnitude: o.magnitude, starlight: o.starlight, boost: o.boost, light: o.light ?? null, orbits: o.orbits ?? null, given: !!o.given, color: o.color, year: o.year, discoverer: o.discoverer, fact: o.fact }));
out.skySections = cosmos.SKY_SECTIONS;
out.apertureCosts = Array.from({ length: 80 }, (_, l) => cosmos.apertureCost(l));
out.guestStars = gs.GUEST_STARS;
out.neutrinoFacts = nu.NEUTRINO_FACTS;
out.chromaticUpgrades = Object.values(chrom.CHROMATIC_UPGRADES).map((u: any) => ({
	id: u.id, name: u.name, baseCost: u.baseCost, costMultiplier: u.costMultiplier, maxLevel: u.maxLevel, currencies: u.currencies,
	unlock: u.unlock ?? null, table: !!u.table, desc1: u.description(1), desc2: u.description(2),
	effects1: u.effects ? u.effects(1).map(eff) : [], effects2: u.effects ? u.effects(2).map(eff) : [],
}));
out.elements = el.ELEMENTS.map((e: any) => ({ z: e.z, symbol: e.symbol, name: e.name, family: e.family, lines: e.lines, need: e.need, row: e.row, column: e.column,
	stat: el.elementStat(e), light: el.lightCost(e), decay: el.decayCost(e), best: e.lines.length ? el.bestTuning(e.lines) : 0, lore: el.LORE[e.symbol] ?? null }));
out.families = el.FAMILIES;
out.generatorElements = el.GENERATOR_ELEMENTS;
out.sites = sites.SITES;
out.siteIds = sites.SITE_IDS;
out.chains = sites.CHAINS;
out.baseRates = sites.BASE_RATES;
out.quests = dq.QUEST_POOL.map((q: any) => ({ id: q.id, metric: q.metric, floor: q.floor, reward: q.reward, desc: q.description(123), hasTarget: !!q.target, hasAvail: !!q.isAvailable }));
out.shop = Object.values(qs.QUARK_SHOP).map((q: any) => ({ id: q.id, name: q.name, description: q.description, cost: q.cost, type: q.type, theme: q.theme ?? null, banner: q.banner ?? null, effects: (q.effects ?? []).map(eff) }));
out.achievementGroups = ach.ACHIEVEMENT_GROUPS.map((g: any) => ({ name: g.name, tiered: g.tiered, achievements: g.achievements.map((a: any) => ({ id: a.id, name: typeof a.name === 'function' ? a.name() : a.name, description: typeof a.description === 'function' ? a.description() : a.description })) }));
writeFileSync('vita/data/ext.json', JSON.stringify(out, null, 1));
console.log(`instruments ${out.instruments.length}, objects ${out.objects.length}, prism ${out.chromaticUpgrades.length}, elements ${out.elements.length}, quests ${out.quests.length}, shop ${out.shop.length}, achievements ${out.achievementGroups.reduce((n: number, g: any) => n + g.achievements.length, 0)}`);
