'use strict';

function installMatchStats(engine) {
  if (!engine?.migrateState || engine.migrateState.rlcMatchStats) return;
  const initialized = new WeakSet();
  const metrics = ['goals', 'assists', 'saves', 'shots', 'demos', 'points'];
  const valid = value => Number.isSafeInteger(value) && value >= 0;
  const scoreName = value => String(value ?? '').normalize('NFD')
    .replace(/[\u0300-\u036f]/g, '').toLowerCase().replace(/[^a-z0-9]/g, '');

  function simulatedDemos(season, fixture, gameIndex, playerId) {
    const seed = [season, fixture.date, fixture.id, gameIndex, playerId].join(':');
    let hash = 2166136261;
    for (const character of seed) hash = Math.imul(hash ^ character.charCodeAt(0), 16777619);
    hash ^= hash >>> 16;
    const roll = (hash >>> 0) % 100;
    return roll < 55 ? 0 : roll < 85 ? 1 : roll < 96 ? 2 : 3;
  }

  const rankedFixture = fixture => fixture?.rlcRanked === true;

  function addSeason(source) {
    const players = Object.create(null);
    for (const fixture of source.fixtures) {
      if (rankedFixture(fixture)) continue;
      for (const [index, game] of (fixture.games || []).entries()) {
        const lines = [...(game.homeLines || []), ...(game.awayLines || [])];
        const seen = new Set();
        const reported = game.reported?.players || [];
        for (const line of lines) {
          if (line.id == null || seen.has(String(line.id))) continue;
          const id = String(line.id);
          seen.add(id);
          const row = players[id] ??= { name: line.name, games: 0, totals: {}, coverage: {}, accuracy: [0, 0, 0], estimatedDemos: 0 };
          row.name = line.name || row.name;
          row.games++;
          let demos = line.demos;
          if (!valid(demos) && game.measured && reported.length) {
            // The Hub omits zero from measured lines. Recover it only from an identifiable report.
            const name = scoreName(line.name);
            const matches = reported.filter(entry => entry && (entry.me
              ? id === String(source.userPlayerId)
              : name && scoreName(entry.name) === name));
            const duplicateName = name && lines.some(other => other !== line && scoreName(other.name) === name);
            if (matches.length === 1 && (matches[0].me || !duplicateName)) demos = matches[0].demos;
          }
          if (!valid(demos) && !game.measured && !game.reported && !game.spectated && !game.left) {
            demos = simulatedDemos(source.season, fixture, index, line.id);
            row.estimatedDemos++;
          }
          for (const metric of metrics) {
            const value = metric === 'demos' ? demos : line[metric];
            if (!valid(value)) continue;
            row.totals[metric] = (row.totals[metric] || 0) + value;
            row.coverage[metric] = (row.coverage[metric] || 0) + 1;
          }
          if (valid(line.goals) && valid(line.shots) && line.shots >= line.goals) {
            row.accuracy[0] += line.goals;
            row.accuracy[1] += line.shots;
            row.accuracy[2]++;
          }
        }
      }
    }
    return players;
  }

  function sync(state) {
    if (!Number.isInteger(state?.season) || !Array.isArray(state.fixtures)) return;
    const seasons = state.rlcMatchStats ??= {};
    if (!initialized.has(state)) {
      for (const archive of state.seasonHistory || []) {
        if (archive.season >= state.season || !Array.isArray(archive.fixtures)) continue;
        if (!Object.hasOwn(seasons,archive.season) || archive.fixtures.some(rankedFixture))
          seasons[archive.season] = addSeason(archive);
      }
      initialized.add(state);
    }
    // Replace current totals from the canonical games, including when a series is replayed.
    seasons[state.season] = addSeason(state);
  }

  for (const method of ['migrateState', 'generateLeague', 'drawDueEvents', 'advance', 'simulateFixture',
    'simulateNextGame', 'applyUserResult', 'nextUserSeries', 'startNextSeason', 'socialPostCounts']) {
    const original = engine[method];
    if (typeof original !== 'function') continue;
    engine[method] = Object.assign(function (state, ...args) {
      if (method === 'startNextSeason' || (method === 'socialPostCounts' && !initialized.has(state))) sync(state);
      const result = original.call(this, state, ...args);
      if (method !== 'socialPostCounts') sync(method === 'generateLeague' ? result : state);
      return result;
    }, original, { rlcMatchStats: true });
  }
}

module.exports = { installMatchStats };
