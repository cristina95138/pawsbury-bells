// Exports the level data of the web game (index.html) to JSON for the Unreal Engine version,
// so both versions share one map. Run after changing the map, from the repo root:
//   node tools/export-level.js
// Writes unreal/PawsBeforeDawn/Content/Data/level.json
const fs = require('fs');
const path = require('path');
const vm = require('vm');

const root = path.join(__dirname, '..');
const html = fs.readFileSync(path.join(root, 'index.html'), 'utf8');
const js = html.split('<script>').pop().split('</script>')[0];

// Finds the full `const NAME = ...;` statement, skipping over strings, comments and brackets.
function statement(name) {
  const m = new RegExp(`(^|\\n)const ${name} = `).exec(js);
  if (!m) throw new Error(`const ${name} not found in index.html`);
  let i = m.index + m[0].length, depth = 0;
  for (; i < js.length; i++) {
    const ch = js[i];
    if (ch === '"' || ch === "'" || ch === '`') { const q = ch; for (i++; js[i] !== q; i++) if (js[i] === '\\') i++; continue; }
    if (ch === '/' && js[i + 1] === '/') { while (js[i] !== '\n') i++; continue; }
    if ('([{'.includes(ch)) depth++;
    else if (')]}'.includes(ch)) depth--;
    else if (ch === ';' && depth === 0) break;
  }
  return js.slice(m.index, i + 1).trim();
}
// one-line constant groups such as `const G = 12.5, JUMP_V = 3.7, ...;`
function line(firstName) {
  const m = new RegExp(`\\nconst ${firstName} = [^\\n]*`).exec(js);
  if (!m) throw new Error(`const ${firstName} not found`);
  return m[0].trim().replace(/\s*\/\/.*$/, '');
}

const src = [
  line('W'), line('G'), line('HOIST_TOP'), line('BACK_REACH'), line('MOVE_T'), line('TOWER_DOOR'),
  statement('MAP'), statement('SPAWNS'), statement('CRATES'), statement('ITEMS'),
  'const ALWAYS = () => true;', line('POND_GATE'), statement('NPCS'), statement('ZONES'), statement('zoneOf'),
  statement('CAT_COL'), statement('PLATE_COL'), statement('SURFACE'),
  statement('RAFTS'), line('RAFT_H'), statement('GUARDS'), line('VIEW_LEN'), line('KEEP_GATE'), statement('DOCKS'), statement('RAFT_PHASE'), line('SOUTH_GATE'), line('TIMER'), statement('RACE_RINGS'), statement('RACE_START'), statement('NEEDLE_GREEN'),
  line('BLOCK'), line('SNAG'), line('SIGHT_BLOCK'), statement('MAP_LABELS'),
  `out = { RACE_RINGS, RACE_START, HOIST_TOP, LOFT_H, NEEDLE_GREEN, SOUTH_GATE, BEACON, LANTERN_SPOT, TIMER, LAUNCH_V, MILL_TIME, RAFTS, RAFT_PHASE, RAFT_H, RAFT_SPEED, RAFT_PAUSE, GUARDS, VIEW_LEN, VIEW_ANG, KEEP_SPAWN, DOCKS, SIGHT_BLOCK, ALWAYS, DUCKS_TOTAL, W, H, MAP, SPAWNS, CRATES, ITEMS, NPCS, ZONES, zoneOf, CAT_COL, PLATE_COL, SURFACE, BLOCK, SNAG, MAP_LABELS,
    physics: { G, JUMP_V, STEP, LEDGE_H, FENCE_H, CRATE_H, WALL_H, BACK_REACH, PIT_H } };`,
].join('\n');
const ctx = { out: null, Set };
vm.runInNewContext(src, ctx);
const d = ctx.out;

const level = {
  source: 'Generated from index.html by tools/export-level.js. Do not edit by hand.',
  width: d.W, height: d.H,
  map: d.MAP,
  zones: Array.from({ length: d.H }, (_, y) => Array.from({ length: d.W }, (_, x) => d.zoneOf(x, y).toString(36)).join('')),
  zoneNames: d.ZONES,
  surface: d.SURFACE,
  block: [...d.BLOCK].join(''),
  snag: [...d.SNAG].join(''),
  spawns: d.SPAWNS,
  crates: d.CRATES,
  items: d.ITEMS.map(([x, y, kind]) => ({ x, y, kind })),
  // each villager's lines, first matching condition wins; a condition reads the story state, e.g.
  // "s.pieces === 3" or "s.duckJust && s.ducks >= 3" (empty = always)
  npcs: d.NPCS.map(n => ({ name: n.name, kind: n.kind, x: n.x, y: n.y, quest: n.quest || '', start: n.start || '',
    talk: n.talk.map(t => ({ when: t.when === d.ALWAYS ? '' : String(t.when).replace(/^\s*s\s*=>\s*/, '').replace(/DUCKS_TOTAL/g, String(d.DUCKS_TOTAL)), lines: t.lines })) })),
  cats: d.CAT_COL,
  plateColours: d.PLATE_COL,
  labels: d.MAP_LABELS.map(([x, y, name]) => ({ x, y, name })),
  physics: d.physics,
  // chapter 2, the night at the Old Keep
  night: { rafts: d.RAFTS.map((r, i) => [r.x, r.z0, r.z1, d.RAFT_PHASE[i]]), raftH: d.RAFT_H, raftSpeed: d.RAFT_SPEED, raftPause: d.RAFT_PAUSE,
    guards: d.GUARDS.map(g => ({ path: g.path, speed: g.speed })), viewLen: d.VIEW_LEN, viewAng: d.VIEW_ANG,
    keepSpawn: d.KEEP_SPAWN, docks: d.DOCKS, sightBlock: [...d.SIGHT_BLOCK].join('') },
  // chapter 1's side challenges: the rooftop race and the granary hoist
  challenges: { raceRings: d.RACE_RINGS, raceStart: d.RACE_START, hoistTop: d.HOIST_TOP, loftH: d.LOFT_H, needleGreen: d.NEEDLE_GREEN },
  // chapter 3, the Moonlight Festival
  wood: { southGate: d.SOUTH_GATE, beacon: d.BEACON, lanternSpot: d.LANTERN_SPOT, timer: d.TIMER, launchV: d.LAUNCH_V, millTime: d.MILL_TIME },
};
const out = path.join(root, 'unreal', 'PawsBeforeDawn', 'Content', 'Data', 'level.json');
fs.mkdirSync(path.dirname(out), { recursive: true });
fs.writeFileSync(out, JSON.stringify(level, null, 1));
console.log(`Wrote ${path.relative(root, out)}: ${d.W}x${d.H} tiles, ${level.npcs.length} villagers, ${level.items.length} items`);
