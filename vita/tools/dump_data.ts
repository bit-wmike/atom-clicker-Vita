// Dumps the original game's data tables (src/lib/data/*.ts) to vita/data/gamedata.json.
// Run from the repository root: bun vita/tools/dump_data.ts
// Function-valued amounts and conditions cannot be serialized: amounts come out as null ("dyn") and
// vita/tools/gen_tables.py attaches the matching C rule by id.

// Svelte 5 runes are compiler macros; for a plain data dump they only need to hand back their value.
const g = globalThis as any;
g.$state = (v?: unknown) => v; g.$state.raw = (v?: unknown) => v; g.$state.snapshot = (v: unknown) => v;
g.$derived = (v: unknown) => v; g.$derived.by = (f: () => unknown) => { try { return f(); } catch { return undefined; } };
g.$effect = () => {}; g.$effect.root = () => () => {}; g.$effect.pre = () => {};
const { GENERATORS, GENERATOR_TYPES } = await import('#data/generators.js');
const { UPGRADES } = await import('#data/upgrades.js');
const { SKILL_UPGRADES } = await import('#data/skillTree.js');
const { PHOTON_UPGRADES, EXCITED_PHOTON_UPGRADES } = await import('#data/photonUpgrades.js');
const { RADIATION_UPGRADES } = await import('#data/radiationUpgrades.js');
const { ACHIEVEMENT_GROUPS } = await import('#data/achievements.js');
const { POWER_UPS } = await import('#data/powerUp.js');
const { QUARK_SHOP } = await import('#data/quarkShop.js');
const { GENERATOR_ICON_NAMES } = await import('#data/iconNames.js');
const { writeFileSync } = await import('node:fs');

const eff = (e: any) => ({
	kind: e.kind,
	stat: e.stat,
	target: e.target ?? null,
	amount: typeof e.amount === 'number' ? e.amount : null,
	per: e.kind === 'sum' ? (e.per.name || 'per') : null,
});

const out: any = {};
out.generators = GENERATOR_TYPES.map(t => ({ id: t, ...GENERATORS[t], icon: GENERATOR_ICON_NAMES[t] }));
out.upgrades = Object.values(UPGRADES).map((u: any) => ({
	id: u.id, name: u.name, family: u.family ?? u.id, familyName: u.familyName ?? u.name, category: u.category,
	cost: u.cost.amount, currency: u.cost.currency, icon: u.icon ?? null, description: u.description,
	effects: u.effects.map(eff), gated: !!u.gate,
}));
out.skills = Object.values(SKILL_UPGRADES).map((s: any) => ({
	id: s.id, name: s.name, description: s.description, branch: s.branch, cost: s.cost.amount, currency: s.cost.currency,
	feature: s.feature ?? null, icon: s.icon, x: s.position.x, y: s.position.y, requires: s.requires ?? [],
	requirement: s.requirement ?? null, effects: s.effects.map(eff),
}));
const photon = (u: any, excited: boolean) => ({
	id: u.id, name: u.name, baseCost: u.baseCost, costMultiplier: u.costMultiplier, maxLevel: u.maxLevel, excited,
	descriptions: Array.from({ length: u.maxLevel }, (_, i) => u.description(i + 1)),
	effects: Array.from({ length: u.maxLevel }, (_, i) => u.effects(i + 1).map(eff)),
});
out.photonUpgrades = [...Object.values(PHOTON_UPGRADES).map(u => photon(u, false)), ...Object.values(EXCITED_PHOTON_UPGRADES).map(u => photon(u, true))];
out.radiationUpgrades = Object.values(RADIATION_UPGRADES).map((u: any) => ({
	id: u.id, name: u.name, baseCost: u.baseCost, costMultiplier: u.costMultiplier, maxLevel: u.maxLevel, ionizes: u.ionizes ?? 0,
	description1: u.description(1),
}));
out.achievementGroups = ACHIEVEMENT_GROUPS.map(g => ({
	name: g.name, tiered: g.tiered,
	achievements: g.achievements.map(a => ({ id: a.id, name: a.name, description: a.description })),
}));
out.powerUps = POWER_UPS;
out.quarkShop = Object.values(QUARK_SHOP).filter((q: any) => q.type === 'boost' || q.type === 'convenience').map((q: any) => ({
	id: q.id, name: q.name, description: q.description, cost: q.cost, type: q.type, effects: (q.effects ?? []).map(eff),
}));
writeFileSync('vita/data/gamedata.json', JSON.stringify(out, null, 1));
console.log(`generators ${out.generators.length}, upgrades ${out.upgrades.length}, skills ${out.skills.length}, photon ${out.photonUpgrades.length}, ` +
	`radiation ${out.radiationUpgrades.length}, achievements ${out.achievementGroups.reduce((n: number, g: any) => n + g.achievements.length, 0)}, quark items ${out.quarkShop.length}`);
