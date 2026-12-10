// Runs the original game's simulation engine headless and prints milestones + cosmos events.
// Usage (repo root): bun --preload ./tests/preload.ts vita/tools/orig_sim.ts <profile> <hours>
import { SimulationEngine } from '#lib/simulation/engine.js';
import { type BotProfileId, buildBenchmarkConfig, profileForm } from '#lib/simulation/presets.js';

const profile = (process.argv[2] ?? 'balanced') as BotProfileId;
const hours = Number(process.argv[3] ?? 48);
const engine = new SimulationEngine(buildBenchmarkConfig(profileForm(profile, hours)));
const r: any = engine.run();
const fmt = (ms: number) => `${Math.floor(ms / 3600000)}h${String(Math.floor((ms % 3600000) / 60000)).padStart(2, '0')}`;
for (const m of r.milestones) console.log('M', fmt(m.timeReached), m.milestone.id, '-', m.milestone.name);
for (const e of r.insights.cosmos.events) console.log('C', fmt(e.timestamp), e.kind, e.detail, e.starlightPerSecond.toExponential(2));
const last = r.snapshots[r.snapshots.length - 1];
console.log('LAST', JSON.stringify(last).slice(0, 3000));
