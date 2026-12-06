'use strict';

const { test } = require('node:test');
const assert = require('node:assert/strict');
const { careerRankedRules, installCareerRanked } = require('./src/career-ranked.cjs');

const world = () => ({
  currentDate:'2027-01-03', userPlayerId:1, pendingMatch:null,
  players:Array.from({ length:24 }, (_, i) => ({ id:i+1, name:'Player '+(i+1), rating:77+i%13, real:i!==2 })),
  fixtures:[{ id:10, homeId:11, awayId:12 }],
  teams:[{ id:11 },{ id:12 }]
});
const engine = () => ({
  setDayNote: () => 'native note',
  fixtureById: (state, id) => state.fixtures.find(match => match.id === id),
  teamById: (state, id) => state.teams.find(team => team.id === id),
  sideLineup: () => [1],
  lineupFor: () => [2],
  userSideId: () => 11,
  nextUserSeries: () => 'native next',
  migrateState: state => state,
  applyUserResult: () => 'native result'
});

test('each playlist starts in GC3, observed values are identity- and playlist-scoped', () => {
  const state = world();
  const rules = careerRankedRules([
    {playerId:2,name:'Player 2',observedOn:'2026-10-10',source:'https://example.com/mmr',mmr:{'2v2':1900}},
    {playerId:3,name:'Player 3',observedOn:'2026-10-10',source:'https://example.com/mmr',mmr:{'2v2':1900}},
    {playerId:4,name:'Wrong handle',observedOn:'2026-10-10',source:'https://example.com/mmr',mmr:{'2v2':1900}}
  ]);
  for (const mode of [1,2,3]) {
    const start = rules.rating(state,state.players[0],mode).mmr;
    assert.equal(rules.rank(start,mode),'Grand Champion III');
    assert.equal(rules.leaderboard(state,mode).length,state.players.length);
  }
  assert.deepEqual(rules.rating(state,state.players[1],2),{mmr:1900,source:'observed',observedOn:'2026-10-10'});
  assert.equal(rules.rating(state,state.players[1],3).source,'estimated');
  assert.equal(rules.rating(state,state.players[2],2).source,'estimated');
  assert.equal(rules.rating(state,state.players[3],2).source,'estimated');
  assert.ok(rules.rating(state,{ id:35,rating:91 },2).mmr > rules.rating(state,{ id:36,rating:63 },2).mmr);
});

test('native bot launch helpers resolve both sides, without adding calendar entries', () => {
  const state = world(), e = engine();
  assert.ok(installCareerRanked(e,careerRankedRules()));
  assert.equal(installCareerRanked(e,careerRankedRules()),false);
  assert.equal(e.setDayNote(state,'native',''),'native note');
  assert.equal(e.setDayNote(state,'rlc-ranked-queue/v1','4').ok,false);
  const oldFixture = structuredClone(state.fixtures[0]);
  for (const mode of [1,2,3]) {
    assert.equal(e.setDayNote(state,'rlc-ranked-queue/v1',String(mode)).ok,true);
    const {fixture} = state.rlcRanked.active;
    assert.equal(e.fixtureById(state,fixture.id),fixture);
    assert.equal(e.userSideId(state,fixture),fixture.homeId);
    const our = e.sideLineup(state,fixture);
    const other = e.lineupFor(state,e.teamById(state,fixture.awayId),fixture);
    assert.equal(our.length,mode);
    assert.equal(other.length,mode);
    assert.equal(our[0],state.userPlayerId);
    assert.equal(new Set([...our,...other]).size,mode*2);
    assert.equal(fixture.bestOf,1);
    assert.deepEqual(state.fixtures,[oldFixture]);
  }
  assert.equal(e.fixtureById(state,10),state.fixtures[0]);
  assert.equal(e.applyUserResult(state,state.fixtures[0],{}),'native result');
  assert.equal(e.nextUserSeries(state,Math.random,10),'native next');
});

test('results persist once and affect only the selected playlist', () => {
  const state = world(), e = engine(), rules = careerRankedRules();
  installCareerRanked(e,rules);
  const baseline = rules.rating(state,state.players[0],3).mmr;
  e.setDayNote(state,'rlc-ranked-queue/v1','3');
  const {fixture,away} = state.rlcRanked.active;
  state.pendingMatch = fixture.id;
  assert.equal(e.setDayNote(state,'rlc-ranked-queue/v1','3').ok,false);
  assert.ok(e.applyUserResult(state,fixture,{teamGoals:1,oppGoals:1}).error);
  assert.ok(e.applyUserResult(state,fixture,{teamGoals:4,oppGoals:1,abandoned:true}).error);
  assert.ok(e.applyUserResult(state,fixture,{teamGoals:4,oppGoals:1,matchId:2}).error);
  assert.equal(e.applyUserResult(state,fixture,{teamGoals:4,oppGoals:1,matchId:fixture.id}).seriesOver,true);
  assert.equal(e.applyUserResult(state,fixture,{teamGoals:4,oppGoals:1}).alreadyPlayed,true);
  assert.equal(e.nextUserSeries(state,Math.random,fixture.id),undefined);
  assert.equal(state.rlcRanked.history.length,1);
  assert.ok(state.rlcRanked.players[1][3]>baseline);
  assert.equal(state.rlcRanked.players[1][2],undefined);
  assert.ok(state.rlcRanked.players[away[0].id][3]<away[0].mmr);
  assert.deepEqual(state.rlcRanked.queues[3],{wins:1,losses:0});
  const loaded = JSON.parse(JSON.stringify(state));
  e.migrateState(loaded);
  assert.equal(loaded.pendingMatch,null);
  assert.equal(rules.rating(loaded,loaded.players[0],3).mmr,state.rlcRanked.players[1][3]);
  e.setDayNote(loaded,'rlc-ranked-queue/v1','3');
  loaded.pendingMatch = loaded.rlcRanked.active.fixture.id;
  e.applyUserResult(loaded,loaded.rlcRanked.active.fixture,{teamGoals:1,oppGoals:4});
  assert.deepEqual(loaded.rlcRanked.queues[3],{wins:1,losses:1});
  assert.ok(loaded.rlcRanked.history[0].delta < 0);
});

test('a ranked forfeit is a completed loss and retains the actual goals', () => {
  for (const [mode, teamGoals, oppGoals] of [[1,0,0],[2,4,1],[3,1,4]]) {
    const state = world(), e = engine(), rules = careerRankedRules();
    installCareerRanked(e, rules);
    e.setDayNote(state, 'rlc-ranked-queue/v1', String(mode));
    const {fixture, home, away} = state.rlcRanked.active;
    state.pendingMatch = fixture.id;
    const report = { matchId:fixture.id, teamGoals, oppGoals:teamGoals === oppGoals ? oppGoals + 1 : oppGoals,
      rlcForfeit:{ teamGoals, oppGoals } };
    const result = e.applyUserResult(state, fixture, report);
    assert.deepEqual([result.seriesOver,result.homeWins,result.awayWins], [true,0,1]);
    assert.deepEqual([fixture.homeGoals,fixture.awayGoals], [teamGoals,oppGoals]);
    assert.equal(state.rlcRanked.history[0].forfeited, true);
    assert.equal(state.rlcRanked.history[0].abandoned, false);
    assert.equal(e.setDayNote.rlcRankedResult().players[0].rating,
      home[0].mmr + rules.adjustment(home[0],home,away,mode,false));
    assert.equal(e.applyUserResult(state, fixture, report).alreadyPlayed, true);
  }
});

test('small rosters fail safely and interrupted games can be queued again', () => {
  const state = world(), e = engine();
  installCareerRanked(e,careerRankedRules());
  state.players.length = 5;
  assert.deepEqual(e.setDayNote(state,'rlc-ranked-queue/v1','3'),{ok:false,rankedError:'roster'});
  e.setDayNote(state,'rlc-ranked-queue/v1','2');
  state.pendingMatch = state.rlcRanked.active.fixture.id;
  const previous = state.pendingMatch;
  e.migrateState(state);
  assert.equal(state.pendingMatch,null);
  assert.equal(state.rlcRanked.history.length,0);
  e.setDayNote(state,'rlc-ranked-queue/v1','2');
  assert.notEqual(state.rlcRanked.active.fixture.id,previous);
});

test('GC3 division starts, calibrated seeds and weighted results match the local policy', () => {
  const rules = careerRankedRules(), state = world();
  assert.deepEqual(rules.rankDetails(1715,2),{title:'Grand Champion III',division:1});
  assert.deepEqual(rules.rankDetails(1744,2),{title:'Grand Champion III',division:2});
  assert.deepEqual(rules.rankDetails(1700,2),{title:'Grand Champion II',division:4});
  assert.equal(rules.rankDetails(2500,2).division,null);
  assert.equal(rules.rankDetails(0,1).title,'Bronze I');
  assert.equal(rules.rating(state,{ id:72, name:'zen', real:true, rating:95 },2).mmr,2684);
  assert.equal(rules.rating(state,{ id:72, name:'Reisplasma', real:true, rating:73 },2).mmr,2083);
  const legacy = { ...state, rlcRanked:{ model:2, players:{ 1:{2:1699}, 72:{2:2511} } } };
  assert.equal(rules.rating(legacy,{ id:72, name:'zen', real:true, rating:95 },2).mmr,2695);
  assert.equal(rules.rating(legacy,state.players[0],2).mmr,1699);
  assert.equal(rules.rank(rules.rating(state,{ id:73, rating:50 },3).mmr,3),'Grand Champion II');
  const low = {mmr:1740}, high = {mmr:1870}, team = [low,high], opponent = [{mmr:1810},{mmr:1810}];
  assert.ok(rules.adjustment(low,team,opponent,2,true)>rules.adjustment(high,team,opponent,2,true));
  assert.ok(rules.adjustment(low,team,opponent,2,false)>rules.adjustment(high,team,opponent,2,false));
  state.rlcRanked = { players:{ 1:{3:1700}, 2:{3:1500} } };
  const expected = rules.rating(state,state.players[1],3).mmr;
  rules.upgrade(state);
  assert.equal(state.rlcRanked.players[1][3],1700);
  assert.equal(state.rlcRanked.players[2][3],expected);
  rules.upgrade(state);
  assert.equal(state.rlcRanked.players[2][3],expected);
});

test('ranked clears non-native presentation and penalizes only a tracked early exit', async () => {
  const state = world(), e = engine();
  const scoreBug = {specFor:()=>1};
  const calls = [];
  const curtain = {raise:()=>7,lower:dir=>calls.push(dir),render:()=>2,renderHub:()=>3};
  installCareerRanked(e,careerRankedRules(),scoreBug,curtain);
  e.setDayNote(state,'rlc-ranked-queue/v1','2');
  const fixture = state.rlcRanked.active.fixture;
  e.sideLineup(state,fixture);
  assert.equal(scoreBug.specFor({fx:fixture}),null);
  assert.equal(scoreBug.specFor({fx:state.fixtures[0]}),1);
  assert.equal(curtain.raise({matchId:fixture.id,dir:'data'}),-1);
  assert.deepEqual(calls,['data']);
  assert.deepEqual(await curtain.render({at:-1}),{ready:false});
  assert.deepEqual(await curtain.renderHub({at:-1}),{ready:false});
  state.pendingMatch = fixture.id;
  state.matchResultAfter = 80;
  const report={matchId:fixture.id,abandoned:true,seq:81};
  assert.equal(e.setDayNote.rlcRankedAbandon(report),false);
  state.liveGame = true;
  assert.equal(e.setDayNote.rlcRankedAbandon({...report,seq:80}),false);
  assert.equal(e.setDayNote.rlcRankedAbandon(report),true);
  assert.equal(e.setDayNote.rlcRankedAbandon(report),false);
  assert.equal(state.rlcRanked.history[0].abandoned,true);
  assert.ok(state.rlcRanked.history[0].delta < 0);
  assert.equal(e.setDayNote.rlcRankedCompleted(),false);
});

test('AI ladders run once per date, with different activity by mode and no human rating changes', () => {
  const league=world(), rules=careerRankedRules(), e=engine();
  league.players=Array.from({ length:160 }, (_,i)=>({id:i+1,name:'Player '+(i+1),rating:68+i%31,real:true}));
  e.advance=state=>{state.currentDate='2027-01-08';};
  installCareerRanked(e,rules);
  e.advance(league);
  const state=league.rlcRanked;
  assert.equal(state.simulatedThrough,'2027-01-08');
  assert.ok(Object.keys(state.simulated).length>80);
  const totals=[1,2,3].map(mode=>Object.values(state.simulated).reduce((sum,modes)=>sum+
    (modes[mode]?.wins||0)+(modes[mode]?.losses||0),0));
  assert.ok(totals[1]>totals[0] && totals[1]>totals[2]);
  assert.ok(Object.values(state.simulated).some(modes=>modes[2] && !modes[1]));
  assert.equal(state.players[1],undefined);
  assert.equal(state.history.length,0);
  assert.equal(state.simulated[1],undefined);
  const snapshot=JSON.stringify(state);
  rules.simulateDay(league,'2027-01-08');
  assert.equal(JSON.stringify(state),snapshot);
  const second=world();
  second.players=league.players;
  e.advance(second);
  assert.equal(JSON.stringify(second.rlcRanked),snapshot);
});
