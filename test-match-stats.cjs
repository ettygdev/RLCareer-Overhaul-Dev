'use strict';

const assert = require('node:assert/strict');
const path = require('node:path');
const { installMatchStats } = require('./src/match-stats.cjs');

const fixture = { id: 1, games: [
  { homeLines: [{ id: 1, name: 'Pilot', goals: 2, shots: 4, saves: 1, assists: 0, points: 280 }],
    awayLines: [{ id: 2, name: 'Rival', goals: 1, shots: 2, saves: 2, assists: 0, points: 240 }] },
  { measured: true, reported: { players: [{ name: 'Online name', me: true, demos: 0 }, { name: 'Rival' }] },
    homeLines: [{ id: 1, name: 'Pilot', goals: 1, shots: 1, saves: 0, assists: 2, points: 350 }],
    awayLines: [{ id: 2, name: 'Rival', goals: 0, shots: 0, saves: 1, assists: 0, points: 80 }] },
] };
const engine = {
  migrateState: state => state,
  applyUserResult(state, game) { fixture.games.push(game); return 'native result'; },
  startNextSeason(state) { state.season++; state.fixtures = []; },
  socialPostCounts: () => ({}),
};
installMatchStats(engine);
const state = { season: 2, userPlayerId: 1, fixtures: [fixture],
  seasonHistory: [{ season: 1, fixtures: [{ id: 1, games: [{ homeLines: [{ id: 3, name: 'Retired', goals: 1 }] }] }] }],
};
engine.socialPostCounts(state);
const { 1: pilot, 2: rival } = state.rlcMatchStats[2];
assert.deepEqual(pilot.accuracy, [3, 5, 2]);
assert.deepEqual([pilot.totals.points, pilot.totals.assists, pilot.coverage.demos], [630, 2, 2]);
assert.deepEqual([rival.totals.saves, rival.coverage.demos, rival.estimatedDemos], [3, 1, 1]);
assert.equal(state.rlcMatchStats[1][3].coverage.shots, undefined);
assert.equal(engine.applyUserResult(state, {
  measured: true, homeLines: [{ id: 1, name: 'Pilot', goals: 1, points: 180, demos: 2 }],
}), 'native result');
assert.equal(state.rlcMatchStats[2][1].totals.demos, pilot.totals.demos + 2);
const copied = JSON.parse(JSON.stringify(state));
engine.migrateState(copied);
assert.deepEqual(JSON.parse(JSON.stringify(copied.rlcMatchStats)), JSON.parse(JSON.stringify(state.rlcMatchStats)));
fixture.games.pop();
engine.startNextSeason(state);
assert.equal(state.rlcMatchStats[2][1].games, 2);
assert.equal(state.rlcMatchStats[3][1], undefined);

if (process.argv[2]) {
  const nativeEngine = require(path.resolve(process.argv[2]));
  installMatchStats(nativeEngine);
  for (const mode of ['manager', 'player']) {
    const rand = nativeEngine.makeRand(774);
    const career = nativeEngine.generateLeague({ mode, leagueName: 'Regression', teamName: 'Test Club',
      playerName: 'Pilot', playerRating: 80, startDate: '2026-10-30', calendar: 'rlcs', difficulty: 'normal' }, rand);
    nativeEngine.advance(career, rand, 'next');
    const ai = career.fixtures.find(match => nativeEngine.userSideId(career, match) == null && !match.played);
    nativeEngine.simulateFixture(career, ai, rand);
    const firstGame = ai.games[0];
    assert.ok(firstGame.homeLines.length && firstGame.awayLines.length);
    for (const side of ['homeLines', 'awayLines']) {
      for (const line of firstGame[side]) {
        const stats = career.rlcMatchStats[1][line.id];
        assert.ok(stats.coverage.points && stats.coverage.shots && stats.estimatedDemos);
        assert.equal(stats.totals.points, ai.games.reduce((total, game) =>
          total + (game[side].find(entry => entry.id === line.id)?.points || 0), 0));
      }
    }

    const userSide = career.fixtures.find(match => nativeEngine.userSideId(career, match) != null && !match.played);
    const sideId = nativeEngine.userSideId(career, userSide);
    const enemyId = userSide.homeId === sideId ? userSide.awayId : userSide.homeId;
    const report = [sideId, enemyId].flatMap((club, team) => nativeEngine.sideLineup(career, userSide, club).map(id => ({
      name: nativeEngine.playerById(career, id).name, me: id === career.userPlayerId, team,
      goals: id === career.userPlayerId ? 1 : 0, assists: 0, saves: 0, shots: id === career.userPlayerId ? 2 : 0,
      score: id === career.userPlayerId ? 199 : 20, demos: id === career.userPlayerId ? 1 : 0,
    })));
    const result = nativeEngine.applyUserResult(career, userSide, { teamGoals: 1, oppGoals: 0, players: report }, rand);
    assert.equal(result.error, undefined);
    const stats = career.rlcMatchStats[1][career.userPlayerId];
    assert.equal(stats.totals.points, 199);
    assert.equal(stats.totals.demos, 1);
    assert.deepEqual(stats.accuracy, [1, 2, 1]);
  }
}
console.log('Match stats: simulated and measured results, legacy archives, reload, rollback and season rollover passed.');

{
  const freshEngine = { migrateState: state => state, socialPostCounts: () => ({}) };
  installMatchStats(freshEngine);
  const competitive = { games:[{ homeLines:[{id:1,goals:1,points:100}] }] };
  const ranked = { rlcRanked:true, games:[{ homeLines:[{id:1,goals:9,points:999}] }] };
  const save = { season:2, fixtures:[competitive,ranked],
    seasonHistory:[{season:1,fixtures:[competitive,ranked]}],
    rlcMatchStats:{1:{1:{games:2,totals:{points:1099}}}},
    rlcRanked:{active:{fixture:ranked},history:[{goals:9}],simulated:{1:{3:{wins:50,losses:1}}}}
  };
  freshEngine.migrateState(save);
  for (const season of [1,2]) {
    assert.equal(save.rlcMatchStats[season][1].games,1);
    assert.equal(save.rlcMatchStats[season][1].totals.goals,1);
    assert.equal(save.rlcMatchStats[season][1].totals.points,100);
  }
  assert.equal(save.rlcRanked.history.length,1);
}
