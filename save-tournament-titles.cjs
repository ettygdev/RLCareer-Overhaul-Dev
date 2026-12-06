'use strict';

const fs = require('node:fs');
const path = require('node:path');

const [target, backup] = process.argv.slice(2);
if (!target || !backup) throw new Error('Expected a career save and a backup path.');
const raw = fs.readFileSync(target);
const career = JSON.parse(raw);
const inventory = career.state?.rlcInventory;
if (!inventory || career.state.pendingMatch != null) throw new Error('Close the match before editing the career.');

const defaults = [
  { id: 'AutoTour_23_GrandChampion_1', display: 'S23 Tournament Winner (GC)', color: 'E8E8E8' },
  { id: 'AutoTour_23_SuperSonicLegend_1', display: 'S23 Tournament Winner (SSL White)', color: 'FFFFFF', glow: 'FFFFFF' },
  { id: 'AutoTour_23_SuperSonicLegend_2', display: 'S23 Tournament Winner (SSL Pink)', color: 'FFD7EF', glow: 'FF69B4' },
];
const titles = new Map((inventory.tournamentTitles || []).map(title => [title.id, title]));
for (const title of defaults) if (!titles.has(title.id)) titles.set(title.id, title);
inventory.tournamentTitles = [...titles.values()];

const visible = new Map((inventory.titles || []).map(entry => [entry.key, entry]));
for (const title of defaults) {
  const key = 'id:' + title.id;
  if (!visible.has(key)) visible.set(key, { ...titles.get(title.id), key, nativeId: title.id, group: 'tournament' });
}
inventory.titles = [...visible.values()];

fs.mkdirSync(path.dirname(backup), { recursive: true });
fs.writeFileSync(backup, raw, { flag: 'wx' });
const temporary = target + '.overhaul-tournament.tmp';
fs.writeFileSync(temporary, JSON.stringify(career), { flag: 'wx' });
fs.renameSync(temporary, target);
const readback = JSON.parse(fs.readFileSync(target));
if (!defaults.every(title => readback.state.rlcInventory.tournamentTitles.some(row => row.id === title.id))) {
  throw new Error('The saved tournament titles could not be verified.');
}
console.log(readback.name + ': ' + defaults.map(title => title.id).join(', '));
