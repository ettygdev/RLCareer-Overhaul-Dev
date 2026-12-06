'use strict';

const { test } = require('node:test');
const assert = require('node:assert/strict');
const { careerWikiData,installCareerWiki } = require('./src/career-wiki.cjs');
const { careerRankedRules } = require('./src/career-ranked.cjs');

const state = () => ({
  season:1,currentDate:'2027-01-03',userPlayerId:7,
  teams:[{id:2,name:'Blue'},{id:3,name:'Orange'}],
  players:[{id:7,name:'Player',teamId:2,rating:85,career:{games:7,goals:4,mvps:1}}],
  events:[{id:9,kind:'major',name:'Major',championId:2,startDate:'2027-01-01',endDate:'2027-01-02',
    standings:[{teamId:2,placement:1,prize:500}],myShare:25}],
  fixtures:[{eventId:9,played:true,homeId:2,awayId:3,homeWins:3,awayWins:2,
    games:[{homeLines:[{id:7}],awayLines:[{id:8}]}]}],
  rlcMatchStats:{1:{7:{ games:5,totals:{goals:4,saves:2},coverage:{goals:5,saves:3},accuracy:[4,8,5] }}},
  careerContract:{earned:{season:1,prize:25}}
});

test('wiki keeps history, affiliations, recorded match stats and prize provenance', () => {
  const league = state(), rules = careerWikiData(), ranked = careerRankedRules();
  const engine = { migrateState: state => state, advance(state) {
    state.currentDate='2027-02-01'; state.players[0].teamId=3; state.players[0].rating=83;
  }, startNextSeason(state) {state.season++; state.events=[];state.fixtures=[];} };
  installCareerWiki(engine,rules,ranked);
  engine.migrateState(league);
  const oldPeak = ranked.peak(league,league.players[0],3);
  assert.equal(league.rlcWiki.clubs[7][0].name,'Blue');
  assert.equal(rules.competitions(league)[0].events[0].results[0].homeWins,3);
  engine.advance(league);
  assert.equal(league.rlcWiki.clubs[7].at(-1).name,'Orange');
  assert.equal(ranked.peak(league,league.players[0],3),oldPeak);
  engine.startNextSeason(league);
  const archived = JSON.parse(JSON.stringify(league));
  assert.equal(rules.competitions(archived)[1].events[0].placings[0].prize,500);
  assert.equal(rules.competitions(archived)[1].ownPrizes,25);
  assert.deepEqual(rules.associations(archived,archived.players[0],rules.competitions(archived)).map(club=>club.club),[2,3]);
  const [all,season] = rules.stats(archived,archived.players[0]);
  assert.equal(all.games,7);
  assert.equal(all.totals.mvps,1);
  assert.equal(season.coverage.saves,3);
  assert.deepEqual(season.accuracy,[4,8,5]);
});
